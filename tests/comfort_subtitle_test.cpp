// The dark box behind the subtitles (src/comfort_subtitle.cpp), without a game: the box fits the lines the game shows, it is drawn
// at the HUD's frame and not inside the game's subtitle function (where the game loses it), it follows the row and the Original
// gate, it fades with the lines, it goes when the message does, and photo mode can leave the lines out. Prints one line and returns
// nonzero on a failure.
#include "comfort.h"
#include "comfort_features.h"
#include "hud.h"
#include "mod_settings.h"
#include "original.h"
#include "photo.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// --- the game's side, stood in for ---------------------------------------------------------------------------------------------
static u8 g_memory[0x1000];
u8* ps2_mem = g_memory;
u8 ps2_io_read8(u32) { return 0; }
u16 ps2_io_read16(u32) { return 0; }
u32 ps2_io_read32(u32) { return 0; }
void ps2_io_write8(u32, u8) {}
void ps2_io_write16(u32, u16) {}
void ps2_io_write32(u32, u32) {}

// The subtitle window is at 0x100 of the stand-in memory
static const uint32_t Window = 0x100;
static const Comfort::Layout g_game = {.subtitles = Window};
namespace Comfort
{
const Layout& Game() { return g_game; }
}

// The HUD: the draw functions registered, and the boxes they draw
struct Box
{
    int x0, y0, x1, y1;
    uint32_t rgba;
};
static std::vector<Hud::Draw> g_draws;
static std::vector<Box> g_boxes;
static bool g_inSubtitleFunction = false, g_boxInsideFunction = false;
static int g_scale = 100;
static bool g_contrast = false;
static int g_textsDrawn = 0;
namespace Hud
{
void Add(Draw draw, Place) { g_draws.push_back(draw); }
int Scale() { return g_scale; }
bool HighContrast() { return g_contrast; }
void Text(Ps2Cpu*, int, int, uint32_t, const std::string&, int) { g_textsDrawn++; }
void Box(Ps2Cpu*, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    g_boxes.push_back({x0, y0, x1, y1, rgba});
    g_boxInsideFunction = g_boxInsideFunction || g_inSubtitleFunction;
}
}

static bool g_photoHides = false;
namespace Photo
{
bool HidesText() { return g_photoHides; }
}

// The game's own subtitle function: counts the message's time down, as the real one does
static int g_gameDraws = 0;
static void GameSubtitle(Ps2Cpu*)
{
    g_gameDraws++;
    int32_t timer;
    std::memcpy(&timer, g_memory + Window + 8, 4);
    if (timer > 0)
    {
        timer--;
        std::memcpy(g_memory + Window + 8, &timer, 4);
    }
}

// A message put up: its text and the frames it shows
static void Show(const char* text, int32_t frames)
{
    const uint32_t active = 1;
    std::memcpy(g_memory + Window, &active, 4);
    std::memcpy(g_memory + Window + 8, &frames, 4);
    std::memset(g_memory + Window + 0x28, 0, 0x40);
    std::memcpy(g_memory + Window + 0x28, text, std::strlen(text));
}

// One game frame: the game's subtitle function (through the override), then the HUD's frame
static void Frame()
{
    Ps2Cpu cpu = {};
    g_boxes.clear();
    g_inSubtitleFunction = true;
    Comfort::SubtitleDraw(&cpu, GameSubtitle);
    g_inSubtitleFunction = false;
    for (Hud::Draw draw : g_draws)
    {
        draw(&cpu);
    }
}

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

static int Alpha(const Box& box) { return static_cast<int>(box.rgba >> 24); }

int main()
{
    // The box for one line of 20 letters: 240 pixels of text centred in 640, 8 more each side, one line high
    {
        const Comfort::SubtitleBox box = Comfort::SubtitleBoxFor("12345678901234567890", 100);
        CHECK(box.left == 192 && box.right == 448 && box.top == 332 && box.bottom == 362 && box.fade == 21);
    }
    // Two lines: as wide as the longer, two lines high
    {
        const Comfort::SubtitleBox box = Comfort::SubtitleBoxFor("1234\n1234567890", 100);
        CHECK(box.left == 252 && box.right == 388 && box.bottom == 386);
    }
    // In its last frames the box fades with the lines; with no text or no time there is none
    CHECK(Comfort::SubtitleBoxFor("1234", 10).fade == 10);
    CHECK(Comfort::SubtitleBoxFor("", 100).right == Comfort::SubtitleBoxFor("", 100).left);
    CHECK(Comfort::SubtitleBoxFor("1234", 0).right == Comfort::SubtitleBoxFor("1234", 0).left);

    Comfort::SubtitleAddSettings();
    const int row = ModSettings::Find("Comfort", "Dark box behind subtitles");
    CHECK(row >= 0 && g_draws.size() == 2); // the box's and the larger words' (the second is drawn only when asked for)

    // The row Off (the PS2 game): the game's lines, no box
    Show("12345678901234567890", 100);
    Frame();
    CHECK(g_gameDraws == 1 && g_boxes.empty());

    // Dark: one box under the lines, drawn by the HUD's frame and never from inside the game's function
    ModSettings::Put(row, 2);
    Frame();
    CHECK(g_boxes.size() == 1 && !g_boxInsideFunction);
    CHECK(!g_boxes.empty() && g_boxes[0].x0 == 192 && g_boxes[0].x1 == 448 && Alpha(g_boxes[0]) == 0x58);
    // Light is fainter
    ModSettings::Put(row, 1);
    Frame();
    CHECK(g_boxes.size() == 1 && Alpha(g_boxes[0]) == 0x30);

    // A picture drawn between two game frames (60 fps): the HUD's frame runs again with no subtitle call, and the box is still there
    {
        Ps2Cpu cpu = {};
        g_boxes.clear();
        g_draws[0](&cpu);
        CHECK(g_boxes.size() == 1);
    }

    // The message's last frames: the box fades
    ModSettings::Put(row, 2);
    Show("1234", 11); // (the game's function takes one off before it draws: 10 of 21)
    Frame();
    CHECK(g_boxes.size() == 1 && Alpha(g_boxes[0]) == 0x58 * 10 / 21);

    // The message gone: the box goes within the frames a note lasts
    std::memset(g_memory + Window, 0, 0x70);
    Frame();
    Frame();
    Frame();
    CHECK(g_boxes.empty());

    // A scenario played as the untouched game: the row reads Off, so no box
    Show("12345678901234567890", 100);
    Mods::SetOriginal(true);
    Frame();
    CHECK(g_boxes.empty());
    Mods::SetOriginal(false);
    Frame();
    CHECK(g_boxes.size() == 1);

    // Interface size above 100%: the game's own lines are left undrawn (its message is emptied while its function runs and put back
    // after), the words are drawn by the HUD's frame, larger, in both HUD frames a game frame can have (60 fps), and the box is not
    // the plain one
    {
        g_scale = 150;
        Show("Hello there", 100);
        g_textsDrawn = 0;
        Frame();
        CHECK(g_gameDraws > 0 && std::memcmp(g_memory + Window + 0x28, "Hello there", 11) == 0);
        CHECK(g_textsDrawn > 0);
        const int firstFrame = g_textsDrawn;
        Ps2Cpu cpu = {};
        g_draws[1](&cpu);
        CHECK(g_textsDrawn > firstFrame);
        // Back to 100%: the words go with the next game frame
        g_scale = 100;
        Frame();
        const int before = g_textsDrawn;
        Ps2Cpu cpu2 = {};
        g_draws[1](&cpu2);
        CHECK(g_textsDrawn == before);
    }

    // Photo mode with its text hidden: the game's lines are not drawn and the message's time stands still
    const int drawsBefore = g_gameDraws;
    int32_t timerBefore, timerAfter;
    std::memcpy(&timerBefore, g_memory + Window + 8, 4);
    g_photoHides = true;
    Frame();
    std::memcpy(&timerAfter, g_memory + Window + 8, 4);
    CHECK(g_gameDraws == drawsBefore && timerAfter == timerBefore);
    g_photoHides = false;
    Frame();
    CHECK(g_gameDraws == drawsBefore + 1);

    std::printf("subtitle box: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
