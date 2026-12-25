// The window's Vulkan presenter (ps2-native-runtime/docs/vulkan.md, step V4) drawn offscreen and compared with a CPU reference.
// A picture is given to the presenter (its CPU-pixels path, or a slot of the hand-over copied by the device, VulkanDevice::
// CopyPicture) and Capture draws the whole window into an image and reads it back. The reference is worked out here, pixel by
// pixel, from the maths of presentgl.cpp's shaders (the plain program with its sharp scaling and look, FXAA, the CRT filter, SMAA's
// three passes, Reduce Flashing's history) and the letterbox: the picture's place in the window, black round it.
//
// The tolerance of each case is stated with it, and the average difference of a frame is held to 0.1 of a step. Where nothing is
// mixed (pixelated scaling, no look) every byte must be the same (0). Where the GPU's sampler mixes four texels it does so with a
// fixed-point weight, so a colour may differ by up to 2 of 255; a float worked out and stored in a byte may differ by 1; SMAA's
// edges and weights are whole numbers or stored in a byte, so 1 where it draws whole pixels. FXAA's smooth case is the one
// exception, with its reason where it is set. The validation layer and its synchronisation validation are on, and any message
// from them fails the test. Exit 77 (ctest's skip) when the machine has no usable Vulkan.
//
//   PS2_VULKAN_VALIDATION=1 vulkan_present_test [--only NAME] [--picture GAME.png]
//
// With --picture the filters, scalings and looks are also run on a picture of the game's (a PNG from a replay's --snapshots folder).
//   PS2_VULKAN_VALIDATION=1 vulkan_present_test --swapchain WIDTHxHEIGHT [--expected FILE] [--hold MS]
//
// With --swapchain the presenter has a window of Vulkan's own and shows frames in it (SDL's offscreen video driver: a headless
// surface, nothing on show; the X11 one under Xvfb: a real window). --expected writes the last frame's reference, --hold keeps it
// up, for a screenshot to be compared with it (tools in docs/vulkan.md).
#include "hw/vulkandevice.h"
#include "ui/menus.h"
#include "ui/overlaydevice.h"
#include "presenter.h"
#include "vulkan_test_support.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <functional>
#include <string>
#include <memory>

// What the presenter's files ask of the program they are in. This test has no game and no menus: the log goes to the error stream,
// the menus' drawing is whatever the test sets (a few boxes and images), and the overlay's base class has no resources
namespace Ps2
{
// Everything logged, so a test can say what the presenter did (a swapchain made again, the present mode chosen)
std::vector<std::string> g_logged;

void Log(const char* format, ...)
{
    char text[512];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    std::fprintf(stderr, "  log: %s\n", text);
    g_logged.push_back(text);
}

namespace Ui
{
struct OverlayResources
{
};
OverlayDevice::OverlayDevice() = default;
OverlayDevice::~OverlayDevice() = default;

std::function<void(OverlayDevice&, int, int)> g_menus;
void MenusDraw(OverlayDevice& device, int pixelWidth, int pixelHeight, float, const SDL_FRect&)
{
    if (g_menus)
    {
        g_menus(device, pixelWidth, pixelHeight);
    }
}
}
}

namespace
{
using namespace NativeGraphics;
using namespace Ps2;
using namespace Ps2::Ui;

// ---- Pictures and the reference's tools

struct Rgb
{
    float r, g, b;
};

Rgb operator+(Rgb a, Rgb b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
Rgb operator-(Rgb a, Rgb b) { return {a.r - b.r, a.g - b.g, a.b - b.b}; }
Rgb operator*(Rgb a, float k) { return {a.r * k, a.g * k, a.b * k}; }
Rgb operator*(Rgb a, Rgb b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }

struct Image
{
    int width = 0;
    int height = 0;
    // RGBA, red in the lowest byte, rows top first
    std::vector<uint32_t> pixels;
    // Where FXAA's choice of its two results was too close to call (see RunPass), the other result; else the same as pixels. Empty
    // for an image that had no such choice
    std::vector<uint32_t> alternate;
};

uint32_t Pack(float r, float g, float b, float a)
{
    const auto byte = [](float x) { return static_cast<uint32_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
    return byte(r) | byte(g) << 8 | byte(b) << 16 | byte(a) << 24;
}

Rgb Texel(const Image& image, int x, int y)
{
    x = std::clamp(x, 0, image.width - 1);
    y = std::clamp(y, 0, image.height - 1);
    const uint32_t p = image.pixels[static_cast<size_t>(y) * image.width + x];
    return {(p & 255) / 255.0f, (p >> 8 & 255) / 255.0f, (p >> 16 & 255) / 255.0f};
}

// What texture() gives for a sampler that is linear or nearest, clamped at the edges (the texel's middle is at +0.5)
Rgb Bilinear(const Image& image, float u, float v)
{
    const float x = u * image.width - 0.5f, y = v * image.height - 0.5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    const Rgb top = Texel(image, x0, y0) * (1 - fx) + Texel(image, x0 + 1, y0) * fx;
    const Rgb bottom = Texel(image, x0, y0 + 1) * (1 - fx) + Texel(image, x0 + 1, y0 + 1) * fx;
    return top * (1 - fy) + bottom * fy;
}

Rgb Nearest(const Image& image, float u, float v)
{
    return Texel(image, static_cast<int>(std::floor(u * image.width)), static_cast<int>(std::floor(v * image.height)));
}

float Fract(float x) { return x - std::floor(x); }
float Mix(float a, float b, float t) { return a * (1 - t) + b * t; }

// A picture of everything the filters care about: a smooth gradient, colour bars, a lined box, a diagonal line, a ring, a
// chequer. The variant moves everything, so two variants differ nearly everywhere
Image MakePicture(int width, int height, int variant)
{
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<size_t>(width) * height);
    static const uint32_t bars[8][3] = {{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
                                        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0}};
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            uint32_t r = (x * 255 / (width - 1) + variant * 90) % 256, g = (y * 255 / (height - 1) + variant * 40) % 256, b = 128;
            if (variant != 0)
            {
                b = 40 + variant * 30;
            }
            if (y < height / 6)
            {
                const uint32_t* bar = bars[(x * 8 / width + variant) % 8];
                r = bar[0];
                g = bar[1];
                b = bar[2];
            }
            // A box with a one pixel line, a diagonal, a ring, a chequer
            const int bx = 4 + variant, by = height / 3, bw = width / 3, bh = height / 3;
            if ((x == bx || x == bx + bw || y == by || y == by + bh) && x >= bx && x <= bx + bw && y >= by && y <= by + bh)
            {
                r = g = b = 255;
            }
            if (std::abs((x - width / 2) * height - (y - height / 3) * (width / 2)) < width * 2 / 3 && x >= width / 2)
            {
                r = g = b = 0;
            }
            const float dx = x - width * 0.75f, dy = y - height * 0.75f, distance = std::sqrt(dx * dx + dy * dy);
            if (distance < height * 0.2f + variant && distance > height * 0.1f)
            {
                r = 255;
                g = 128;
                b = 0;
            }
            if (x < width / 4 && y >= height * 3 / 4 && ((x / 3 + y / 3) & 1) == 0)
            {
                r = g = b = 255 - variant * 100;
            }
            image.pixels[static_cast<size_t>(y) * width + x] = Pack(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
        }
    }
    return image;
}

// ---- The reference of a picture program (presentgl.cpp's shaders)

struct Pass
{
    PictureFilter filter = PictureFilter::Plain;
    PictureScaling scaling = PictureScaling::Smooth;
    PictureLook look;
    // The place the pass draws into (pixels, as the shader is given them), and the rectangle of whole pixels the GPU fills
    float viewWidth = 0;
    float viewHeight = 0;
    int width = 0;
    int height = 0;
    float lines[2] = {0, 0};
};

Rgb Daltonize(Rgb c, int kind)
{
    float l = 17.8824f * c.r + 43.5161f * c.g + 4.11935f * c.b;
    float m = 3.45565f * c.r + 27.1554f * c.g + 3.86714f * c.b;
    float s = 0.0299566f * c.r + 0.184309f * c.g + 1.46709f * c.b;
    if (kind == 1)
    {
        l = 2.02344f * m - 2.52581f * s;
    }
    else if (kind == 2)
    {
        m = 0.494207f * l + 1.24827f * s;
    }
    else
    {
        s = -0.395913f * l + 0.801109f * m;
    }
    const Rgb seen = {0.0809444479f * l - 0.130504409f * m + 0.116721066f * s,
                      -0.0102485335f * l + 0.0540193266f * m - 0.113614708f * s,
                      -0.000365296938f * l - 0.00412161469f * m + 0.693511405f * s};
    const Rgb lost = c - seen;
    return {c.r, c.g + (0.7f * lost.r + lost.g), c.b + (0.7f * lost.r + lost.b)};
}

// The look: brightness and gamma, the colour filter, a clamp, and Reduce Flashing's limit by the last frame's pixel
uint32_t Finish(Rgb c, const PictureLook& look, const Rgb* last)
{
    c = {std::pow(std::max(c.r, 0.0f), look.power) * look.brightness, std::pow(std::max(c.g, 0.0f), look.power) * look.brightness,
         std::pow(std::max(c.b, 0.0f), look.power) * look.brightness};
    const int kind = static_cast<int>(static_cast<float>(look.colourFilter) + 0.5f);
    if (kind > 0)
    {
        c = Daltonize(c, kind);
    }
    c = {std::clamp(c.r, 0.0f, 1.0f), std::clamp(c.g, 0.0f, 1.0f), std::clamp(c.b, 0.0f, 1.0f)};
    if (look.flashStep < 1.0f)
    {
        c = {std::min(c.r, last->r + look.flashStep), std::min(c.g, last->g + look.flashStep), std::min(c.b, last->b + look.flashStep)};
    }
    return Pack(c.r, c.g, c.b, 1.0f);
}

float Luma(Rgb c) { return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f; }

// The sharp scaling's place: whole pixels, mixed only at their edges
void SharpPlace(float* u, float* v, float sizeX, float sizeY, float viewX, float viewY)
{
    const float tx = *u * sizeX, ty = *v * sizeY;
    const float scaleX = std::max(std::floor(viewX / sizeX), 1.0f), scaleY = std::max(std::floor(viewY / sizeY), 1.0f);
    const float rangeX = 0.5f - 0.5f / scaleX, rangeY = 0.5f - 0.5f / scaleY;
    const float cx = Fract(tx) - 0.5f, cy = Fract(ty) - 0.5f;
    const float fx = (cx - std::clamp(cx, -rangeX, rangeX)) * scaleX + 0.5f, fy = (cy - std::clamp(cy, -rangeY, rangeY)) * scaleY + 0.5f;
    *u = (std::floor(tx) + fx) / sizeX;
    *v = (std::floor(ty) + fy) / sizeY;
}

// A pass over a picture into an image of the pass's size (the rectangle the GPU fills, a pixel's middle at +0.5)
Image RunPass(const Image& picture, const Pass& pass, const Image* last)
{
    Image out;
    out.width = pass.width;
    out.height = pass.height;
    out.pixels.resize(static_cast<size_t>(pass.width) * pass.height);
    const bool nearest = pass.scaling == PictureScaling::Pixelated;
    const auto sample = [&](float u, float v) { return nearest ? Nearest(picture, u, v) : Bilinear(picture, u, v); };
    const float texelX = 1.0f / picture.width, texelY = 1.0f / picture.height;
    for (int py = 0; py < pass.height; py++)
    {
        for (int px = 0; px < pass.width; px++)
        {
            const float u = (px + 0.5f) / pass.width, v = (py + 0.5f) / pass.height;
            Rgb other{};
            bool tie = false;
            Rgb limit = {0, 0, 0};
            if (last != nullptr)
            {
                limit = Texel(*last, px, py);
            }
            Rgb c{};
            if (pass.filter == PictureFilter::Fxaa)
            {
                const Rgb m = sample(u, v);
                const Rgb nw = sample(u - texelX, v - texelY), ne = sample(u + texelX, v - texelY);
                const Rgb sw = sample(u - texelX, v + texelY), se = sample(u + texelX, v + texelY);
                const float lm = Luma(m), lnw = Luma(nw), lne = Luma(ne), lsw = Luma(sw), lse = Luma(se);
                const float lowest = std::min(lm, std::min(std::min(lnw, lne), std::min(lsw, lse)));
                const float highest = std::max(lm, std::max(std::max(lnw, lne), std::max(lsw, lse)));
                float dx = -((lnw + lne) - (lsw + lse)), dy = (lnw + lsw) - (lne + lse);
                const float reduce = std::max((lnw + lne + lsw + lse) * 0.25f * (1.0f / 8.0f), 1.0f / 128.0f);
                const float smallest = 1.0f / (std::min(std::fabs(dx), std::fabs(dy)) + reduce);
                dx = std::clamp(dx * smallest, -8.0f, 8.0f) * texelX;
                dy = std::clamp(dy * smallest, -8.0f, 8.0f) * texelY;
                const Rgb a = (sample(u + dx * (1.0f / 3.0f - 0.5f), v + dy * (1.0f / 3.0f - 0.5f)) +
                               sample(u + dx * (2.0f / 3.0f - 0.5f), v + dy * (2.0f / 3.0f - 0.5f))) * 0.5f;
                const Rgb b = a * 0.5f + (sample(u - dx * 0.5f, v - dy * 0.5f) + sample(u + dx * 0.5f, v + dy * 0.5f)) * 0.25f;
                const float lb = Luma(b);
                const bool takeA = lb < lowest || lb > highest;
                c = takeA ? a : b;
                // FXAA chooses between two colours by whether b's luma is outside the range of its neighbours' lumas. A GPU's
                // sampler mixes with fixed-point weights, so a luma within a few thousandths of that edge may fall on either side:
                // there either colour is accepted
                if (std::min(std::fabs(lb - lowest), std::fabs(lb - highest)) < 0.01f)
                {
                    if (out.alternate.empty())
                    {
                        out.alternate.assign(out.pixels.size(), 0);
                    }
                    other = takeA ? b : a;
                    tie = true;
                }
            }
            else if (pass.filter == PictureFilter::Crt)
            {
                const float tx = 1.0f / pass.lines[0];
                const Rgb beam = sample(u, v) * 0.5f + sample(u - tx, v) * 0.25f + sample(u + tx, v) * 0.25f;
                const float row = Fract(v * pass.lines[1]);
                const float brightness = std::max(std::max(beam.r, beam.g), beam.b);
                const float depth = Mix(0.35f, 0.12f, brightness);
                const float line = 1.0f - depth * std::pow(std::fabs(row - 0.5f) * 2.0f, 2.0f);
                const float column = std::fmod(std::floor(u * pass.viewWidth), 3.0f);
                Rgb grille = {1, 1, 1};
                if (pass.viewWidth >= pass.lines[0] * 2.0f)
                {
                    grille = column == 0.0f ? Rgb{1.0f, 0.94f, 0.94f} : column == 1.0f ? Rgb{0.94f, 1.0f, 0.94f} : Rgb{0.94f, 0.94f, 1.0f};
                }
                const float cx = u * 2.0f - 1.0f, cy = v * 2.0f - 1.0f;
                const float vignette = 1.0f - 0.08f * (cx * cx * 0.5f + cy * cy * 0.5f);
                c = beam * line * grille * 1.12f * vignette;
                c = {std::clamp(c.r, 0.0f, 1.0f), std::clamp(c.g, 0.0f, 1.0f), std::clamp(c.b, 0.0f, 1.0f)};
            }
            else
            {
                float su = u, sv = v;
                if (pass.scaling == PictureScaling::Sharp)
                {
                    SharpPlace(&su, &sv, static_cast<float>(picture.width), static_cast<float>(picture.height), pass.viewWidth, pass.viewHeight);
                }
                c = sample(su, sv);
            }
            const size_t at = static_cast<size_t>(py) * pass.width + px;
            out.pixels[at] = Finish(c, pass.look, &limit);
            if (!out.alternate.empty())
            {
                out.alternate[at] = tie ? Finish(other, pass.look, &limit) : out.pixels[at];
            }
        }
    }
    if (!out.alternate.empty())
    {
        // (rows before the first tie were left zero: they have none)
        for (size_t i = 0; i < out.pixels.size(); i++)
        {
            if (out.alternate[i] == 0)
            {
                out.alternate[i] = out.pixels[i];
            }
        }
    }
    return out;
}

// ---- SMAA's three passes (smaa_shaders.h)

// A byte as the GPU's target keeps a float
float Quantise(float x) { return std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f) / 255.0f; }

Image SmaaEdges(const Image& picture)
{
    Image out = picture;
    const auto luma = [&](int x, int y) {
        const Rgb c = Texel(picture, x, y);
        return c.r * 0.2126f + c.g * 0.7152f + c.b * 0.0722f;
    };
    for (int y = 0; y < picture.height; y++)
    {
        for (int x = 0; x < picture.width; x++)
        {
            const float c = luma(x, y), l = luma(x - 1, y), t = luma(x, y - 1), r = luma(x + 1, y), b = luma(x, y + 1);
            const float left = std::fabs(c - l), top = std::fabs(c - t);
            float biggest = std::max(std::max(left, top), std::max(std::fabs(c - r), std::fabs(c - b)));
            biggest = std::max(biggest, std::max(std::fabs(l - luma(x - 2, y)), std::fabs(t - luma(x, y - 2))));
            out.pixels[static_cast<size_t>(y) * picture.width + x] =
                Pack(left >= 0.1f && left * 2.0f >= biggest ? 1.0f : 0.0f, top >= 0.1f && top * 2.0f >= biggest ? 1.0f : 0.0f, 0.0f, 1.0f);
        }
    }
    return out;
}

struct Smaa
{
    const Image* edges;
    int width, height;

    float Edge(int x, int y, int channel) const
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
        {
            return 0.0f;
        }
        const uint32_t p = edges->pixels[static_cast<size_t>(y) * width + x];
        return (p >> (8 * channel) & 255) / 255.0f;
    }
    static float Positive(float x0, float x1, float y0, float y1)
    {
        const float w = x1 - x0;
        if (y0 >= 0.0f && y1 >= 0.0f)
        {
            return 0.5f * (y0 + y1) * w;
        }
        if (y0 <= 0.0f && y1 <= 0.0f)
        {
            return 0.0f;
        }
        const float high = std::max(y0, y1), low = std::min(y0, y1);
        return 0.5f * w * high * high / (high - low);
    }
    static void Piece(float k, float xa, float xb, float ya, float yb, float* x, float* y)
    {
        const float lo = std::max(k, xa), hi = std::min(k + 1.0f, xb);
        if (hi <= lo)
        {
            *x = *y = 0.0f;
            return;
        }
        const float y0 = Mix(ya, yb, (lo - xa) / (xb - xa)), y1 = Mix(ya, yb, (hi - xa) / (xb - xa));
        *x = Positive(lo, hi, y0, y1);
        *y = Positive(lo, hi, -y0, -y1);
    }
    float End(int qx, int qy, int ax, int ay, int crossing) const
    {
        const bool own = Edge(qx, qy, crossing) > 0.5f, other = Edge(qx - ax, qy - ay, crossing) > 0.5f;
        if (own == other)
        {
            return 0.0f;
        }
        const bool goesOn = own ? Edge(qx + ax, qy + ay, crossing) > 0.5f : Edge(qx - ax * 2, qy - ay * 2, crossing) > 0.5f;
        return (own ? 0.5f : -0.5f) * (goesOn ? 0.25f : 1.0f);
    }
    void Line(int px, int py, bool vertical, float* x, float* y) const
    {
        *x = *y = 0.0f;
        const int lineChannel = vertical ? 0 : 1, crossing = vertical ? 1 : 0;
        const int alongX = vertical ? 0 : 1, alongY = vertical ? 1 : 0, acrossX = vertical ? 1 : 0, acrossY = vertical ? 0 : 1;
        if (Edge(px, py, lineChannel) < 0.5f)
        {
            return;
        }
        int before = 0, after = 0;
        for (int i = 0; i < 24; i++)
        {
            const int qx = px - alongX * before, qy = py - alongY * before;
            if (Edge(qx, qy, crossing) > 0.5f || Edge(qx - acrossX, qy - acrossY, crossing) > 0.5f ||
                Edge(qx - alongX, qy - alongY, lineChannel) < 0.5f)
            {
                break;
            }
            before++;
        }
        for (int i = 0; i < 24; i++)
        {
            const int qx = px + alongX * after, qy = py + alongY * after;
            if (Edge(qx + alongX, qy + alongY, crossing) > 0.5f || Edge(qx + alongX - acrossX, qy + alongY - acrossY, crossing) > 0.5f ||
                Edge(qx + alongX, qy + alongY, lineChannel) < 0.5f)
            {
                break;
            }
            after++;
        }
        const float a = End(px - alongX * before, py - alongY * before, acrossX, acrossY, crossing);
        const float b = End(px + alongX * (after + 1), py + alongY * (after + 1), acrossX, acrossY, crossing);
        const float span = static_cast<float>(before + after + 1);
        const float k = static_cast<float>(before);
        float x1, y1, x2, y2;
        if (a * b > 0.0f)
        {
            Piece(k, 0.0f, span * 0.5f, a, 0.0f, &x1, &y1);
            Piece(k, span * 0.5f, span, 0.0f, b, &x2, &y2);
            *x = x1 + x2;
            *y = y1 + y2;
            return;
        }
        Piece(k, 0.0f, span, a, b, x, y);
    }
};

Image SmaaWeights(const Image& edges)
{
    Image out = edges;
    const Smaa smaa = {&edges, edges.width, edges.height};
    for (int y = 0; y < edges.height; y++)
    {
        for (int x = 0; x < edges.width; x++)
        {
            float w[4] = {0, 0, 0, 0}, ignored;
            const uint32_t here = edges.pixels[static_cast<size_t>(y) * edges.width + x];
            const bool hereX = (here & 255) > 127, hereY = (here >> 8 & 255) > 127;
            if (hereY)
            {
                smaa.Line(x, y, false, &w[0], &ignored);
            }
            if (smaa.Edge(x, y + 1, 1) > 0.5f)
            {
                smaa.Line(x, y + 1, false, &ignored, &w[1]);
            }
            if (hereX)
            {
                smaa.Line(x, y, true, &w[2], &ignored);
            }
            if (smaa.Edge(x + 1, y, 0) > 0.5f)
            {
                smaa.Line(x + 1, y, true, &ignored, &w[3]);
            }
            out.pixels[static_cast<size_t>(y) * edges.width + x] = Pack(w[0], w[1], w[2], w[3]);
        }
    }
    return out;
}

Image SmaaBlend(const Image& picture, const Image& weights)
{
    Image out = picture;
    for (int y = 0; y < picture.height; y++)
    {
        for (int x = 0; x < picture.width; x++)
        {
            const uint32_t p = weights.pixels[static_cast<size_t>(y) * picture.width + x];
            float w[4] = {(p & 255) / 255.0f, (p >> 8 & 255) / 255.0f, (p >> 16 & 255) / 255.0f, (p >> 24 & 255) / 255.0f};
            float total = w[0] + w[1] + w[2] + w[3];
            if (total > 1.0f)
            {
                for (float& each : w)
                {
                    each /= total;
                }
                total = 1.0f;
            }
            const Rgb c = Texel(picture, x, y) * (1.0f - total) + Texel(picture, x, y - 1) * w[0] + Texel(picture, x, y + 1) * w[1] +
                          Texel(picture, x - 1, y) * w[2] + Texel(picture, x + 1, y) * w[3];
            out.pixels[static_cast<size_t>(y) * picture.width + x] = Pack(c.r, c.g, c.b, 1.0f);
        }
    }
    return out;
}

Image Smaa3(const Image& picture)
{
    const Image edges = SmaaEdges(picture);
    const Image weights = SmaaWeights(edges);
    return SmaaBlend(picture, weights);
}

// ---- A whole window frame (the presenter's Draw, worked out here)

struct Reference
{
    // Reduce Flashing: the two images, the one drawn last, whether there is one
    Image history[2];
    int last = 0;
    bool held = false;
    int historyWidth = 0, historyHeight = 0;
    // The last frame's pixels where FXAA's choice was too close to call, as the window (empty when none were)
    std::vector<uint32_t> alternate;

    // The window's pixels (RGBA, top row first) for this frame; the picture null: none. Overlay draws are applied by the caller
    std::vector<uint32_t> Frame(const Image* picture, const WindowFrame& wf)
    {
        std::vector<uint32_t> window(static_cast<size_t>(wf.width) * wf.height, 0xFF000000u);
        alternate.clear();
        const SDL_FRect& dst = wf.place;
        const bool drawn = picture != nullptr && dst.w > 0 && dst.h > 0;
        if (!drawn)
        {
            return window;
        }
        Image source = *picture;
        PictureFilter filter = wf.filter;
        if (filter == PictureFilter::Smaa)
        {
            filter = PictureFilter::Plain;
            source = Smaa3(source);
        }
        // The rectangle of whole pixels the viewport is, as OpenGL counted it from the bottom
        const int glBottom = static_cast<int>(static_cast<float>(wf.height) - dst.y - dst.h);
        const int vx = static_cast<int>(dst.x), vw = static_cast<int>(dst.w), vh = static_cast<int>(dst.h);
        const int vy = wf.height - glBottom - vh;
        const int placeWidth = static_cast<int>(dst.w + 0.5f), placeHeight = static_cast<int>(dst.h + 0.5f);
        const bool limited = wf.look.flashStep < 1.0f && placeWidth > 0 && placeHeight > 0;
        Image shown;
        Pass pass;
        pass.filter = filter;
        pass.scaling = wf.scaling;
        pass.look = wf.look;
        pass.lines[0] = wf.pictureLines[0];
        pass.lines[1] = wf.pictureLines[1];
        if (limited)
        {
            if (historyWidth != placeWidth || historyHeight != placeHeight)
            {
                historyWidth = placeWidth;
                historyHeight = placeHeight;
                held = false;
            }
            pass.look.flashStep = held ? wf.look.flashStep : 1.0f;
            pass.viewWidth = static_cast<float>(placeWidth);
            pass.viewHeight = static_cast<float>(placeHeight);
            pass.width = placeWidth;
            pass.height = placeHeight;
            history[last ^ 1] = RunPass(source, pass, held ? &history[last] : nullptr);
            last ^= 1;
            held = true;
            // That drawn into the window, plain
            Pass final;
            final.look = PictureLook{};
            final.viewWidth = dst.w;
            final.viewHeight = dst.h;
            final.width = vw;
            final.height = vh;
            shown = RunPass(history[last], final, nullptr);
        }
        else
        {
            if (wf.look.flashStep >= 1.0f)
            {
                held = false;
            }
            pass.viewWidth = dst.w;
            pass.viewHeight = dst.h;
            pass.width = vw;
            pass.height = vh;
            shown = RunPass(source, pass, nullptr);
        }
        for (int y = 0; y < vh; y++)
        {
            for (int x = 0; x < vw; x++)
            {
                const int wx = vx + x, wy = vy + y;
                if (wx >= 0 && wy >= 0 && wx < wf.width && wy < wf.height)
                {
                    window[static_cast<size_t>(wy) * wf.width + wx] = shown.pixels[static_cast<size_t>(y) * vw + x];
                }
            }
        }
        if (!shown.alternate.empty())
        {
            alternate = window;
            for (int y = 0; y < vh; y++)
            {
                for (int x = 0; x < vw; x++)
                {
                    const int wx = vx + x, wy = vy + y;
                    if (wx >= 0 && wy >= 0 && wx < wf.width && wy < wf.height)
                    {
                        alternate[static_cast<size_t>(wy) * wf.width + wx] = shown.alternate[static_cast<size_t>(y) * vw + x];
                    }
                }
            }
        }
        return window;
    }
};

// ---- Comparing

// The most the average byte of a frame may differ by (a byte's own rounding is up to 0.5; most frames are far under)
constexpr double MeanLimit = 0.1;

// The largest difference in any byte of any pixel, the number of bytes over the tolerance, and where the first is. False when any
// byte is over
bool Compare(const char* what, const std::vector<uint32_t>& got, const std::vector<uint32_t>& expected, int width, int tolerance,
             const std::vector<uint32_t>& alternate = {}, double meanLimit = MeanLimit)
{
    if (got.size() != expected.size())
    {
        std::fprintf(stderr, "FAIL %s: %zu pixels, expected %zu\n", what, got.size(), expected.size());
        VkTest::g_failures++;
        return false;
    }
    int largest = 0;
    size_t over = 0, first = 0, tied = 0;
    double total = 0.0;
    const auto worst = [](uint32_t a, uint32_t b) {
        int most = 0;
        for (int shift = 0; shift < 32; shift += 8)
        {
            most = std::max(most, std::abs(static_cast<int>(a >> shift & 255) - static_cast<int>(b >> shift & 255)));
        }
        return most;
    };
    for (size_t i = 0; i < got.size(); i++)
    {
        // A pixel whose FXAA choice was too close to call may be either result (the one nearer is the one measured)
        const bool tie = !alternate.empty() && alternate[i] != expected[i];
        const uint32_t reference = tie && worst(got[i], alternate[i]) < worst(got[i], expected[i]) ? alternate[i] : expected[i];
        tied += tie ? 1 : 0;
        for (int shift = 0; shift < 32; shift += 8)
        {
            const int difference = std::abs(static_cast<int>(got[i] >> shift & 255) - static_cast<int>(reference >> shift & 255));
            largest = std::max(largest, difference);
            total += difference;
            if (difference > tolerance)
            {
                if (over == 0)
                {
                    first = i;
                }
                over++;
            }
        }
    }
    // The average difference too: a wrong constant moves many pixels a little, which a few large differences at edges don't show
    const double mean = total / (static_cast<double>(got.size()) * 4.0);
    std::printf("  %-44s largest difference %d (tolerance %d), mean %.4f%s", what, largest, tolerance, mean, tied == 0 ? "\n" : "");
    if (tied != 0)
    {
        std::printf(", %zu pixels where FXAA's choice was too close to call\n", tied);
    }
    if (mean > meanLimit)
    {
        std::fprintf(stderr, "FAIL %s: the mean difference %.4f is over %.2f\n", what, mean, meanLimit);
        VkTest::g_failures++;
        return false;
    }
    if (over != 0)
    {
        char other[32] = "";
        if (!alternate.empty() && alternate[first] != expected[first])
        {
            std::snprintf(other, sizeof(other), " or %08x", alternate[first]);
        }
        std::fprintf(stderr, "FAIL %s: %zu bytes differ by more than %d; first at %zu,%zu got %08x, expected %08x%s\n", what, over, tolerance,
                     first % width, first / width, got[first], expected[first], other);
        VkTest::g_failures++;
        return false;
    }
    return true;
}

// ---- The cases

const char* g_only = nullptr;

bool Wanted(const char* name) { return g_only == nullptr || std::strcmp(g_only, name) == 0; }

Gs::DisplayImage ImageOf(const Image& image)
{
    Gs::DisplayImage out;
    out.width = static_cast<u32>(image.width);
    out.height = static_cast<u32>(image.height);
    out.pixels = image.pixels;
    return out;
}

WindowFrame FrameOf(int width, int height, SDL_FRect place, PictureFilter filter, PictureScaling scaling, PictureLook look, float lines0,
                    float lines1)
{
    WindowFrame frame{};
    frame.width = width;
    frame.height = height;
    frame.pixelScale = 1.0f;
    frame.place = place;
    frame.filter = filter;
    frame.scaling = scaling;
    frame.look = look;
    frame.pictureLines[0] = lines0;
    frame.pictureLines[1] = lines1;
    frame.phase = -1.0f;
    return frame;
}

PictureLook Look(float brightness, float gamma, int colourFilter, float flashStep)
{
    PictureLook look;
    look.brightness = brightness;
    look.power = 1.0f / gamma;
    look.colourFilter = colourFilter;
    look.flashStep = flashStep;
    return look;
}

struct Context
{
    std::unique_ptr<Presenter> presenter;
    Reference reference;
};

// One frame drawn by the presenter and by the reference, compared
void Case(Context& context, const char* name, const Image& picture, const WindowFrame& frame, int tolerance, double meanLimit = MeanLimit)
{
    context.presenter->UsePixels(ImageOf(picture));
    std::vector<uint32_t> got;
    CHECK(context.presenter->Capture(frame, true, got));
    const std::vector<uint32_t> expected = context.reference.Frame(&picture, frame);
    Compare(name, got, expected, frame.width, tolerance, context.reference.alternate, meanLimit);
}

void TestPlainScalings(Context& context)
{
    const Image picture = MakePicture(48, 36, 0);
    const SDL_FRect place = {2, 4, 96, 72};
    const PictureLook plain;
    // A window of an odd size, the picture twice its size at an offset: pixelated is a copy of whole pixels
    Case(context, "plain pixelated, 2x, window 101x77", picture, FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Pixelated, plain, 48, 36), 0);
    Case(context, "plain smooth, 2x", picture, FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), 2);
    Case(context, "plain sharp, 2x", picture, FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Sharp, plain, 48, 36), 2);
    // One to one: each texel's middle is a pixel's, so smooth copies too
    Case(context, "plain smooth, 1x, window 64x64", picture, FrameOf(64, 64, {7, 9, 48, 36}, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), 0);
    // Not a whole number of times (the sharp scaling's whole pixels with soft edges)
    Case(context, "plain sharp, 2.5x", picture, FrameOf(130, 100, {5, 3, 120, 90}, PictureFilter::Plain, PictureScaling::Sharp, plain, 48, 36), 2);
    // A place that isn't whole pixels: the viewport takes the whole pixels, the shader the fractions
    Case(context, "plain smooth, fractional place", picture, FrameOf(101, 77, {1.5f, 3.25f, 95.6f, 71.7f}, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), 2);
    // A tiny window and a place with no size: black
    Case(context, "plain, window 7x5", picture, FrameOf(7, 5, {0, 0, 4, 3}, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), 2);
    Case(context, "no place: black", picture, FrameOf(40, 30, {5, 5, 0, 0}, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), 0);
}

void TestFilters(Context& context)
{
    const Image picture = MakePicture(48, 36, 0);
    const SDL_FRect place = {2, 4, 96, 72};
    const PictureLook plain;
    // (FXAA divides by a small number to find its direction: a fixed-point weight in the sampler can move a pixel on an edge by several
    // steps; its pixelated draw, with nothing for the sampler to mix, is held to 3)
    Case(context, "FXAA smooth", picture, FrameOf(101, 77, place, PictureFilter::Fxaa, PictureScaling::Smooth, plain, 48, 36), 8);
    Case(context, "FXAA pixelated", picture, FrameOf(101, 77, place, PictureFilter::Fxaa, PictureScaling::Pixelated, plain, 48, 36), 2);
    Case(context, "CRT smooth, 2x (grille on)", picture, FrameOf(101, 77, place, PictureFilter::Crt, PictureScaling::Smooth, plain, 48, 36), 2);
    Case(context, "CRT pixelated, 1x (grille off)", picture, FrameOf(64, 64, {7, 9, 48, 36}, PictureFilter::Crt, PictureScaling::Pixelated, plain, 48, 36), 1);
    Case(context, "SMAA smooth", picture, FrameOf(101, 77, place, PictureFilter::Smaa, PictureScaling::Smooth, plain, 48, 36), 2);
    Case(context, "SMAA pixelated", picture, FrameOf(101, 77, place, PictureFilter::Smaa, PictureScaling::Pixelated, plain, 48, 36), 1);
    Case(context, "SMAA sharp", picture, FrameOf(101, 77, place, PictureFilter::Smaa, PictureScaling::Sharp, plain, 48, 36), 2);
    // Another picture of the same size (the SMAA images are kept), and one of another size (they are made again)
    Case(context, "SMAA, another picture", MakePicture(48, 36, 1), FrameOf(101, 77, place, PictureFilter::Smaa, PictureScaling::Pixelated, plain, 48, 36), 1);
    Case(context, "SMAA, a picture of 40x30", MakePicture(40, 30, 2), FrameOf(101, 77, place, PictureFilter::Smaa, PictureScaling::Pixelated, plain, 40, 30), 1);
}

void TestLooks(Context& context)
{
    const Image picture = MakePicture(48, 36, 0);
    const SDL_FRect place = {2, 4, 96, 72};
    const auto draw = [&](const char* name, PictureFilter filter, PictureLook look, int tolerance) {
        Case(context, name, picture, FrameOf(101, 77, place, filter, PictureScaling::Pixelated, look, 48, 36), tolerance);
    };
    // (a brightness whose products with a byte seldom fall exactly between two bytes: there a float rounds either way)
    draw("look: brightness 0.73", PictureFilter::Plain, Look(0.73f, 1.0f, 0, 1.0f), 1);
    draw("look: gamma 1.4", PictureFilter::Plain, Look(1.0f, 1.4f, 0, 1.0f), 1);
    draw("look: brightness 1.3, gamma 0.8", PictureFilter::Plain, Look(1.3f, 0.8f, 0, 1.0f), 1);
    draw("look: protanopia filter", PictureFilter::Plain, Look(1.0f, 1.0f, 1, 1.0f), 1);
    draw("look: deuteranopia filter", PictureFilter::Plain, Look(1.0f, 1.0f, 2, 1.0f), 1);
    draw("look: tritanopia filter", PictureFilter::Plain, Look(1.0f, 1.0f, 3, 1.0f), 1);
    draw("look: CRT with filter 2 and brightness 0.9", PictureFilter::Crt, Look(0.9f, 1.0f, 2, 1.0f), 1);
    draw("look: FXAA with gamma 1.2", PictureFilter::Fxaa, Look(1.0f, 1.2f, 0, 1.0f), 2);
}

// Reduce Flashing: each frame a pixel brightens by at most the step, over several frames, a size change and the look turned off
void TestReduceFlashing(Context& context)
{
    const SDL_FRect place = {2, 4, 96, 72};
    const Image dark = MakePicture(48, 36, 0), bright = MakePicture(48, 36, 1);
    const PictureLook limited = Look(1.0f, 1.0f, 0, 0.2f);
    const auto draw = [&](const char* name, const Image& picture, SDL_FRect where, PictureLook look, PictureScaling scaling, int tolerance) {
        Case(context, name, picture, FrameOf(101, 77, where, PictureFilter::Plain, scaling, look, 48, 36), tolerance);
    };
    // (the first frame has nothing before it: shown whole)
    draw("flashing: first frame", dark, place, limited, PictureScaling::Smooth, 2);
    draw("flashing: a flash, frame 2", bright, place, limited, PictureScaling::Smooth, 2);
    draw("flashing: frame 3, the same", bright, place, limited, PictureScaling::Smooth, 2);
    draw("flashing: frame 4, back to dark", dark, place, limited, PictureScaling::Smooth, 2);
    // A place of another size: the history starts again
    draw("flashing: a smaller place", bright, {4, 4, 64, 48}, limited, PictureScaling::Smooth, 2);
    draw("flashing: its next frame", dark, {4, 4, 64, 48}, limited, PictureScaling::Smooth, 2);
    // The limit turned off and on again: the history starts again
    draw("flashing: off", bright, place, PictureLook{}, PictureScaling::Smooth, 2);
    draw("flashing: on again, first frame", dark, place, limited, PictureScaling::Smooth, 2);
    draw("flashing: pixelated and a look, frame 2", bright, place, Look(0.9f, 1.0f, 2, 0.3f), PictureScaling::Pixelated, 2);
}

// The picture's size changes and returns (the images are made again each time) and nothing is drawn (no picture)
void TestSizes(Context& context)
{
    const SDL_FRect place = {2, 4, 96, 72};
    const PictureLook plain;
    for (const int width : {48, 20, 60, 48})
    {
        const int height = width * 3 / 4;
        char name[64];
        std::snprintf(name, sizeof(name), "picture of %dx%d", width, height);
        Case(context, name, MakePicture(width, height, 0), FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Pixelated, plain, static_cast<float>(width), static_cast<float>(height)), 0);
    }
    // A frame with no picture: black, and the picture comes back
    std::vector<uint32_t> got;
    CHECK(context.presenter->Capture(FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Smooth, plain, 48, 36), false, got));
    Compare("no picture: black", got, std::vector<uint32_t>(101 * 77, 0xFF000000u), 101, 0);
    u32 width = 0, height = 0;
    context.presenter->PictureSize(&width, &height);
    CHECK(width == 48 && height == 36);
}

// ---- The PC menus' overlay over the picture

// A box (mode 0) as the overlay's list has it: its rectangle, a flat colour, and nothing soft about its edge
OverlayDraw BoxDraw(float x, float y, float width, float height, const float colour[4], u32 first)
{
    OverlayDraw draw{};
    draw.uniforms.rect[0] = x;
    draw.uniforms.rect[1] = y;
    draw.uniforms.rect[2] = width;
    draw.uniforms.rect[3] = height;
    std::copy(colour, colour + 4, draw.uniforms.fillTop);
    // (fillBottom's alpha below 0: the one colour)
    draw.uniforms.fillBottom[3] = -1.0f;
    draw.uniforms.tint[0] = draw.uniforms.tint[1] = draw.uniforms.tint[2] = draw.uniforms.tint[3] = 1.0f;
    draw.uniforms.scale = 1.0f;
    draw.uniforms.mode = 0;
    draw.first = first;
    draw.count = 6;
    return draw;
}

void QuadVertexes(OverlayDrawList& list, float x, float y, float width, float height)
{
    const OverlayVertex corners[4] = {{x, y, 0, 0}, {x + width, y, 1, 0}, {x, y + height, 0, 1}, {x + width, y + height, 1, 1}};
    for (const int i : {0, 1, 2, 1, 3, 2})
    {
        list.vertexes.push_back(corners[i]);
    }
}

void TestOverlay(Context& context)
{
    const Image picture = MakePicture(48, 36, 0);
    const int width = 101, height = 77;
    const WindowFrame frame = FrameOf(width, height, {2, 4, 96, 72}, PictureFilter::Plain, PictureScaling::Pixelated, PictureLook{}, 48, 36);
    // A texture of 4x4 RGBA with a varied alpha, and one channel of glyph coverage, made by the overlay's device
    uint32_t colours[16];
    for (int i = 0; i < 16; i++)
    {
        colours[i] = Pack(i / 15.0f, 1.0f - i / 15.0f, (i * 7 % 16) / 15.0f, 1.0f);
    }
    uint8_t coverage[16];
    for (int i = 0; i < 16; i++)
    {
        coverage[i] = static_cast<uint8_t>(i * 17);
    }
    OverlayTexture imageTexture = 0, glyphTexture = 0;
    int draws = 0;
    Ui::g_menus = [&](OverlayDevice& device, int w, int h) {
        if (imageTexture == 0)
        {
            imageTexture = device.MakeTexture(4, 4, false, colours);
            glyphTexture = device.MakeTexture(4, 4, true, coverage);
            CHECK(imageTexture != 0 && glyphTexture != 0 && imageTexture != glyphTexture);
        }
        OverlayDrawList list;
        list.width = w;
        list.height = h;
        const float translucent[4] = {1.0f, 0.2f, 0.0f, 0.5f}, solid[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        // A half see-through box over the picture and the black border; a solid one; the same shape clipped to part of it
        QuadVertexes(list, 10, 10, 30, 20);
        list.draws.push_back(BoxDraw(10, 10, 30, 20, translucent, 0));
        QuadVertexes(list, 60, 50, 40, 26);
        list.draws.push_back(BoxDraw(60, 50, 40, 26, solid, 6));
        QuadVertexes(list, 20, 40, 30, 20);
        list.draws.push_back(BoxDraw(20, 40, 30, 20, translucent, 12));
        list.draws.back().clipped = true;
        list.draws.back().clip[0] = 25;
        list.draws.back().clip[1] = 45;
        list.draws.back().clip[2] = 10;
        list.draws.back().clip[3] = 8;
        // The image at one to one (mode 3: the texture with the tint's alpha), the glyph's coverage (mode 1) with a tint
        QuadVertexes(list, 70, 6, 4, 4);
        OverlayDraw image = BoxDraw(0, 0, 0, 0, solid, 18);
        image.uniforms.mode = 3;
        image.uniforms.tint[3] = 0.75f;
        image.texture = imageTexture;
        list.draws.push_back(image);
        QuadVertexes(list, 80, 6, 4, 4);
        OverlayDraw glyph = BoxDraw(0, 0, 0, 0, solid, 24);
        glyph.uniforms.mode = 1;
        glyph.uniforms.tint[0] = 1.0f;
        glyph.uniforms.tint[1] = 1.0f;
        glyph.uniforms.tint[2] = 0.0f;
        glyph.uniforms.tint[3] = 1.0f;
        glyph.texture = glyphTexture;
        list.draws.push_back(glyph);
        for (OverlayDraw& draw : list.draws)
        {
            draw.uniforms.viewport[0] = static_cast<float>(w);
            draw.uniforms.viewport[1] = static_cast<float>(h);
        }
        device.Draw(list);
        draws++;
    };
    context.presenter->UsePixels(ImageOf(picture));
    std::vector<uint32_t> got;
    CHECK(context.presenter->Capture(frame, true, got));
    CHECK(draws == 1);

    // The reference: the picture's frame with each draw blended over it, a byte at a time as the GPU's blend does
    std::vector<uint32_t> expected = context.reference.Frame(&picture, frame);
    const auto blend = [&](int x, int y, float r, float g, float b, float a) {
        if (x < 0 || y < 0 || x >= width || y >= height)
        {
            return;
        }
        uint32_t& under = expected[static_cast<size_t>(y) * width + x];
        const float ur = (under & 255) / 255.0f, ug = (under >> 8 & 255) / 255.0f, ub = (under >> 16 & 255) / 255.0f;
        under = Pack(r * a + ur * (1 - a), g * a + ug * (1 - a), b * a + ub * (1 - a), 1.0f);
    };
    for (int y = 10; y < 30; y++)
    {
        for (int x = 10; x < 40; x++)
        {
            blend(x, y, 1.0f, 0.2f, 0.0f, 0.5f);
        }
    }
    for (int y = 50; y < 76; y++)
    {
        for (int x = 60; x < 100; x++)
        {
            blend(x, y, 0.0f, 0.0f, 1.0f, 1.0f);
        }
    }
    for (int y = 45; y < 53; y++)
    {
        for (int x = 25; x < 35; x++)
        {
            blend(x, y, 1.0f, 0.2f, 0.0f, 0.5f);
        }
    }
    for (int y = 0; y < 4; y++)
    {
        for (int x = 0; x < 4; x++)
        {
            const Rgb c = Texel(Image{4, 4, std::vector<uint32_t>(colours, colours + 16)}, x, y);
            blend(70 + x, 6 + y, c.r, c.g, c.b, 0.75f);
            blend(80 + x, 6 + y, 1.0f, 1.0f, 0.0f, coverage[y * 4 + x] / 255.0f);
        }
    }
    // A blend is a float multiply and a byte stored: one step either way
    Compare("overlay: boxes, a clip, an image, a glyph", got, expected, width, 1);
    Ui::g_menus = nullptr;
}

// ---- The hand-over: a picture copied by the device into a slot, drawn by the presenter

void TestCopyPicture(Context& context)
{
    HardwareStats stats{};
    VulkanDevice device(stats, true);
    CHECK(device.Init());
    const Image whole = MakePicture(64, 48, 1);
    // A piece of it (not from the corner): 40 x 30 from 10, 6
    const int left = 10, top = 6, pieceWidth = 40, pieceHeight = 30;
    Image piece;
    piece.width = pieceWidth;
    piece.height = pieceHeight;
    for (int y = 0; y < pieceHeight; y++)
    {
        for (int x = 0; x < pieceWidth; x++)
        {
            piece.pixels.push_back(whole.pixels[static_cast<size_t>(top + y) * whole.width + left + x]);
        }
    }
    Target source;
    source.width = 64;
    source.height = 48;
    source.scale = 1;
    source.texture = device.MakeImage(64, 48, whole.pixels.data());
    CHECK(source.texture != 0);
    const SDL_FRect place = {2, 4, 80, 60};
    const SDL_FRect smallPlace = {2, 4, 96, 72};
    const WindowFrame frame = FrameOf(101, 77, place, PictureFilter::Plain, PictureScaling::Pixelated, PictureLook{}, 40, 30);

    // The same piece through each of the three slots, and again over slot 0 (waiting for the presenter's use of it)
    for (const u32 slot : {0u, 1u, 2u, 0u})
    {
        ShownTexture shown{};
        CHECK(device.CopyPicture(Picture{&source, left, top, pieceWidth, pieceHeight}, slot, nullptr, &shown));
        CHECK(shown.vulkan != nullptr && shown.width == static_cast<u32>(pieceWidth) && shown.height == static_cast<u32>(pieceHeight));
        context.presenter->UseShown(shown);
        u32 width = 0, height = 0;
        context.presenter->PictureSize(&width, &height);
        CHECK(width == static_cast<u32>(pieceWidth) && height == static_cast<u32>(pieceHeight));
        std::vector<uint32_t> got;
        CHECK(context.presenter->Capture(frame, true, got));
        char name[64];
        std::snprintf(name, sizeof(name), "copied piece, slot %u", slot);
        Compare(name, got, context.reference.Frame(&piece, frame), frame.width, 0);
    }
    // Another size into a slot that was drawn: the old image goes and a new one is made (no wait is needed: nothing is in use)
    const Image small = MakePicture(32, 24, 2);
    Target other;
    other.width = 32;
    other.height = 24;
    other.scale = 1;
    other.texture = device.MakeImage(32, 24, small.pixels.data());
    ShownTexture shown{};
    CHECK(device.CopyPicture(Picture{&other, 0, 0, 32, 24}, 1, nullptr, &shown));
    context.presenter->UseShown(shown);
    std::vector<uint32_t> got;
    const WindowFrame smallFrame = FrameOf(101, 77, smallPlace, PictureFilter::Plain, PictureScaling::Pixelated, PictureLook{}, 32, 24);
    CHECK(context.presenter->Capture(smallFrame, true, got));
    Compare("copied picture of a new size", got, context.reference.Frame(&small, smallFrame), 101, 0);
    // Not a picture the device has: refused, and the shown one stays
    ShownTexture none{};
    CHECK(!device.CopyPicture(Picture{&source, 60, 0, 40, 30}, 2, nullptr, &none));
    device.FreeTexture(source.texture);
    device.FreeTexture(other.texture);
}

// ---- A picture of the game's (--picture FILE.png)

// The filters, scalings and looks on a picture taken from the game (a replay's snapshot): the same reference, real edges, real
// colours, a window of another shape and a place that isn't a whole number of times the picture
void TestGamePicture(Context& context, const Image& picture)
{
    const float lines0 = static_cast<float>(picture.width), lines1 = static_cast<float>(picture.height);
    const PictureLook plain;
    // Twice the picture's size (no texel's middle is on the edge between two, where a nearest sampler could go either way), and
    // a place that isn't a whole number of times it
    const int width = picture.width * 2 + 76, height = picture.height * 2 + 54;
    const SDL_FRect twice = {38, 27, static_cast<float>(picture.width * 2), static_cast<float>(picture.height * 2)};
    const auto draw = [&](const char* name, PictureFilter filter, PictureScaling scaling, PictureLook look, int tolerance,
                          double meanLimit = MeanLimit) {
        Case(context, name, picture, FrameOf(width, height, twice, filter, scaling, look, lines0, lines1), tolerance, meanLimit);
    };
    draw("game picture 2x: plain pixelated", PictureFilter::Plain, PictureScaling::Pixelated, plain, 0);
    // (at exactly twice, the sampler's weights are a quarter and three quarters, so a fourth of the mixed values fall on a half step,
    // which a float and the sampler's fixed point round differently: the mean is above the synthetic pictures', the largest is 1)
    draw("game picture 2x: plain smooth", PictureFilter::Plain, PictureScaling::Smooth, plain, 2, 0.15);
    draw("game picture 2x: plain sharp", PictureFilter::Plain, PictureScaling::Sharp, plain, 2);
    // (FXAA's samples fall between texels at any place: one on the edge of two goes to either, a few bytes in millions)
    draw("game picture 2x: FXAA pixelated", PictureFilter::Fxaa, PictureScaling::Pixelated, plain, 6);
    // (FXAA's smooth case: see TestFilters)
    draw("game picture 2x: FXAA smooth", PictureFilter::Fxaa, PictureScaling::Smooth, plain, 12);
    draw("game picture 2x: CRT pixelated", PictureFilter::Crt, PictureScaling::Pixelated, plain, 1);
    // (many bytes a float rounds the other way at: the mean is a little over the synthetic pictures')
    draw("game picture 2x: CRT smooth", PictureFilter::Crt, PictureScaling::Smooth, plain, 2, 0.15);
    draw("game picture 2x: SMAA pixelated", PictureFilter::Smaa, PictureScaling::Pixelated, plain, 1);
    draw("game picture 2x: SMAA smooth", PictureFilter::Smaa, PictureScaling::Smooth, plain, 2, 0.15);
    draw("game picture 2x: look 1.3, 1.2, filter 2", PictureFilter::Plain, PictureScaling::Pixelated, Look(1.3f, 1.2f, 2, 1.0f), 1);
    draw("game picture 2x: flashing, frame 1", PictureFilter::Plain, PictureScaling::Smooth, Look(1.0f, 1.0f, 0, 0.2f), 2, 0.15);
    draw("game picture 2x: flashing, frame 2", PictureFilter::Plain, PictureScaling::Smooth, Look(1.0f, 1.0f, 0, 0.2f), 2, 0.15);
    // Not a whole number of times (smooth and sharp mix texels at any size)
    const SDL_FRect odd = {20, 15, 960, 720};
    Case(context, "game picture 1.875x: plain smooth", picture, FrameOf(1000, 750, odd, PictureFilter::Plain, PictureScaling::Smooth, plain, lines0, lines1), 2);
    Case(context, "game picture 1.875x: plain sharp", picture, FrameOf(1000, 750, odd, PictureFilter::Plain, PictureScaling::Sharp, plain, lines0, lines1), 2);
    Case(context, "game picture 1.875x: SMAA smooth", picture, FrameOf(1000, 750, odd, PictureFilter::Smaa, PictureScaling::Smooth, plain, lines0, lines1), 2);
}

// ---- The swapchain: frames shown in a window, made again when the window changes

size_t Logged(const char* part)
{
    size_t count = 0;
    for (const std::string& line : g_logged)
    {
        count += line.find(part) != std::string::npos ? 1 : 0;
    }
    return count;
}

// A window of Vulkan's own with the presenter's swapchain: pictures copied by the device into the three slots and drawn with
// the presenter's fences passed back (frames in flight), the window made bigger, v-sync turned off, on, adaptive; then a last
// frame, which with --expected is also written (RGBA bytes) for the caller to compare with the screen, and held up for --hold
// milliseconds. Where the video driver is SDL's offscreen one the window is no more than a headless surface: the swapchain and
// its present calls run, nothing is on show.
int TestSwapchain(int width, int height, const char* expectedPath, int holdMilliseconds)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::fprintf(stderr, "SKIP: SDL_Init: %s\n", SDL_GetError());
        return 77;
    }
    std::unique_ptr<Presenter> presenter = MakeVulkanPresenter();
    const SDL_WindowFlags flags = presenter->PrepareWindow();
    if ((flags & SDL_WINDOW_VULKAN) == 0)
    {
        std::fprintf(stderr, "SKIP: SDL's video driver (%s) has no Vulkan\n", SDL_GetCurrentVideoDriver());
        return 77;
    }
    SDL_Window* window = SDL_CreateWindow("vulkan_present_test", width, height, flags | SDL_WINDOW_RESIZABLE);
    if (window == nullptr || !presenter->Open(window, true))
    {
        std::fprintf(stderr, "FAIL: no window with a presenter on it: %s\n", SDL_GetError());
        return 1;
    }
    std::printf("swapchain, video driver %s\n", SDL_GetCurrentVideoDriver());
    HardwareStats stats{};
    auto device = std::make_unique<VulkanDevice>(stats, true);
    CHECK(device->Init());
    const Image pictures[2] = {MakePicture(64, 48, 0), MakePicture(64, 48, 1)};
    Target sources[2];
    for (int i = 0; i < 2; i++)
    {
        sources[i].width = 64;
        sources[i].height = 48;
        sources[i].scale = 1;
        sources[i].texture = device->MakeImage(64, 48, pictures[i].pixels.data());
        CHECK(sources[i].texture != 0);
    }
    void* drawn[3] = {nullptr, nullptr, nullptr};
    int frameNumber = 0;
    const auto windowFrame = [&](PictureFilter filter) {
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window, &w, &h);
        // 4:3, as large as fits, in the middle
        float pw = static_cast<float>(w), ph = pw * 0.75f;
        if (ph > h)
        {
            ph = static_cast<float>(h);
            pw = ph * 4.0f / 3.0f;
        }
        return FrameOf(w, h, {std::floor((w - pw) / 2), std::floor((h - ph) / 2), std::floor(pw), std::floor(ph)}, filter,
                       PictureScaling::Smooth, PictureLook{}, 64, 48);
    };
    // Frames from the device's slots: each copy waits for the drawing that last used its slot (the fence Present gave)
    const auto frames = [&](int count, PictureFilter filter) {
        for (int i = 0; i < count; i++, frameNumber++)
        {
            const u32 slot = static_cast<u32>(frameNumber % 3);
            ShownTexture shown{};
            CHECK(device->CopyPicture(Picture{&sources[frameNumber & 1], 0, 0, 64, 48}, slot, drawn[slot], &shown));
            presenter->UseShown(shown);
            drawn[slot] = presenter->Present(windowFrame(filter), true);
            CHECK(drawn[slot] != nullptr);
            SDL_PumpEvents();
        }
    };

    frames(12, PictureFilter::Plain);
    CHECK(Logged("swapchain of") == 1);
    // Every filter through the swapchain's images (their format and the pipelines made for them)
    frames(3, PictureFilter::Fxaa);
    frames(3, PictureFilter::Crt);
    frames(3, PictureFilter::Smaa);
    CHECK(Logged("swapchain of") == 1);

    // The window made bigger: the next frames are drawn into a swapchain of the new size
    SDL_SetWindowSize(window, width + 40, height + 30);
    SDL_SyncWindow(window);
    SDL_PumpEvents();
    frames(6, PictureFilter::Plain);
    CHECK(Logged("swapchain of") == 2);

    // V-sync off (mailbox or immediate, whichever there is; FIFO and a line in the log where neither is), then adaptive where the
    // surface has it, then v-sync on: each a swapchain of its own present mode
    presenter->SetVsync(false);
    frames(6, PictureFilter::Plain);
    CHECK(Logged("swapchain of") == 3);
    const bool adaptive = presenter->SetNativeAdaptiveVsync();
    std::printf("  adaptive v-sync (FIFO relaxed): %s\n", adaptive ? "set" : "not on this surface");
    frames(6, PictureFilter::Plain);
    CHECK(Logged("swapchain of") == (adaptive ? 4u : 3u) + 0);
    presenter->SetVsync(true);
    frames(6, PictureFilter::Plain);
    // A window of no size (minimised): nothing is drawn, nothing breaks, and no fence is given
    SDL_SetWindowSize(window, width, height);
    SDL_SyncWindow(window);

    // A capture with the swapchain alive, as a frame's reference
    {
        const WindowFrame frame = windowFrame(PictureFilter::Plain);
        presenter->UsePixels(ImageOf(pictures[0]));
        std::vector<uint32_t> got;
        CHECK(presenter->Capture(frame, true, got));
        Reference reference;
        Compare("capture beside a swapchain", got, reference.Frame(&pictures[0], frame), frame.width, 2);
    }

    // The last frame: the same pixels (not a slot's copy) so the caller can compare it
    const WindowFrame last = windowFrame(PictureFilter::Plain);
    presenter->UsePixels(ImageOf(pictures[1]));
    void* fence = presenter->Present(last, true);
    CHECK(fence == nullptr);
    if (expectedPath != nullptr)
    {
        Reference reference;
        const std::vector<uint32_t> expected = reference.Frame(&pictures[1], last);
        FILE* file = std::fopen(expectedPath, "wb");
        CHECK(file != nullptr);
        if (file != nullptr)
        {
            std::fprintf(file, "%d %d\n", last.width, last.height);
            std::fwrite(expected.data(), sizeof(uint32_t), expected.size(), file);
            std::fclose(file);
        }
    }
    for (int waited = 0; waited < holdMilliseconds; waited += 50)
    {
        SDL_Delay(50);
        SDL_PumpEvents();
        presenter->Present(last, true);
    }
    int windowX = 0, windowY = 0;
    SDL_GetWindowPosition(window, &windowX, &windowY);
    std::printf("  frames shown: %d, swapchains made: %zu, the window is at %d,%d\n", frameNumber, Logged("swapchain of"), windowX, windowY);

    // The end, in the order display.cpp has: the device, the presenter (which gives the surface back), then the window
    for (Target& source : sources)
    {
        device->FreeTexture(source.texture);
    }
    device.reset();
    presenter.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
    CHECK(VulkanDevice::ValidationMessages() == 0);
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_present_test --swapchain: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_present_test --swapchain: passed, validation clean\n");
    return 0;
}
}

// A PNG as an Image (RGBA bytes); empty when it can't be read
Image LoadPicture(const char* path)
{
    Image image;
    SDL_Surface* loaded = SDL_LoadPNG(path);
    if (loaded == nullptr)
    {
        return image;
    }
    SDL_Surface* converted = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (converted == nullptr)
    {
        return image;
    }
    image.width = converted->w;
    image.height = converted->h;
    image.pixels.resize(static_cast<size_t>(image.width) * image.height);
    for (int y = 0; y < image.height; y++)
    {
        const uint8_t* row = static_cast<const uint8_t*>(converted->pixels) + static_cast<size_t>(y) * converted->pitch;
        for (int x = 0; x < image.width; x++)
        {
            image.pixels[static_cast<size_t>(y) * image.width + x] = row[x * 4] | row[x * 4 + 1] << 8 | row[x * 4 + 2] << 16 | 0xFF000000u;
        }
    }
    SDL_DestroySurface(converted);
    return image;
}

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--only") == 0 && i + 1 < argc)
        {
            g_only = argv[++i];
        }
    }
    int swapchainWidth = 0, swapchainHeight = 0, hold = 0;
    const char* expectedPath = nullptr;
    const char* picturePath = nullptr;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--picture") == 0 && i + 1 < argc)
        {
            picturePath = argv[++i];
        }
        if (std::strcmp(argv[i], "--swapchain") == 0 && i + 1 < argc && std::sscanf(argv[i + 1], "%dx%d", &swapchainWidth, &swapchainHeight) == 2)
        {
            i++;
        }
        else if (std::strcmp(argv[i], "--hold") == 0 && i + 1 < argc)
        {
            hold = std::atoi(argv[++i]);
        }
        else if (std::strcmp(argv[i], "--expected") == 0 && i + 1 < argc)
        {
            expectedPath = argv[++i];
        }
    }
    const char* validation = std::getenv("PS2_VULKAN_VALIDATION");
    if (validation == nullptr || std::strcmp(validation, "1") != 0)
    {
        std::fprintf(stderr, "FAIL: PS2_VULKAN_VALIDATION=1 isn't set: the test proves nothing without the validation layer\n");
        return 1;
    }
    std::string summary;
    if (!VulkanProbe(&summary))
    {
        std::fprintf(stderr, "SKIP: %s\n", summary.c_str());
        return 77;
    }
    std::printf("Vulkan: %s\n", summary.c_str());
    if (swapchainWidth != 0)
    {
        return TestSwapchain(swapchainWidth, swapchainHeight, expectedPath, hold);
    }

    Image gamePicture;
    if (picturePath != nullptr)
    {
        gamePicture = LoadPicture(picturePath);
        if (gamePicture.width == 0)
        {
            std::fprintf(stderr, "FAIL: can't read %s as a PNG\n", picturePath);
            return 1;
        }
        std::printf("the game's picture %s: %dx%d\n", picturePath, gamePicture.width, gamePicture.height);
    }

    Context context;
    context.presenter = MakeVulkanPresenter();
    if (context.presenter == nullptr || !context.presenter->Open(nullptr, false))
    {
        std::fprintf(stderr, "FAIL: the presenter didn't open\n");
        return 1;
    }
    CHECK(context.presenter->Overlay() != nullptr);

    const struct
    {
        const char* name;
        void (*run)(Context&);
    } tests[] = {{"scalings", TestPlainScalings}, {"filters", TestFilters},   {"looks", TestLooks},
                 {"flashing", TestReduceFlashing}, {"sizes", TestSizes},       {"overlay", TestOverlay},
                 {"copy", TestCopyPicture}};
    if (picturePath != nullptr)
    {
        std::printf("game picture\n");
        TestGamePicture(context, gamePicture);
        g_only = "";
    }
    for (const auto& test : tests)
    {
        if (Wanted(test.name))
        {
            std::printf("%s\n", test.name);
            // (each starts with no history of flashing: the reference and the presenter both)
            context.reference = Reference{};
            test.run(context);
        }
    }
    context.presenter.reset();
    CHECK(VulkanDevice::ValidationMessages() == 0);
    if (VkTest::g_failures != 0)
    {
        std::fprintf(stderr, "vulkan_present_test: %d failed\n", VkTest::g_failures);
        return 1;
    }
    std::printf("vulkan_present_test: passed, validation clean\n");
    return 0;
}
