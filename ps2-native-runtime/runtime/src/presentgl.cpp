// The window drawn by OpenGL (presenter.h): the window's context, and the render thread's context the OpenGL renderer draws
// with (made here, on the main thread: SDL's windows are the main thread's, sharing the window's textures, with a hidden window
// of its own to be current with). The render thread copies the shown picture into one of three textures and fences it; the
// window waits for the fence, draws the copy at 4:3 letterboxed (plain, FXAA or the CRT filter, then its look) with the PC menus
// over it, and fences its drawing so the render thread doesn't copy into a texture still being drawn (the Crash Twinsanity
// native port's hand-over, graphics/display.cpp there; FXAA and the CRT filter from its graphics/display.cpp and
// ui/crtfilter.cpp). With Reduce Flashing the picture is drawn into one of two textures of its place's size first, each frame's
// limited by the last one's, and that copied into the window (presentmetal.mm does the same).
#include "presenter.h"
#include "interpolate_shaders.h"
#include "smaa_shaders.h"

#include "ui/menus.h"
#include "ui/overlaydevice.h"

#include "../../hw/gs/gs.h"
#include "../../hw/hw/gl.h"

#include <algorithm>
#include <string>

namespace NativeGraphics
{
bool PresenterContext(SDL_Window** window, SDL_GLContext* context);
bool RenderContext(SDL_Window** window, SDL_GLContext* context);
}

namespace Ps2
{
namespace
{
using namespace Hw;

constexpr const char* VertexSource = R"(#version 330 core
out vec2 place;
uniform vec4 uvRect;
void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    place = mix(uvRect.xy, uvRect.zw, vec2(corner.x, 1.0 - corner.y));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)";

// What every fragment program begins with: the picture's look (presenter.h's PictureLook: brightness, 1/gamma, the colour
// filter, the flash step) as Finish gives it, daltonization for the colour filter and the sharp scaling's place
// (presentmetal.mm says what each does)
constexpr const char* FragmentCommon = R"(#version 330 core
in vec2 place;
out vec4 colour;
uniform sampler2D picture;
uniform sampler2D history;
uniform vec4 look;
uniform vec4 scaling;
vec3 Daltonize(vec3 c, int kind)
{
    float l = 17.8824 * c.r + 43.5161 * c.g + 4.11935 * c.b;
    float m = 3.45565 * c.r + 27.1554 * c.g + 3.86714 * c.b;
    float s = 0.0299566 * c.r + 0.184309 * c.g + 1.46709 * c.b;
    if (kind == 1)
    {
        l = 2.02344 * m - 2.52581 * s;
    }
    else if (kind == 2)
    {
        m = 0.494207 * l + 1.24827 * s;
    }
    else
    {
        s = -0.395913 * l + 0.801109 * m;
    }
    vec3 seen = vec3(0.0809444479 * l - 0.130504409 * m + 0.116721066 * s,
                     -0.0102485335 * l + 0.0540193266 * m - 0.113614708 * s,
                     -0.000365296938 * l - 0.00412161469 * m + 0.693511405 * s);
    vec3 lost = c - seen;
    return c + vec3(0.0, 0.7 * lost.r + lost.g, 0.7 * lost.r + lost.b);
}
vec4 Finish(vec3 c)
{
    c = pow(max(c, 0.0), vec3(look.y)) * look.x;
    int kind = int(look.z + 0.5);
    if (kind > 0)
    {
        c = Daltonize(c, kind);
    }
    c = clamp(c, 0.0, 1.0);
    if (look.w < 1.0)
    {
        c = min(c, texelFetch(history, ivec2(gl_FragCoord.xy), 0).rgb + look.w);
    }
    return vec4(c, 1.0);
}
vec2 SharpPlace(vec2 at, vec2 size, vec2 view)
{
    vec2 texel = at * size;
    vec2 scale = max(floor(view / size), 1.0);
    vec2 range = 0.5 - 0.5 / scale;
    vec2 centre = fract(texel) - 0.5;
    vec2 f = (centre - clamp(centre, -range, range)) * scale + 0.5;
    return (floor(texel) + f) / size;
}
)";

constexpr const char* FragmentSource = R"(
uniform vec2 texel;
uniform vec2 viewSize;
void main()
{
    vec2 at = scaling.x > 0.5 ? SharpPlace(place, 1.0 / texel, viewSize) : place;
    colour = Finish(texture(picture, at).rgb);
}
)";

// FXAA (a short version of Timothy Lottes' FXAA 3 console algorithm): edges found by luma contrast with their neighbours and
// blended along them, on the shown picture (the Twinsanity port's)
constexpr const char* FxaaSource = R"(
uniform vec2 texel;
float Luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}
void main()
{
    vec3 m = texture(picture, place).rgb;
    vec3 nw = texture(picture, place + vec2(-1.0, -1.0) * texel).rgb;
    vec3 ne = texture(picture, place + vec2(1.0, -1.0) * texel).rgb;
    vec3 sw = texture(picture, place + vec2(-1.0, 1.0) * texel).rgb;
    vec3 se = texture(picture, place + vec2(1.0, 1.0) * texel).rgb;
    float lm = Luma(m);
    float lnw = Luma(nw);
    float lne = Luma(ne);
    float lsw = Luma(sw);
    float lse = Luma(se);
    float lowest = min(lm, min(min(lnw, lne), min(lsw, lse)));
    float highest = max(lm, max(max(lnw, lne), max(lsw, lse)));
    vec2 direction = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
    float reduce = max((lnw + lne + lsw + lse) * 0.25 * (1.0 / 8.0), 1.0 / 128.0);
    float smallest = 1.0 / (min(abs(direction.x), abs(direction.y)) + reduce);
    direction = clamp(direction * smallest, vec2(-8.0), vec2(8.0)) * texel;
    vec3 a = 0.5 * (texture(picture, place + direction * (1.0 / 3.0 - 0.5)).rgb + texture(picture, place + direction * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(picture, place - direction * 0.5).rgb + texture(picture, place + direction * 0.5).rgb);
    float lb = Luma(b);
    colour = Finish((lb < lowest || lb > highest) ? a : b);
}
)";

// The CRT filter: the picture as a period television showed it, kept subtle (the Twinsanity port's ui/crtfilter.cpp): the
// beam's horizontal softness, a dark gap between the picture's lines (less where the line is bright, as a beam blooms), an
// aperture grille's faint stripes at the screen's own pixels, the brightness the gaps take given back, the corners a touch
// darker. pictureSize is the PS2's lines (the texture's at the internal resolution divided down)
constexpr const char* CrtSource = R"(
uniform vec2 pictureSize;
uniform vec2 viewSize;
vec3 Sample(vec2 at)
{
    return texture(picture, at).rgb;
}
void main()
{
    vec2 texel = 1.0 / pictureSize;
    vec3 beam = Sample(place) * 0.5 + Sample(place - vec2(texel.x, 0.0)) * 0.25 + Sample(place + vec2(texel.x, 0.0)) * 0.25;
    float row = fract(place.y * pictureSize.y);
    float brightness = max(max(beam.r, beam.g), beam.b);
    float depth = mix(0.35, 0.12, brightness);
    float line = 1.0 - depth * pow(abs(row - 0.5) * 2.0, 2.0);
    float column = mod(floor(place.x * viewSize.x), 3.0);
    vec3 grille = viewSize.x >= pictureSize.x * 2.0 ? (column == 0.0 ? vec3(1.0, 0.94, 0.94)
                                                     : column == 1.0 ? vec3(0.94, 1.0, 0.94) : vec3(0.94, 0.94, 1.0))
                                                   : vec3(1.0);
    vec2 centred = place * 2.0 - 1.0;
    float vignette = 1.0 - 0.08 * dot(centred * centred, vec2(0.5, 0.5));
    colour = Finish(clamp(beam * line * grille * 1.12 * vignette, 0.0, 1.0));
}
)";

void SetGlAttributes()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
}

GLuint Compile(Gl& gl, GLenum kind, const char* source)
{
    GLuint shader = gl.CreateShader(kind);
    gl.ShaderSource(shader, 1, &source, nullptr);
    gl.CompileShader(shader);
    GLint ok = 0;
    gl.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        gl.GetShaderInfoLog(shader, sizeof(log), nullptr, log);
        Log("graphics: the window's shader: %s", log);
    }
    return shader;
}

// A program of the vertex shader and a fragment program's own part after FragmentCommon
GLuint Program(Gl& gl, const char* fragmentSource)
{
    GLuint vertex = Compile(gl, GL_VERTEX_SHADER, VertexSource);
    const std::string fragmentText = std::string(FragmentCommon) + fragmentSource;
    GLuint fragment = Compile(gl, GL_FRAGMENT_SHADER, fragmentText.c_str());
    GLuint program = gl.CreateProgram();
    gl.AttachShader(program, vertex);
    gl.AttachShader(program, fragment);
    gl.LinkProgram(program);
    gl.DeleteShader(vertex);
    gl.DeleteShader(fragment);
    GLint linked = 0;
    gl.GetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        Log("graphics: a window's program doesn't link");
        return 0;
    }
    gl.UseProgram(program);
    gl.Uniform1i(gl.GetUniformLocation(program, "picture"), 0);
    gl.Uniform1i(gl.GetUniformLocation(program, "history"), 1);
    return program;
}

class GlPresenter : public Presenter
{
public:
    ~GlPresenter() override;
    NativeGraphics::GpuApi RendererApi() const override { return NativeGraphics::GpuApi::OpenGl; }
    SDL_WindowFlags PrepareWindow() override;
    bool Open(SDL_Window* window, bool vsync) override;
    bool OpenRenderer() override;
    void RenderThreadStart() override;
    void SetVsync(bool on) override
    {
        vsync_ = on;
        adaptive_ = false;
        vsyncSet_ = false;
    }
    void SetInBetween(bool on) override
    {
        inBetween_ = on;
        interpolation_.prevValid = false;
    }
    bool SetNativeAdaptiveVsync() override
    {
        if (!adaptiveSupported_)
        {
            return false;
        }
        adaptive_ = true;
        vsyncSet_ = false;
        return true;
    }
    void UseShown(NativeGraphics::ShownTexture& shown) override;
    void UsePixels(const Gs::DisplayImage& image) override;
    void PictureSize(u32* width, u32* height) const override
    {
        *width = width_;
        *height = height_;
    }
    void* Present(const WindowFrame& frame, bool picture) override;
    void DropFence(void* fence) override;
    bool Capture(const WindowFrame& frame, bool picture, std::vector<u32>& pixels) override;
    Ui::OverlayDevice* Overlay() override { return overlay_.get(); }

    SDL_Window* window_ = nullptr;
    SDL_GLContext windowContext_ = nullptr;
    // The render thread's context, with a hidden window of its own to be current with
    SDL_Window* renderWindow_ = nullptr;
    SDL_GLContext renderContext_ = nullptr;

private:
    // The picture (and the menus' overlay) drawn into the framebuffer bound, of the frame's pixels
    void Draw(const WindowFrame& frame, bool picture, GLuint framebuffer);
    // A picture texture of this size drawn into the viewport bound (of this size) with the frame's filter, scaling and this look;
    // history: the last frame's for Reduce Flashing (else unused)
    // SMAA's three passes on the picture given: the picture to draw instead (0: it couldn't be made)
    GLuint RunSmaa(GLuint picture);
    // The in-between frame at this phase from the picture before and the one in use: the picture to draw instead (0: none now)
    GLuint RunInBetween(const WindowFrame& frame);
    // One full-target pass: the program drawn into the framebuffer of this size, reading these textures (units 0, 1 and 2)
    void Pass(GLuint program, GLuint framebuffer, u32 width, u32 height, GLuint texture0, GLuint texture1, GLuint texture2);
    // A texture and its framebuffer (made or made again at this size and format; the format's type for no data)
    void Target(GLuint* texture, GLuint* framebuffer, u32 width, u32 height, GLint format, GLenum dataFormat, GLenum dataType);
    void PrepareSmaa(u32 width, u32 height);
    void KeepForInBetween(bool picture);
    void DrawPicture(GLuint picture, u32 width, u32 height, f32 viewWidth, f32 viewHeight, PictureFilter filter,
                     PictureScaling scaling, const PictureLook& look, const WindowFrame& frame, GLuint history);
    // Reduce Flashing's two textures and their framebuffers made the place's size; a new size starts them unlimited
    void PrepareHistory(u32 width, u32 height);

    // The window's drawing: a quad over the viewport from the vertex number alone, rows top first; FXAA's and the CRT filter's
    // programs in its place when they're on
    GLuint program_ = 0;
    GLuint fxaaProgram_ = 0;
    GLuint crtProgram_ = 0;
    // SMAA's programs, its textures (edges, weights, the blended picture) and their framebuffers, and their size
    GLuint smaaPrograms_[3] = {};
    GLuint smaaTextures_[3] = {};
    GLuint smaaFramebuffers_[3] = {};
    u32 smaaWidth_ = 0;
    u32 smaaHeight_ = 0;
    // In-between frames: wanted, the programs (luma, vectors, frame, copy), and what they keep: the picture before, the lumas of it and
    // of the one in use, the vectors, the frame made, and the sizes they were made at
    bool inBetween_ = false;
    bool fromSlot_ = false;
    GLuint interpolatePrograms_[4] = {};
    struct Interpolation
    {
        GLuint before = 0, beforeFramebuffer = 0;
        // A copy of the picture in use made when it was first shown, and which picture that was
        GLuint latest = 0, latestFramebuffer = 0, latestFor = 0;
        GLuint lumaBefore = 0, lumaBeforeFramebuffer = 0, lumaNow = 0, lumaNowFramebuffer = 0;
        GLuint vectors = 0, vectorsFramebuffer = 0;
        GLuint frame = 0, frameFramebuffer = 0;
        u32 width = 0, height = 0, latestWidth = 0, latestHeight = 0, lumaWidth = 0, lumaHeight = 0;
        // The picture before holds a picture, and the vectors are made for this pair
        bool prevValid = false;
        bool analysed = false;
    } interpolation_;
    GLuint vertexArray_ = 0;
    // The software GS's pictures (and the hardware renderer's when the shown buffer isn't one of its targets) go up into this
    GLuint cpuTexture_ = 0;
    // The picture in use: a slot's copy or the CPU's texture, and its size
    GLuint texture_ = 0;
    u32 width_ = 0;
    u32 height_ = 0;
    bool vsync_ = true;
    // Adaptive v-sync (swap interval -1) wanted, and whether the driver has it (found when the window opened)
    bool adaptive_ = false;
    bool adaptiveSupported_ = false;
    bool vsyncSet_ = false;
    std::unique_ptr<Ui::OverlayDevice> overlay_;
    // Reduce Flashing's frames: the one drawn last, its size, and whether it holds a frame yet
    GLuint history_[2] = {};
    GLuint historyFramebuffers_[2] = {};
    u32 historyLast_ = 0;
    u32 historyWidth_ = 0;
    u32 historyHeight_ = 0;
    bool historyHeld_ = false;
};

GlPresenter* g_presenter = nullptr;
thread_local bool t_onRenderThread = false;

GlPresenter::~GlPresenter()
{
    g_presenter = nullptr;
}

SDL_WindowFlags GlPresenter::PrepareWindow()
{
    SetGlAttributes();
    return SDL_WINDOW_OPENGL;
}

bool GlPresenter::Open(SDL_Window* window, bool vsync)
{
    g_presenter = this;
    if (window == nullptr)
    {
        return true;
    }

    window_ = window;
    windowContext_ = SDL_GL_CreateContext(window_);
    if (windowContext_ == nullptr)
    {
        Log("graphics: no OpenGL 3.3 context for the window: %s", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(window_, windowContext_);
    if (!LoadGl())
    {
        return false;
    }
    vsync_ = vsync;
    adaptiveSupported_ = SDL_GL_SetSwapInterval(-1);
    SDL_GL_SetSwapInterval(vsync_ ? 1 : 0);
    vsyncSet_ = true;
    Gl& gl = GetGl();
    program_ = Program(gl, FragmentSource);
    if (program_ == 0)
    {
        return false;
    }
    fxaaProgram_ = Program(gl, FxaaSource);
    crtProgram_ = Program(gl, CrtSource);
    smaaPrograms_[0] = Program(gl, SmaaEdgesGlsl);
    smaaPrograms_[1] = Program(gl, SmaaWeightsGlsl);
    smaaPrograms_[2] = Program(gl, SmaaBlendGlsl);
    interpolatePrograms_[0] = Program(gl, InterpolateLumaGlsl);
    interpolatePrograms_[1] = Program(gl, InterpolateVectorsGlsl);
    interpolatePrograms_[2] = Program(gl, InterpolateFrameGlsl);
    interpolatePrograms_[3] = Program(gl, InterpolateCopyGlsl);
    overlay_ = Ui::MakeGlOverlayDevice();
    gl.GenVertexArrays(1, &vertexArray_);
    gl.GenTextures(1, &cpuTexture_);
    gl.BindTexture(GL_TEXTURE_2D, cpuTexture_);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    return true;
}

bool GlPresenter::OpenRenderer()
{
    SetGlAttributes();
    if (windowContext_ != nullptr)
    {
        SDL_GL_MakeCurrent(window_, windowContext_);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1);
    }
    renderWindow_ = SDL_CreateWindow("graphics", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (renderWindow_ != nullptr)
    {
        renderContext_ = SDL_GL_CreateContext(renderWindow_);
    }
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
    if (renderContext_ == nullptr)
    {
        Log("graphics: no OpenGL 3.3 context for the render thread: %s", SDL_GetError());
        if (renderWindow_ != nullptr)
        {
            SDL_DestroyWindow(renderWindow_);
            renderWindow_ = nullptr;
        }
        return false;
    }
    // Making it made it current here: the window's again (the render thread makes its own current there)
    if (windowContext_ != nullptr)
    {
        SDL_GL_MakeCurrent(window_, windowContext_);
    }
    else
    {
        SDL_GL_MakeCurrent(renderWindow_, nullptr);
    }
    return true;
}

void GlPresenter::RenderThreadStart()
{
    t_onRenderThread = true;
    if (renderContext_ != nullptr)
    {
        SDL_GL_MakeCurrent(renderWindow_, renderContext_);
    }
}

void GlPresenter::UseShown(NativeGraphics::ShownTexture& shown)
{
    Gl& gl = GetGl();
    if (shown.fence != nullptr)
    {
        gl.WaitSync(static_cast<GLsync>(shown.fence), 0, GL_TIMEOUT_IGNORED);
        gl.DeleteSync(static_cast<GLsync>(shown.fence));
        shown.fence = nullptr;
    }
    // In-between frames: the picture that was in use is the picture before this one, if it was copied when it was shown (the render
    // thread may copy into its slot from now on)
    {
        Interpolation& in = interpolation_;
        if (inBetween_ && fromSlot_ && texture_ != 0 && shown.texture != texture_ && in.latestFor == texture_ && in.latest != 0)
        {
            std::swap(in.before, in.latest);
            std::swap(in.beforeFramebuffer, in.latestFramebuffer);
            in.latestFor = 0;
            in.prevValid = true;
            in.analysed = false;
        }
        else if (shown.texture != texture_)
        {
            in.prevValid = false;
        }
    }
    fromSlot_ = true;
    texture_ = shown.texture;
    width_ = shown.width;
    height_ = shown.height;
}

void GlPresenter::UsePixels(const Gs::DisplayImage& image)
{
    Gl& gl = GetGl();
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, cpuTexture_);
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), static_cast<GLsizei>(image.width),
                  static_cast<GLsizei>(image.height), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    texture_ = cpuTexture_;
    fromSlot_ = false;
    interpolation_.prevValid = false;
    width_ = image.width;
    height_ = image.height;
}

void GlPresenter::PrepareSmaa(u32 width, u32 height)
{
    if (smaaTextures_[0] != 0 && smaaWidth_ == width && smaaHeight_ == height)
    {
        return;
    }
    Gl& gl = GetGl();
    if (smaaTextures_[0] == 0)
    {
        gl.GenTextures(3, smaaTextures_);
        gl.GenFramebuffers(3, smaaFramebuffers_);
    }
    for (u32 i = 0; i < 3; i++)
    {
        gl.BindTexture(GL_TEXTURE_2D, smaaTextures_[i]);
        gl.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0,
                      GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gl.BindFramebuffer(GL_FRAMEBUFFER, smaaFramebuffers_[i]);
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, smaaTextures_[i], 0);
    }
    smaaWidth_ = width;
    smaaHeight_ = height;
}

void GlPresenter::Target(GLuint* texture, GLuint* framebuffer, u32 width, u32 height, GLint format, GLenum dataFormat, GLenum dataType)
{
    Gl& gl = GetGl();
    if (*texture == 0)
    {
        gl.GenTextures(1, texture);
        gl.GenFramebuffers(1, framebuffer);
    }
    gl.BindTexture(GL_TEXTURE_2D, *texture);
    gl.TexImage2D(GL_TEXTURE_2D, 0, format, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, dataFormat, dataType, nullptr);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    gl.BindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
}

void GlPresenter::Pass(GLuint program, GLuint framebuffer, u32 width, u32 height, GLuint texture0, GLuint texture1, GLuint texture2)
{
    Gl& gl = GetGl();
    gl.Disable(GL_SCISSOR_TEST);
    gl.Disable(GL_BLEND);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    gl.Viewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
    const GLuint textures[3] = {texture0, texture1, texture2};
    for (int unit = 2; unit >= 0; unit--)
    {
        gl.ActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        gl.BindTexture(GL_TEXTURE_2D, textures[unit]);
        if (textures[unit] != 0)
        {
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        }
    }
    gl.UseProgram(program);
    gl.Uniform4f(gl.GetUniformLocation(program, "uvRect"), 0, 0, 1, 1);
    gl.BindVertexArray(vertexArray_);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gl.ActiveTexture(GL_TEXTURE0);
}

GLuint GlPresenter::RunInBetween(const WindowFrame& frame)
{
    Interpolation& in = interpolation_;
    if (!inBetween_ || !fromSlot_ || !in.prevValid || in.width != width_ || in.height != height_ || interpolatePrograms_[0] == 0 ||
        interpolatePrograms_[1] == 0 || interpolatePrograms_[2] == 0)
    {
        return 0;
    }
    Gl& gl = GetGl();
    const u32 lumaWidth = std::max<u32>(1, static_cast<u32>(frame.pictureLines[0] + 0.5f));
    const u32 lumaHeight = std::max<u32>(1, static_cast<u32>(frame.pictureLines[1] + 0.5f));
    const f32 scale = static_cast<f32>(width_) / static_cast<f32>(lumaWidth);
    if (in.lumaWidth != lumaWidth || in.lumaHeight != lumaHeight || in.frame == 0)
    {
        constexpr GLint Rgba16f = static_cast<GLint>(GL_RGBA16F);
        Target(&in.lumaBefore, &in.lumaBeforeFramebuffer, lumaWidth, lumaHeight, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
        Target(&in.lumaNow, &in.lumaNowFramebuffer, lumaWidth, lumaHeight, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
        Target(&in.vectors, &in.vectorsFramebuffer, (lumaWidth + 7) / 8, (lumaHeight + 7) / 8, Rgba16f, GL_RGBA, GL_HALF_FLOAT);
        Target(&in.frame, &in.frameFramebuffer, width_, height_, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
        in.lumaWidth = lumaWidth;
        in.lumaHeight = lumaHeight;
        in.analysed = false;
    }
    if (!in.analysed)
    {
        // The two pictures' lumas, then the vectors of the picture in use in the one before
        auto setScale = [&](GLuint program) {
            gl.UseProgram(program);
            gl.Uniform1f(gl.GetUniformLocation(program, "scale"), scale);
        };
        setScale(interpolatePrograms_[0]);
        Pass(interpolatePrograms_[0], in.lumaBeforeFramebuffer, lumaWidth, lumaHeight, in.before, 0, 0);
        Pass(interpolatePrograms_[0], in.lumaNowFramebuffer, lumaWidth, lumaHeight, texture_, 0, 0);
        Pass(interpolatePrograms_[1], in.vectorsFramebuffer, (lumaWidth + 7) / 8, (lumaHeight + 7) / 8, in.lumaBefore, in.lumaNow, 0);
        in.analysed = true;
    }
    gl.UseProgram(interpolatePrograms_[2]);
    gl.Uniform1f(gl.GetUniformLocation(interpolatePrograms_[2], "scale"), scale);
    gl.Uniform1f(gl.GetUniformLocation(interpolatePrograms_[2], "phase"), std::clamp(frame.phase, 0.0f, 1.0f));
    gl.Uniform1i(gl.GetUniformLocation(interpolatePrograms_[2], "vectors"), 2);
    Pass(interpolatePrograms_[2], in.frameFramebuffer, width_, height_, in.before, texture_, in.vectors);
    return in.frame;
}

GLuint GlPresenter::RunSmaa(GLuint picture)
{
    if (smaaPrograms_[0] == 0 || smaaPrograms_[1] == 0 || smaaPrograms_[2] == 0 || width_ == 0 || height_ == 0)
    {
        return 0;
    }
    Gl& gl = GetGl();
    PrepareSmaa(width_, height_);
    gl.Disable(GL_SCISSOR_TEST);
    gl.Disable(GL_BLEND);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.Viewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
    gl.BindVertexArray(vertexArray_);
    // Edges of the picture, the weights of the edges, the picture blended by them (the weights are the history sampler's)
    const GLuint inputs[3] = {picture, smaaTextures_[0], picture};
    for (u32 pass = 0; pass < 3; pass++)
    {
        gl.BindFramebuffer(GL_FRAMEBUFFER, smaaFramebuffers_[pass]);
        gl.ActiveTexture(GL_TEXTURE1);
        gl.BindTexture(GL_TEXTURE_2D, pass == 2 ? smaaTextures_[1] : 0);
        gl.ActiveTexture(GL_TEXTURE0);
        gl.BindTexture(GL_TEXTURE_2D, inputs[pass]);
        gl.UseProgram(smaaPrograms_[pass]);
        gl.Uniform4f(gl.GetUniformLocation(smaaPrograms_[pass], "uvRect"), 0, 0, 1, 1);
        gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    return smaaTextures_[2];
}

void GlPresenter::Draw(const WindowFrame& frame, bool picture, GLuint framebuffer)
{
    Gl& gl = GetGl();
    const SDL_FRect& dst = frame.place;
    // SMAA: the picture drawn is the blended one, plain
    GLuint source = texture_;
    PictureFilter filter = frame.filter;
    if (picture && texture_ != 0 && frame.phase >= 0.0f)
    {
        const GLuint between = RunInBetween(frame);
        source = between != 0 ? between : source;
    }
    if (filter == PictureFilter::Smaa)
    {
        filter = PictureFilter::Plain;
        const GLuint smaa = picture && texture_ != 0 ? RunSmaa(source) : 0;
        source = smaa != 0 ? smaa : source;
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    gl.Disable(GL_SCISSOR_TEST);
    gl.Disable(GL_BLEND);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.Viewport(0, 0, frame.width, frame.height);
    gl.ClearColor(0, 0, 0, 1);
    gl.Clear(GL_COLOR_BUFFER_BIT);
    const bool drawn = picture && texture_ != 0 && dst.w > 0 && dst.h > 0;
    // Reduce Flashing: the picture drawn into the next history texture, limited by the last, then that copied into the window
    const u32 placeWidth = static_cast<u32>(dst.w + 0.5f), placeHeight = static_cast<u32>(dst.h + 0.5f);
    const bool limited = drawn && frame.look.flashStep < 1.0f && placeWidth > 0 && placeHeight > 0;
    if (limited)
    {
        PrepareHistory(placeWidth, placeHeight);
        const u32 next = historyLast_ ^ 1;
        gl.BindFramebuffer(GL_FRAMEBUFFER, historyFramebuffers_[next]);
        gl.Viewport(0, 0, static_cast<GLsizei>(placeWidth), static_cast<GLsizei>(placeHeight));
        PictureLook look = frame.look;
        look.flashStep = historyHeld_ ? look.flashStep : 1.0f;
        DrawPicture(source, width_, height_, static_cast<f32>(placeWidth), static_cast<f32>(placeHeight), filter,
                    frame.scaling, look, frame, history_[historyLast_]);
        historyLast_ = next;
        historyHeld_ = true;
        gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    }
    else if (frame.look.flashStep >= 1.0f)
    {
        historyHeld_ = false;
    }
    if (drawn)
    {
        gl.Viewport(static_cast<GLint>(dst.x), static_cast<GLint>(frame.height - dst.y - dst.h), static_cast<GLsizei>(dst.w),
                    static_cast<GLsizei>(dst.h));
        if (limited)
        {
            DrawPicture(history_[historyLast_], placeWidth, placeHeight, dst.w, dst.h, PictureFilter::Plain, PictureScaling::Smooth,
                        PictureLook{}, frame, history_[historyLast_]);
        }
        else
        {
            DrawPicture(source, width_, height_, dst.w, dst.h, filter, frame.scaling, frame.look, frame, source);
        }
    }
    gl.Viewport(0, 0, frame.width, frame.height);
    if (overlay_ != nullptr)
    {
        Ui::MenusDraw(*overlay_, frame.width, frame.height, frame.pixelScale, dst);
    }
}

void GlPresenter::DrawPicture(GLuint picture, u32 width, u32 height, f32 viewWidth, f32 viewHeight, PictureFilter filter,
                              PictureScaling scaling, const PictureLook& look, const WindowFrame& frame, GLuint history)
{
    Gl& gl = GetGl();
    const GLint sampling = static_cast<GLint>(scaling == PictureScaling::Pixelated ? GL_NEAREST : GL_LINEAR);
    gl.ActiveTexture(GL_TEXTURE1);
    gl.BindTexture(GL_TEXTURE_2D, history);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, picture);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, sampling);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, sampling);
    // The CRT filter, else FXAA, else the plain picture (a filter whose program didn't build: the plain picture)
    GLuint program = filter == PictureFilter::Crt && crtProgram_ != 0    ? crtProgram_
                     : filter == PictureFilter::Fxaa && fxaaProgram_ != 0 ? fxaaProgram_
                                                                          : program_;
    gl.UseProgram(program);
    gl.Uniform4f(gl.GetUniformLocation(program, "uvRect"), 0, 0, 1, 1);
    gl.Uniform4f(gl.GetUniformLocation(program, "look"), look.brightness, look.power, static_cast<f32>(look.colourFilter),
                 look.flashStep);
    gl.Uniform4f(gl.GetUniformLocation(program, "scaling"), scaling == PictureScaling::Sharp ? 1.0f : 0.0f, 0, 0, 0);
    gl.Uniform2f(gl.GetUniformLocation(program, "texel"), 1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height));
    gl.Uniform2f(gl.GetUniformLocation(program, "viewSize"), viewWidth, viewHeight);
    if (program == crtProgram_)
    {
        gl.Uniform2f(gl.GetUniformLocation(program, "pictureSize"), frame.pictureLines[0], frame.pictureLines[1]);
    }
    gl.BindVertexArray(vertexArray_);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void GlPresenter::PrepareHistory(u32 width, u32 height)
{
    if (history_[0] != 0 && historyWidth_ == width && historyHeight_ == height)
    {
        return;
    }
    Gl& gl = GetGl();
    if (history_[0] == 0)
    {
        gl.GenTextures(2, history_);
        gl.GenFramebuffers(2, historyFramebuffers_);
    }
    for (u32 i = 0; i < 2; i++)
    {
        gl.BindTexture(GL_TEXTURE_2D, history_[i]);
        gl.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0,
                      GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gl.BindFramebuffer(GL_FRAMEBUFFER, historyFramebuffers_[i]);
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, history_[i], 0);
    }
    historyWidth_ = width;
    historyHeight_ = height;
    historyHeld_ = false;
}

// In-between frames: the picture in use copied when it is first shown (before the fence of its drawing, while its slot is the render
// thread's to leave alone), to be the picture before the next
void GlPresenter::KeepForInBetween(bool picture)
{
    if (!inBetween_ || !picture || !fromSlot_ || texture_ == 0 || interpolation_.latestFor == texture_ || interpolatePrograms_[3] == 0)
    {
        return;
    }
    Interpolation& in = interpolation_;
    if (in.latest == 0 || in.latestWidth != width_ || in.latestHeight != height_)
    {
        Target(&in.latest, &in.latestFramebuffer, width_, height_, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
        in.latestWidth = width_;
        in.latestHeight = height_;
        if (in.before == 0 || in.width != width_ || in.height != height_)
        {
            Target(&in.before, &in.beforeFramebuffer, width_, height_, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
            in.width = width_;
            in.height = height_;
            in.prevValid = false;
        }
    }
    Pass(interpolatePrograms_[3], in.latestFramebuffer, width_, height_, texture_, 0, 0);
    in.latestFor = texture_;
}

void* GlPresenter::Present(const WindowFrame& frame, bool picture)
{
    Gl& gl = GetGl();
    if (!vsyncSet_)
    {
        SDL_GL_SetSwapInterval(adaptive_ ? -1 : vsync_ ? 1 : 0);
        vsyncSet_ = true;
    }
    Draw(frame, picture, 0);
    KeepForInBetween(picture);
    void* drawn = nullptr;
    if (picture && texture_ != cpuTexture_)
    {
        drawn = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        gl.Flush();
    }
    SDL_GL_SwapWindow(window_);
    return drawn;
}

void GlPresenter::DropFence(void* fence)
{
    GetGl().DeleteSync(static_cast<GLsync>(fence));
}

bool GlPresenter::Capture(const WindowFrame& frame, bool picture, std::vector<u32>& pixels)
{
    Gl& gl = GetGl();
    SDL_GL_MakeCurrent(window_, windowContext_);
    const int width = frame.width, height = frame.height;
    GLuint target = 0, framebuffer = 0;
    gl.GenTextures(1, &target);
    gl.BindTexture(GL_TEXTURE_2D, target);
    gl.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl.GenFramebuffers(1, &framebuffer);
    gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    Draw(frame, picture, framebuffer);
    KeepForInBetween(picture);
    gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    std::vector<u32> rows(static_cast<size_t>(width) * height);
    pixels.resize(rows.size());
    gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rows.data());
    // (OpenGL's rows are bottom first)
    for (int y = 0; y < height; y++)
    {
        std::copy_n(&rows[static_cast<size_t>(height - 1 - y) * width], width, &pixels[static_cast<size_t>(y) * width]);
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.DeleteFramebuffers(1, &framebuffer);
    gl.DeleteTextures(1, &target);
    return true;
}
}

std::unique_ptr<Presenter> MakeGlPresenter() { return std::make_unique<GlPresenter>(); }
}

namespace NativeGraphics
{
// The OpenGL renderer's contexts (gldevice.cpp): the render thread's, or the window's where there's no render thread's
bool PresenterContext(SDL_Window** window, SDL_GLContext* context)
{
    Ps2::GlPresenter* p = Ps2::g_presenter;
    if (p == nullptr || p->window_ == nullptr || p->windowContext_ == nullptr)
    {
        return false;
    }
    *window = p->window_;
    *context = p->windowContext_;
    return true;
}

bool RenderContext(SDL_Window** window, SDL_GLContext* context)
{
    Ps2::GlPresenter* p = Ps2::g_presenter;
    if (!Ps2::t_onRenderThread || p == nullptr || p->renderContext_ == nullptr)
    {
        return false;
    }
    *window = p->renderWindow_;
    *context = p->renderContext_;
    return true;
}
}
