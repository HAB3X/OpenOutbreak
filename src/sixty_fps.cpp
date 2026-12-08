// 60 fps animation (sixty_fps.h)
#include "sixty_fps.h"

#include "mod_settings.h"
#include "sixty_fps_blend.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace SixtyFps
{
namespace
{
const Layout* g_layout = nullptr;
int g_row = -1;
const char* const FrameRates[] = {"30 (original)", "60", nullptr};
const char* const OffOn[] = {"Off", "On", nullptr};

Matrix ReadMatrix(uint32_t address)
{
    Matrix r;
    std::memcpy(r.m, ps2_mem + address, sizeof r.m);
    return r;
}

void WriteMatrix(uint32_t address, const Matrix& matrix) { std::memcpy(ps2_mem + address, matrix.m, sizeof matrix.m); }

Camera ReadCamera()
{
    const Layout& l = *g_layout;
    Camera r;
    std::memcpy(r.eye, ps2_mem + l.cameraEye, sizeof r.eye);
    std::memcpy(r.target, ps2_mem + l.cameraTarget, sizeof r.target);
    std::memcpy(&r.fov, ps2_mem + l.cameraFov, sizeof r.fov);
    return r;
}

void WriteCamera(const Camera& camera)
{
    const Layout& l = *g_layout;
    std::memcpy(ps2_mem + l.cameraEye, camera.eye, sizeof camera.eye);
    std::memcpy(ps2_mem + l.cameraTarget, camera.target, sizeof camera.target);
    std::memcpy(ps2_mem + l.cameraFov, &camera.fov, sizeof camera.fov);
}

// Matrices put halfway, by their addresses: this step's (put back after the halfway picture) and last step's
struct Tracked
{
    std::unordered_map<uint32_t, Matrix> last;
    std::vector<std::pair<uint32_t, Matrix>> now;
};

Tracked g_nodes, g_objects;
Camera g_cameraNow{}, g_cameraLast{};
bool g_cameraKept = false;      // g_cameraLast is last step's
std::vector<uint32_t> g_walked; // the skeleton nodes walked this step, in walk order (a node can come twice)
bool g_halfwayShown = false;    // this step's halfway picture has been shown
bool g_drawingHalfway = false;

// The matrices at `addresses` put halfway (the ones last step had too), this step's kept to put back
void PutHalfway(Tracked& t, const std::vector<uint32_t>& addresses)
{
    t.now.clear();
    for (uint32_t address : addresses)
    {
        const Matrix now = ReadMatrix(address);
        t.now.emplace_back(address, now);
        Matrix halfway;
        auto before = t.last.find(address);
        if (before != t.last.end() && Halfway(before->second, now, halfway))
        {
            WriteMatrix(address, halfway);
        }
    }
}

// This step's put back, and kept as the next step's last
void PutBack(Tracked& t)
{
    t.last.clear();
    for (const auto& [address, now] : t.now)
    {
        WriteMatrix(address, now);
        t.last[address] = now;
    }
}

std::vector<uint32_t> ObjectMatrices()
{
    const Layout& l = *g_layout;
    std::vector<uint32_t> objects;
    const uint32_t count = rd16(l.objectCount);
    for (uint32_t i = 0; i < count; i++)
    {
        objects.push_back(l.objectMatrices + 64 * i);
    }
    return objects;
}

// Everything put halfway between last step and this one
void PutAllHalfway()
{
    std::sort(g_walked.begin(), g_walked.end());
    g_walked.erase(std::unique(g_walked.begin(), g_walked.end()), g_walked.end());
    PutHalfway(g_nodes, g_walked);
    PutHalfway(g_objects, ObjectMatrices());
    g_cameraNow = ReadCamera();
    Camera halfway;
    // (the fixed cut changing is a cut whatever the camera did)
    if (g_cameraKept && rd8(g_layout->cutChanged) == 0 && Halfway(g_cameraLast, g_cameraNow, halfway))
    {
        WriteCamera(halfway);
    }
}

// Everything put back as this step left it, and kept for the next step's halfway
void PutAllBack()
{
    PutBack(g_nodes);
    PutBack(g_objects);
    WriteCamera(g_cameraNow);
    g_cameraLast = g_cameraNow;
    g_cameraKept = true;
    g_walked.clear();
}

// Nothing kept to put halfway from (out of play, or the setting off): the next step's picture is its own
void Forget()
{
    g_nodes.last.clear();
    g_objects.last.clear();
    g_cameraKept = false;
    g_walked.clear();
}

bool Wanted() { return g_row >= 0 && ModSettings::Choice(g_row) != 0; }

// The draw phase's task list is play's or a scene's, not the status screen's (the title, the menus, the status screen and
// loads draw a picture a step as the game does)
bool InPlay()
{
    const Layout& l = *g_layout;
    bool play = false;
    const uint32_t count = rd32(l.taskCount);
    for (uint32_t i = 0; i < count; i++)
    {
        const uint32_t task = rd32(l.tasks + 4 * i);
        if (task == l.statusTask)
        {
            return false;
        }
        play = play || task == l.playTask || task == l.sceneTask;
    }
    return play;
}

// The frame's end as far as showing the halfway picture (the game's own, f_0019ecb0, up to the next picture's environment; the
// step's counters and logic stay with the frame's end). The halfway picture is held for one blank and the step's from the next
// flip on for the game's own two counted from the last frame's end (the count isn't reset here), so the step's picture flips
// when the game's own frame end would flip it
void ShowHalfway(Ps2Cpu* c)
{
    const Layout& l = *g_layout;
    l.drawTail(c);
    l.waitTransfer(c);
    wr32(l.flipInterval, 0);
    wr32(l.flipInterval + 4, 1);
    l.waitFlip(c);
    l.kick(c);
    l.packetSwap(c);
    l.drawEnvironment(c);
    wr32(l.chainState[0], 0);
    wr32(l.chainState[1], 0xFFFFFFFFu);
}
}

bool PlayShown() { return g_layout != nullptr && InPlay(); }

void Use(const Layout& layout)
{
    g_layout = &layout;
    g_row = ModSettings::Add({"Display", "Display", "Frame rate",
                              "30 as the game runs, or 60: characters, enemies, objects and the camera move twice as often; the "
                              "game keeps its own speed (experimental)",
                              FrameRates, 0});
}

void SkeletonWalk(Ps2Cpu* c, Ps2Function next)
{
    const uint32_t node = c->r[4].uw[0];
    next(c);
    g_walked.push_back(node);
}

void DrawPhase(Ps2Cpu* c, Ps2Function next)
{
    if (!Wanted() || !InPlay())
    {
        Forget();
        next(c);
        return;
    }
    // A step whose logic ran past the blank its halfway picture would be shown at has none: the game's time isn't held back
    if (rd32(g_layout->vblanksSinceFrame) != 0)
    {
        PutAllHalfway();
        PutAllBack();
        next(c);
        return;
    }
    const uint32_t ra = c->r[31].uw[0];
    PutAllHalfway();
    g_drawingHalfway = true;
    next(c);
    g_drawingHalfway = false;
    PutAllBack();
    ShowHalfway(c);
    g_halfwayShown = true;
    c->r[31].uw[0] = ra;
    next(c);
}

bool DrawingHalfway() { return g_drawingHalfway; }

void FrameEnd(Ps2Cpu* c, Ps2Function next)
{
    // The halfway picture's flip not made yet (it came late): the step's waits for the game's own time all the same
    if (g_halfwayShown && rd32(g_layout->flipWaiting) != 0)
    {
        wr32(g_layout->flipInterval, 1);
    }
    g_halfwayShown = false;
    next(c);
}
}
