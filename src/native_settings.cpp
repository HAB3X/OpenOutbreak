// The settings screen drawn by the game itself (native_settings.h)
#include "native_settings.h"

#include "mod_settings.h"
#include "original.h"
#include "pointer.h"
#include "rules.h"
#include "text_map.h"
#include "narrator.h"

#include "ps2/iop.h"
#include "ps2/runtime.h"

#include <cstring>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace NativeSettings
{
namespace
{
const Layout* g_layout = nullptr;
// The game's register file while its screen runs: the game's own options are changed through its own functions
Ps2Cpu* g_cpu = nullptr;

// The game's pad record's bits (its menus read these): the four directions and back
constexpr uint32_t Up = 1, Down = 2, Left = 4, Right = 8, Back = 0x10, Confirm = 0x20;

// Leaving the scenario was chosen: the frames the game waits before it lets go (0: not leaving)
int g_quitFrames = 0;
bool g_onlineGame = false; // the pause is over an online game: its quit goes back to the lobby, not to the main menu

struct State
{
    bool open = false;
    int pages = 0;
    int page = 0;
    bool onTabs = true;           // the tab bar has the cursor
    std::vector<int> row;         // each page's row
    std::vector<int> scroll;      // each page's first row shown
    int column = 0;               // a key binding row's cell the cursor is on
    bool capturing = false;       // waiting for the key or mouse button a cell is to have
    int capRow = 0, capCol = 0, capWait = 0;
    int settle = 0;               // frames after a binding the game's pad is let go for (the key just pressed is still down)
    int mx = -1, my = -1;         // the mouse over the picture (640 x 448), -1 before it has moved
    int drag = -1;                // the row whose bar the mouse is dragging
    bool dragTrack = false;       // the mouse is dragging the scroll bar
    int asking = -1;              // the row whose question is up (an action that can't be taken back), -1 for none
    bool askingYes = false;       // the question's Yes has the cursor (it opens on No, so a second press of the same key does nothing)
    std::string at;               // what the row under the cursor is called, to find it again when rows above it come or go
    int frames = 0;
    bool title = false;           // up over the main menu's options list, not the pause
    bool overlay = false;         // up over the scenario select (the Rules page alone), with the pad kept from the game
    std::string heading = "OPTIONS"; // the main menu frame's heading
    uint32_t heldBefore = 0;      // the captured pad's buttons last frame (for edges)
    int heldFrames = 0;           // frames a direction has been held
    bool start = false;          // the Custom screen was left with START: play with its settings
};
State g;
const TitleLayout* g_title = nullptr;

std::vector<DrawOp>* g_record = nullptr; // set: the drawing is recorded, not done (RecordDrawing)

// A guest function called as the game would, its registers put back after
void Call(Ps2Cpu* c, uint32_t function, uint32_t a0 = 0, uint32_t a1 = 0, uint32_t a2 = 0)
{
    if (g_record != nullptr)
    {
        return;
    }
    const Ps2Cpu saved = *c;
    c->r[4].sd[0] = static_cast<int32_t>(a0);
    c->r[5].sd[0] = static_cast<int32_t>(a1);
    c->r[6].sd[0] = static_cast<int32_t>(a2);
    ps2_call(c, function);
    *c = saved;
}

bool g_inSelect = false; // the difficulty select is up (the sounds are the title's)

// A sound as the game plays it: the pause's own functions, or in the main menu the title's one function with an event number
void Play(Ps2Cpu* c, uint32_t sound)
{
    if (g_record != nullptr)
    {
        return;
    }
    if ((g.title || g_inSelect) && g_title != nullptr)
    {
        Call(c, g_title->sound, sound == g_layout->soundMove ? 2u : sound == g_layout->soundBack ? 1u : 4u);
        return;
    }
    Call(c, sound);
}

// A solid rectangle (the picture is 640 x 448; alpha 0x80 is fully there), drawn as the game's fades are
void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    if (g_record != nullptr)
    {
        g_record->push_back({0, x0, y0, x1, y1, rgba, 0, std::string()});
        return;
    }
    // The solid box takes red and blue the other way round from the font: the colours are given as the font takes them
    rgba = (rgba & 0xFF00FF00u) | ((rgba & 0xFFu) << 16) | ((rgba >> 16) & 0xFFu);
    const Ps2Cpu saved = *c;
    const uint32_t sp = c->r[29].uw[0] - 0x100;
    wr16(sp + 0, static_cast<uint16_t>(x0));
    wr16(sp + 2, static_cast<uint16_t>(y0));
    wr16(sp + 4, static_cast<uint16_t>(x1));
    wr16(sp + 6, static_cast<uint16_t>(y1));
    wr32(sp + 8, rgba);
    c->r[29].sd[0] = static_cast<int32_t>(sp - 0x20);
    Call(c, g_layout->setRenderState, 0x5F, 5);
    Call(c, g_layout->setRenderState, 0x60, 0);
    Call(c, g_layout->setBlend, 4, 5);
    Call(c, g_layout->solidBox, sp);
    *c = saved;
}

// A line of text in the game's font: set up as its own screens set it, the cursor at (x, y), the colour (RGBA, 0x80 a channel's
// own value), then the string drawn
void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& shown, int size = 0x14)
{
    // The game's font reads Shift-JIS: the multiplication sign becomes an x, any other sign outside ASCII a question mark
    std::string text;
    for (size_t i = 0; i < shown.size(); i++)
    {
        const unsigned char ch = static_cast<unsigned char>(shown[i]);
        if (ch < 0x80)
        {
            text += static_cast<char>(ch);
        }
        else if (ch == 0xC3 && i + 1 < shown.size() && static_cast<unsigned char>(shown[i + 1]) == 0x97)
        {
            text += 'x';
            i++;
        }
        else if (ch >= 0xC0)
        {
            text += '?';
            while (i + 1 < shown.size() && (static_cast<unsigned char>(shown[i + 1]) & 0xC0) == 0x80)
            {
                i++;
            }
        }
    }
    if (g_record != nullptr)
    {
        g_record->push_back({1, x, y, 0, 0, rgba, size, text});
        return;
    }
    const Ps2Cpu saved = *c;
    const uint32_t sp = c->r[29].uw[0] - 0x200;
    for (size_t i = 0; i <= text.size(); i++)
    {
        wr8(sp + 0x100 + static_cast<uint32_t>(i), i < text.size() ? static_cast<uint8_t>(text[i]) : 0);
    }
    c->r[29].sd[0] = static_cast<int32_t>(sp - 0x20);
    Call(c, g_layout->fontOrder, static_cast<uint32_t>(-2));
    Call(c, g_layout->fontPalette, 0);
    Call(c, g_layout->fontColour, rgba);
    Call(c, g_layout->fontSize, static_cast<uint32_t>(size));
    Call(c, g_layout->fontShadow, 1);
    Call(c, g_layout->fontCursor, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
    TextMap::Ours(true);
    Call(c, g_layout->drawString, sp + 0x100);
    TextMap::Ours(false);
    *c = saved;
}


// Every printable letter in the game's own font on a black page, for tools/ui_font_atlas.py to cut into the glyph set the preview draws with
// ($BH_FONT_SHEET): four white corner marks at (10,10), (620,10), (10,430) and (620,430), then the letters 0x20 to 0x7E in 16 columns, each
// at size 0x18 in a cell at x 20 + 36 * column, y 24 + 56 * row
void DrawFontSheet(Ps2Cpu* c)
{
    constexpr uint32_t White = 0x80808080;
    Box(c, 0, 0, 640, 448, 0x80000000u);
    for (int corner = 0; corner < 4; corner++)
    {
        const int x = corner % 2 == 0 ? 10 : 620, y = corner < 2 ? 10 : 430;
        Box(c, x, y, x + 10, y + 10, White);
    }
    for (int i = 0; i < 95; i++)
    {
        Text(c, 20 + (i % 16) * 36, 24 + (i / 16) * 56, White, std::string(1, static_cast<char>(0x20 + i)), 0x18);
    }
}

// A contact sheet of the game's UI pictures (for finding the right pieces): 64 a page, each at its own size scaled to fit a cell, its
// number beside it, the page changing every few seconds. Only with $BH_NATIVE_SHEET
void DrawSheet(Ps2Cpu* c)
{
    constexpr uint32_t PictureTable = 0x6FE570, White = 0x80808080;
    const uint32_t page = (rd32(0x23BA98) / 120) % 4;
    Box(c, 0, 0, 640, 448, 0x70100800);
    for (uint32_t i = 0; i < 64; i++)
    {
        const uint32_t id = page * 64 + i;
        const uint32_t entry = PictureTable + 8 * id;
        const int w = rd8(entry + 6), h = rd8(entry + 7);
        if (rd32(entry) > 64 || w == 0 || h == 0)
        {
            continue;
        }
        const int cx = 8 + static_cast<int>(i % 8) * 78, cy = 16 + static_cast<int>(i / 8) * 54;
        const float scale = std::min(70.0f / static_cast<float>(w), 34.0f / static_cast<float>(h));
        const int dw = std::max(1, static_cast<int>(static_cast<float>(w) * std::min(scale, 3.0f))), dh = std::max(1, static_cast<int>(static_cast<float>(h) * std::min(scale, 3.0f)));
        const Ps2Cpu saved = *c;
        const uint32_t sp = c->r[29].uw[0] - 0x100;
        wr16(sp + 0, static_cast<uint16_t>(id));
        wr8(sp + 2, 0);
        wr8(sp + 3, 0);
        wr16(sp + 4, static_cast<uint16_t>(cx));
        wr16(sp + 6, static_cast<uint16_t>(cy));
        wr16(sp + 8, static_cast<uint16_t>(dw));
        wr16(sp + 10, static_cast<uint16_t>(dh));
        c->r[29].sd[0] = static_cast<int32_t>(sp - 0x20);
        Call(c, g_layout->drawSprites, sp, 1, 0xFFFFFFFFu);
        *c = saved;
        Text(c, cx, cy + 36, White, std::to_string(id) + " " + std::to_string(w) + "x" + std::to_string(h));
    }
}

// The window as the game builds its own: a title plate, then corners, the fill, the frame's corners, its edges. Each piece is one of
// the game's pictures (the ids its own pause screen's list uses), laid out for a window of any width and a height that is a whole
// number of 64-pixel edge pieces plus 48
void Window(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    if (g_record != nullptr)
    {
        // (the game's own frame pieces cannot be drawn here: a plain frame stands for them)
        g_record->push_back({0, x0, y0, x1, y1, 0x80402010u, 0, std::string()});
        g_record->push_back({0, x0, y0, x1, y0 + 3, 0x80C09060u, 0, std::string()});
        g_record->push_back({0, x0, y1 - 3, x1, y1, 0x80C09060u, 0, std::string()});
        g_record->push_back({0, x0, y0, x0 + 3, y1, 0x80C09060u, 0, std::string()});
        g_record->push_back({0, x1 - 3, y0, x1, y1, 0x80C09060u, 0, std::string()});
        return;
    }
    const int w = x1 - x0, h = y1 - y0;
    struct Piece
    {
        int16_t id;
        int8_t flip;
        int16_t x, y, w, h;
    };
    std::vector<Piece> pieces = {
        {12, 0, 280, 24, 80, 24},   {129, 0, 296, 28, 50, 16},                                   // the title plate (OPTIONS)
        {126, 0, static_cast<int16_t>(x0), static_cast<int16_t>(y0), 24, 24},
        {126, 1, static_cast<int16_t>(x1 - 24), static_cast<int16_t>(y0), 24, 24},
        {127, 0, static_cast<int16_t>(x0), static_cast<int16_t>(y1 - 24), 24, 24},
        {127, 1, static_cast<int16_t>(x1 - 24), static_cast<int16_t>(y1 - 24), 24, 24},         // the corners
        {128, 0, static_cast<int16_t>(x0 + 24), static_cast<int16_t>(y0 + 3), static_cast<int16_t>(w - 48), static_cast<int16_t>(h - 7)},
        {128, 0, static_cast<int16_t>(x0 + 5), static_cast<int16_t>(y0 + 24), 19, static_cast<int16_t>(h - 48)},
        {128, 0, static_cast<int16_t>(x1 - 24), static_cast<int16_t>(y0 + 24), 19, static_cast<int16_t>(h - 48)},  // the fill
        {121, 0, static_cast<int16_t>(x0), static_cast<int16_t>(y0), 24, 24},
        {121, 1, static_cast<int16_t>(x1 - 24), static_cast<int16_t>(y0), 24, 24},
        {122, 0, static_cast<int16_t>(x0), static_cast<int16_t>(y1 - 24), 24, 24},
        {122, 1, static_cast<int16_t>(x1 - 24), static_cast<int16_t>(y1 - 24), 24, 24},         // the frame's corners
        {124, 0, static_cast<int16_t>(x0 + 24), static_cast<int16_t>(y0), static_cast<int16_t>(w - 48), 8},      // the top edge
    };
    for (int y = y0 + 24; y < y1 - 24; y += 64)
    {
        pieces.push_back({123, 0, static_cast<int16_t>(x0), static_cast<int16_t>(y), 8, 64});
        pieces.push_back({123, 1, static_cast<int16_t>(x1 - 8), static_cast<int16_t>(y), 8, 64});
    }
    pieces.push_back({125, 0, static_cast<int16_t>(x0 + 24), static_cast<int16_t>(y1 - 8), static_cast<int16_t>(w - 48), 8});
    const Ps2Cpu saved = *c;
    const uint32_t list = c->r[29].uw[0] - 0x400;
    for (size_t i = 0; i < pieces.size(); i++)
    {
        const uint32_t a = list + 12 * static_cast<uint32_t>(i);
        wr16(a, static_cast<uint16_t>(pieces[i].id));
        wr8(a + 2, 0);
        wr8(a + 3, static_cast<uint8_t>(pieces[i].flip));
        wr16(a + 4, static_cast<uint16_t>(pieces[i].x));
        wr16(a + 6, static_cast<uint16_t>(pieces[i].y));
        wr16(a + 8, static_cast<uint16_t>(pieces[i].w));
        wr16(a + 10, static_cast<uint16_t>(pieces[i].h));
    }
    c->r[29].sd[0] = static_cast<int32_t>(list - 0x20);
    Call(c, g_layout->drawSprites, list, static_cast<uint32_t>(pieces.size()), 0xFFFFFFFFu);
    *c = saved;
}

Ps2SettingsRow RowOf(int page, int row)
{
    Ps2SettingsRow out = {"", "", "", 0, 0, 0, 0, 0, 0, ""};
    ps2_settings_row(page, row, &out);
    return out;
}

// A row the cursor can rest on: not a heading
bool Rests(int page, int row) { return RowOf(page, row).kind != 0; }

// The first row of the page the cursor can rest on, from `from` in the direction `by` (-1 when there is none)
int Find(int page, int from, int by)
{
    for (int r = from; r >= 0 && r < ps2_settings_row_count(page); r += by)
    {
        if (Rests(page, r))
        {
            return r;
        }
    }
    return -1;
}

// The main menu's frame: the title has no window pieces loaded, so boxes make the border and the dim panel, and the heading is text
void TitleWindow(Ps2Cpu* c, int x0, int y0, int x1, int y1)
{
    // Over the character select the window reaches up over the game's own CHARACTER SELECT banner (which File 2 draws behind the page),
    // its heading in a title bar above the first row's place
    constexpr int OverlayTop = 22, TitleBar = 56;
    const int bannerTop = g.overlay ? OverlayTop : y0;
    // Over a screen of the game's (the difficulty select) the panel is solid, so nothing of that screen shows through it; over the main
    // menu's picture it is a dim glass
    if (g.overlay)
    {
        // (one box over the character select shows it through: stacked, they hide what is behind, the game's own difficulty frames included)
        for (int i = 0; i < 8; i++)
        {
            Box(c, x0, bannerTop, x1, y1, 0x80402010u);
        }
    }
    else
    {
        Box(c, x0, y0, x1, y1, 0x50301008u);
    }
    Box(c, x0, bannerTop, x1, bannerTop + 3, 0x80C09060u);
    Box(c, x0, y1 - 3, x1, y1, 0x80C09060u);
    Box(c, x0, bannerTop, x0 + 3, y1, 0x80C09060u);
    Box(c, x1 - 3, bannerTop, x1, y1, 0x80C09060u);
    if (g.overlay)
    {
        Box(c, x0 + 3, TitleBar, x1 - 3, TitleBar + 1, 0x80C09060u);
    }
    Text(c, 320 - static_cast<int>(g.heading.size()) * 6, g.overlay ? 31 : 62, 0x80808080u, g.heading, 0x18);
}

// What was pressed, clicked or turned before the screen came up is not for it: in play the keys are the game's own, and a Tab that closed the
// status screen would be read as the screen's Tab and turn its first page (the pause opened on Camera)
void DropEarlierInput()
{
    int key, kind;
    char typed[64];
    float x, y;
    while (ps2_take_key(&key))
    {
    }
    while (ps2_take_typed(typed, static_cast<int>(sizeof(typed))) > 0)
    {
    }
    while (ps2_take_click(&x, &y))
    {
    }
    while (ps2_take_mouse_event(&kind, &x, &y))
    {
    }
}

void Begin(bool title, bool rules = false)
{
    DropEarlierInput();
    g.title = title;
    g.overlay = rules;
    g.heading = rules ? "DIFFICULTY" : "OPTIONS";
    g.start = false;
    g_quitFrames = 0;
    g.asking = -1; // (the pause can be closed under a question: Escape there is SELECT, which ends the game's own pause)
    g.at.clear();
    g.heldBefore = rules ? static_cast<uint32_t>(ps2_read_pad()) : 0;
    g.heldFrames = 0;
    g.pages = rules ? ps2_settings_open_rules() : title ? ps2_settings_open_title() : ps2_settings_open();
    g.page = 0;
    g.onTabs = !rules; // (the one page of the Custom screen has no tab list: its first row has the cursor)
    g.row.assign(static_cast<size_t>(g.pages), 0);
    g.scroll.assign(static_cast<size_t>(g.pages), 0);
    for (int p = 0; p < g.pages; p++)
    {
        g.row[static_cast<size_t>(p)] = std::max(0, Find(p, 0, 1));
    }
    g.open = true;
}

// Whether an online game is played (the game's own answer; the registers are put back)
bool OnlineGame(Ps2Cpu* c)
{
    const Ps2Cpu saved = *c;
    ps2_call(c, g_layout->sessionMode);
    const bool online = c->r[2].uw[0] != 0;
    *c = saved;
    return online;
}

// The scenario left as the game's own screen does it once its question is answered
void LeaveScenario(Ps2Cpu* c)
{
    const uint32_t record = g_layout->playerRecords + 0x10E0u * rd8(g_layout->playerNumber);
    Call(c, g_layout->releasePlayer, record);
    wr8(g_layout->quitFlagA, 1);
    wr8(g_layout->quitFlagB, 1);
    if (g_layout->quitFlagC != 0)
    {
        wr8(g_layout->quitFlagC, 1);
    }
    Call(c, g_layout->leaveFirst);
    if (!OnlineGame(c))
    {
        wr8(g_layout->titleFlag, 1);
    }
    g.open = false;
}

void Leave(Ps2Cpu* c)
{
    Play(c, g_layout->soundBack);
    if (g.overlay)
    {
        // The custom settings (Back or START): back to the difficulty box (the select's frame still has the pad)
        g.open = false;
        g.overlay = false;
        return;
    }
    if (g.title && g_title != nullptr)
    {
        // The main menu's list left as its own back does it from the last row: the cursor on that row, the step's counter set, the
        // leaving sound, the next step
        const uint32_t state = rd32(g_title->stateWord) & 0x1FFFFFFFu;
        wr16(state + 4, static_cast<uint16_t>(rd32(state + g_title->rowCount) - 1));
        wr32(state + g_title->counter, 0x14);
        Call(c, g_title->leaveSound, 7);
        wr8(state + 1, static_cast<uint8_t>(rd8(state + 1) + 1));
        wr8(state + 2, 0);
        g.open = false;
        return;
    }
    Call(c, g_layout->leaveFirst);
    wr8(g_layout->leaveFlag, 0);
    Call(c, g_layout->leaveSecond, 0);
    g.open = false;
}
}

// --- the game's own options, as rows ------------------------------------------------------------------------------------------

namespace
{
constexpr uint32_t Sound = 5, Music = 9, Effects = 0xA, ControllerType = 0x2C, ScreenX = 0x2D, ScreenY = 0x2E, Vibration = 0x2F,
                   Brightness = 0x30;
constexpr int BrightnessSteps = 36; // below the default 0x80 two to a step down to 0x38, above it one up to 0xA4

// Texts for the numbered choices, made once
struct Numbers
{
    std::vector<std::string> text;
    std::vector<const char*> choices;
    Numbers(int from, int to, int step, bool sign)
    {
        for (int v = from; v <= to; v += step)
        {
            text.push_back((sign && v > 0 ? "+" : "") + std::to_string(v));
        }
        for (const std::string& t : text)
        {
            choices.push_back(t.c_str());
        }
        choices.push_back(nullptr);
    }
};

// The game's memory is only there once its screen has run (the launcher asks the rows' values without a game)
bool Alive() { return g_cpu != nullptr; }
uint8_t Rd(uint32_t at) { return rd8(g_layout->optionsRecord + at); }
void Wr(uint32_t at, uint32_t v) { wr8(g_layout->optionsRecord + at, static_cast<uint8_t>(v)); }

int ReadType() { return Alive() ? std::min<int>(Rd(ControllerType), 5) : 0; }
void WriteType(int v) { if (Alive()) Wr(ControllerType, static_cast<uint32_t>(v)); }
int ReadVibration() { return Alive() ? Rd(Vibration) & 1 : 1; }
void WriteVibration(int v)
{
    if (Alive())
    {
        Wr(Vibration, static_cast<uint32_t>(v));
        if (v == 1)
        {
            Call(g_cpu, g_layout->applyVibration, 2);
        }
    }
}
int ReadSound() { return Alive() ? Rd(Sound) & 1 : 0; }
void WriteSound(int v)
{
    if (Alive())
    {
        Wr(Sound, static_cast<uint32_t>(v));
        Call(g_cpu, g_layout->applySound, static_cast<uint32_t>(v));
    }
}
int ReadMusic() { return Alive() ? std::min<int>(Rd(Music), 7) : 7; }
void WriteMusic(int v)
{
    if (Alive())
    {
        Wr(Music, static_cast<uint32_t>(v));
        Call(g_cpu, g_layout->applyMusic, static_cast<uint32_t>(v));
    }
}
int ReadEffects() { return Alive() ? std::min<int>(Rd(Effects), 7) : 7; }
void WriteEffects(int v)
{
    if (Alive())
    {
        Wr(Effects, static_cast<uint32_t>(v));
        Call(g_cpu, g_layout->applyEffects, static_cast<uint32_t>(v));
    }
}
int ReadBrightness()
{
    if (!Alive())
    {
        return BrightnessSteps;
    }
    const int v = Rd(Brightness);
    return std::clamp(v < 0x80 ? BrightnessSteps - (0x80 - v) / 2 : BrightnessSteps + (v - 0x80), 0, 2 * BrightnessSteps);
}
void WriteBrightness(int v)
{
    if (Alive())
    {
        Wr(Brightness, static_cast<uint32_t>(v <= BrightnessSteps ? 0x80 - (BrightnessSteps - v) * 2 : 0x80 + (v - BrightnessSteps)));
    }
}
int ReadScreen(uint32_t at, int step) { return Alive() ? std::clamp((static_cast<int8_t>(Rd(at)) + 10) / step, 0, 20 / step) : 10 / step; }
void WriteScreen(uint32_t at, int step, int v)
{
    if (Alive())
    {
        Wr(at, static_cast<uint32_t>(v * step - 10));
        Call(g_cpu, g_layout->applyScreen, static_cast<uint32_t>(static_cast<int8_t>(Rd(ScreenX))),
             static_cast<uint32_t>(static_cast<int8_t>(Rd(ScreenY))));
    }
}
int ReadScreenX() { return ReadScreen(ScreenX, 1); }
void WriteScreenX(int v) { WriteScreen(ScreenX, 1, v); }
int ReadScreenY() { return ReadScreen(ScreenY, 2); }
void WriteScreenY(int v) { WriteScreen(ScreenY, 2, v); }

const char* const TypeChoices[] = {"Type A", "Type B", "Type C", "Type D", "Type E", "Type F", nullptr};
const char* const VibrationChoices[] = {"Off", "On", nullptr};
const char* const SoundChoices[] = {"Stereo", "Monaural", nullptr};
const char* const StyleChoices[] = {"Classic", "Tactical", "Dossier", nullptr};
int g_styleRow = -1; // the Display tab's Menu style (the look of this screen)
}

void Use(const Layout& layout)
{
    g_layout = &layout;
    static const Numbers level(0, 7, 1, false), brightness(-BrightnessSteps, BrightnessSteps, 1, true), x(-10, 10, 1, true),
        y(-10, 10, 2, true);
    ModSettings::AddKept({"Controls", "Controller", "Controller type", "Which buttons do what on the controller", TypeChoices, 0, ReadType, WriteType});
    ModSettings::AddKept({"Controls", nullptr, "Vibration", "The controller's vibration", VibrationChoices, 1, ReadVibration,
                          WriteVibration});
    ModSettings::AddKept({"Sound", "Sound", "Sound", "Stereo or monaural", SoundChoices, 0, ReadSound, WriteSound});
    ModSettings::AddKept({"Sound", "Volume", "Music volume", "The music's level, 0 to 7", level.choices.data(), 7, ReadMusic, WriteMusic});
    ModSettings::AddKept({"Sound", nullptr, "Effects volume", "The sound effects' level, 0 to 7", level.choices.data(), 7, ReadEffects,
                          WriteEffects});
    g_styleRow = ModSettings::AddKept({"Display", "Menu", "Menu style", "Classic, Tactical (numbered tabs) or Dossier (tabs on top, info panel)", StyleChoices, 0});
    ModSettings::AddKept({"Display", "Television", "Console brightness", "Brightness as the original game offered it", brightness.choices.data(),
                          BrightnessSteps, ReadBrightness, WriteBrightness});
    ModSettings::AddKept({"Display", nullptr, "Screen position across", "Moves the picture left or right on the television",
                          x.choices.data(), 10, ReadScreenX, WriteScreenX});
    ModSettings::AddKept({"Display", nullptr, "Screen position up and down", "Moves the picture up or down on the television",
                          y.choices.data(), 5, ReadScreenY, WriteScreenY});
}

void AddActions(std::vector<Ps2GameAction>& actions)
{
    // (the game's own question is followed by ten frames before it lets go: as many are waited here)
    static const auto quit = [] { g_quitFrames = 10; };
    actions.push_back({"Quit", nullptr, "Quit to main menu", nullptr, quit,
                       "Ends this scenario as a loss. Results come first, then the main menu", [] { return g_onlineGame ? 0 : 1; },
                       "Quit to the main menu?"});
    actions.push_back({"Quit", nullptr, "Leave the online game", nullptr, quit,
                       "Ends this scenario for you as a loss, then goes on to the lobby", [] { return g_onlineGame ? 1 : 0; },
                       "Leave the online game?"});
}

// --- the screen's places, and what the mouse and the keyboard do ---------------------------------------------------------

namespace
{
namespace Lay
{
constexpr int x0 = 16, y0 = 56, x1 = 624, y1 = 424;
constexpr int listLeft = x0 + 16, listRight = x0 + 174, divider = x0 + 182, rowsLeft = x0 + 198, rowsRight = x1 - 28;
constexpr int top = 92, line = 24, shown = 11, tabTop = 90, tabPitch = 40;
constexpr int cellWidth = 76, charWidth = 10; // (the font moves on half its size for each letter: 10 at size 20)
}

// A colour as the game's solid boxes and font take it: 0x80 is a channel's full value, so r, g, b of 0 to 255 are halved
constexpr uint32_t Rgb(int r, int g, int b, int a = 0x80)
{
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b / 2) << 16) | (static_cast<uint32_t>(g / 2) << 8) |
           static_cast<uint32_t>(r / 2);
}
constexpr uint32_t White = Rgb(255, 255, 255), Dim = Rgb(150, 156, 170), Green = Rgb(0, 255, 0), Accent = Rgb(235, 130, 30),
                   AccentSoft = Rgb(110, 62, 20), Pill = Rgb(48, 62, 102), PillHot = Rgb(104, 70, 26), Track = Rgb(58, 68, 96),
                   OnText = Rgb(110, 235, 130), HeadingText = Rgb(255, 190, 80), Hover = Rgb(255, 255, 255, 0x1C);

// What the pointer can act on: the part of the screen, which tab or row it belongs to, and for an arrow its direction
enum class Part { Tab, Row, Arrow, Value, Bar, Cell, Back, Track, Yes, No, Start, AskKey };
struct Region
{
    int x0, y0, x1, y1;
    Part part;
    int index;
    int column;
};
std::vector<Region> g_regions; // as the last frame drew them

// A line of text asked for on the Difficulty screen (the rule sets' name); written after Outline, below
bool AskOpen();
void AskStep(Ps2Cpu* c);
void AskPaint(Ps2Cpu* c);

const Region* At(int x, int y)
{
    for (auto it = g_regions.rbegin(); it != g_regions.rend(); ++it)
    {
        if (x >= it->x0 && x < it->x1 && y >= it->y0 && y < it->y1)
        {
            return &*it;
        }
    }
    return nullptr;
}

int Columns() { return std::max(1, ps2_settings_binding_columns()); }

// SDL's scancodes for the keys the screen reads
constexpr int KeyEscape = 41, KeyTab = 43, KeyDelete = 76, KeyHome = 74, KeyPageUp = 75, KeyEnd = 77, KeyPageDown = 78;

void SelectRow(int r)
{
    int& row = g.row[static_cast<size_t>(g.page)];
    if (row != r)
    {
        row = r;
        g.column = 0;
    }
    g.onTabs = false;
}

// The view scrolled by `by` rows, the cursor kept inside it
void Scroll(int by)
{
    const int count = ps2_settings_row_count(g.page);
    int& first = g.scroll[static_cast<size_t>(g.page)];
    first = std::clamp(first + by, 0, std::max(0, count - Lay::shown));
    if (g.onTabs)
    {
        return;
    }
    int& row = g.row[static_cast<size_t>(g.page)];
    if (row < first)
    {
        const int found = Find(g.page, first, 1);
        row = found >= 0 ? found : row;
    }
    else if (row >= first + Lay::shown)
    {
        const int found = Find(g.page, first + Lay::shown - 1, -1);
        row = found >= 0 ? found : row;
    }
}

// A bar's value set from where along it the pointer is
void SetBar(Ps2Cpu* c, int row, const Region& bar, int x)
{
    const Ps2SettingsRow info = RowOf(g.page, row);
    if (info.bar == 0 || info.maximum <= 0 || bar.x1 <= bar.x0)
    {
        return;
    }
    const int width = bar.x1 - bar.x0;
    const int target = std::clamp(((x - bar.x0) * info.maximum + width / 2) / width, 0, info.maximum);
    bool moved = false;
    for (int guard = 0; guard < 64; guard++)
    {
        const int value = RowOf(g.page, row).place;
        if (value == target)
        {
            break;
        }
        ps2_settings_change(g.page, row, target > value ? 1 : -1);
        moved = true;
    }
    if (moved)
    {
        Play(c, g_layout->soundMove);
    }
}

void BeginCapture(int row, int column)
{
    g.capturing = true;
    g.capRow = row;
    g.capCol = column;
    g.capWait = 3; // the press that began it is let go first
}

void EndCapture()
{
    g.capturing = false;
    g.settle = 15;
}

// The list scrolled to where along the scroll bar's track the pointer is (a click on the track, or dragging along it)
void ScrollToTrack(const Region& track, int y)
{
    const int count = ps2_settings_row_count(g.page);
    if (count > Lay::shown)
    {
        const int span = track.y1 - track.y0;
        g.scroll[static_cast<size_t>(g.page)] = 0;
        Scroll(std::clamp((y - track.y0) * (count - Lay::shown) / std::max(1, span), 0, count - Lay::shown));
    }
}

// An action done, or its question put up first when it has one
void DoAction(Ps2Cpu* c, int row)
{
    const Ps2SettingsRow info = RowOf(g.page, row);
    if (info.enabled == 0)
    {
        return;
    }
    Play(c, g_layout->soundChoose);
    if (info.question[0] != 0)
    {
        g.asking = row;
        g.askingYes = false;
        return;
    }
    ps2_settings_activate(g.page, row);
}

// The question answered
void Answer(Ps2Cpu* c, bool yes)
{
    const int row = g.asking;
    g.asking = -1;
    Play(c, yes ? g_layout->soundChoose : g_layout->soundBack);
    if (yes)
    {
        ps2_settings_activate(g.page, row);
    }
}

// A tab opened from the list: into its rows, or straight to its action when that is all it has (Quit)
void OpenTab(Ps2Cpu* c)
{
    if (ps2_settings_row_count(g.page) == 1 && RowOf(g.page, 0).kind == 2)
    {
        DoAction(c, 0);
        return;
    }
    g.onTabs = false;
    Play(c, g_layout->soundMove);
}

// A left click on the screen (x, y in the picture's pixels). The right button does nothing here, but binds a key's cell to it
// while a key is waited for (Input)
bool Click(Ps2Cpu* c, int x, int y)
{
    if (g.asking >= 0)
    {
        const Region* hit = At(x, y);
        if (hit != nullptr && (hit->part == Part::Yes || hit->part == Part::No))
        {
            Answer(c, hit->part == Part::Yes);
        }
        return false;
    }
    const Region* hit = At(x, y);
    if (g.capturing)
    {
        // A click is the left mouse button for the cell
        if (g.capWait <= 0)
        {
            ps2_settings_bind(g.page, g.capRow, g.capCol, 1, 1);
            EndCapture();
            Play(c, g_layout->soundChoose);
        }
        return false;
    }
    if (hit == nullptr)
    {
        return false;
    }
    switch (hit->part)
    {
    case Part::Tab:
        g.page = hit->index;
        g.onTabs = true;
        Play(c, g_layout->soundMove);
        break;
    case Part::Start:
        g.start = true;
        Leave(c);
        return true;
    case Part::Back:
        Leave(c);
        return true;
    case Part::Track:
        ScrollToTrack(*hit, y);
        g.dragTrack = true;
        break;
    case Part::Row:
        SelectRow(hit->index);
        if (RowOf(g.page, hit->index).kind == 2)
        {
            DoAction(c, hit->index);
        }
        break;
    case Part::Arrow:
    case Part::Value:
    {
        SelectRow(hit->index);
        const int by = hit->part == Part::Arrow ? hit->column : 1;
        if (RowOf(g.page, hit->index).enabled != 0)
        {
            ps2_settings_change(g.page, hit->index, by);
            Play(c, g_layout->soundMove);
        }
        break;
    }
    case Part::Bar:
        SelectRow(hit->index);
        SetBar(c, hit->index, *hit, x);
        g.drag = hit->index;
        break;
    case Part::Cell:
        SelectRow(hit->index);
        g.column = hit->column;
        BeginCapture(hit->index, hit->column);
        Play(c, g_layout->soundChoose);
        break;
    default:
        break;
    }
    return false;
}

// Delete, or the pad's Square: a key row's cell cleared, or a changed setting put back to how it started
void ClearOrReset(Ps2Cpu* c)
{
    const int row = g.row[static_cast<size_t>(g.page)];
    if (g.onTabs || g.asking >= 0)
    {
        return;
    }
    if (RowOf(g.page, row).kind == 3)
    {
        ps2_settings_clear_key(g.page, row, g.column);
        Play(c, g_layout->soundBack);
    }
    else if (RowOf(g.page, row).changed != 0)
    {
        ps2_settings_reset_row(g.page, row);
        Play(c, g_layout->soundBack);
    }
}

// The pad's Square (the keyboard's F in the menus) is Delete's job, so a controller can clear a cell or reset a setting too
bool PadSquarePressed()
{
    static bool before = false;
    const bool now = ((static_cast<uint32_t>(ps2_read_pad()) >> 15) & 1) != 0;
    const bool pressed = now && !before;
    before = now;
    return pressed;
}

// The mouse and the keys the pad doesn't carry; true when the screen was left
bool Input(Ps2Cpu* c)
{
    float fx, fy;
    int kind, key;
    while (ps2_take_key(&key))
    {
        if (g.capturing)
        {
            if (g.capWait <= 0)
            {
                if (key == KeyEscape)
                {
                    Play(c, g_layout->soundBack);
                }
                else
                {
                    ps2_settings_bind(g.page, g.capRow, g.capCol, 0, key);
                    Play(c, g_layout->soundChoose);
                }
                EndCapture();
            }
            continue;
        }
        if (g.asking >= 0)
        {
            continue; // (the question is answered with the game's own buttons and the mouse)
        }
        switch (key)
        {
        case KeyDelete: ClearOrReset(c); break;
        case KeyTab:
            g.page = (g.page + 1) % g.pages;
            Play(c, g_layout->soundMove);
            break;
        case KeyPageUp: Scroll(-(Lay::shown - 1)); break;
        case KeyPageDown: Scroll(Lay::shown - 1); break;
        case KeyHome:
            Scroll(-100000);
            break;
        case KeyEnd:
            Scroll(100000);
            break;
        default: break;
        }
    }
    if (PadSquarePressed() && !g.capturing)
    {
        ClearOrReset(c);
    }
    if (g.capWait > 0)
    {
        g.capWait--;
    }
    if (ps2_mouse_moved(&fx, &fy) && !g.capturing)
    {
        g.mx = static_cast<int>(fx * 640);
        g.my = static_cast<int>(fy * 448);
        const Region* hit = At(g.mx, g.my);
        if (g.asking >= 0)
        {
            g.askingYes = hit != nullptr && (hit->part == Part::Yes || hit->part == Part::No) ? hit->part == Part::Yes : g.askingYes;
        }
        else if (g.drag < 0)
        {
            if (hit != nullptr && (hit->part == Part::Row || hit->part == Part::Arrow || hit->part == Part::Value ||
                                   hit->part == Part::Bar || hit->part == Part::Cell))
            {
                SelectRow(hit->index);
                if (hit->part == Part::Cell)
                {
                    g.column = hit->column;
                }
            }
        }
    }
    if (g.dragTrack)
    {
        if (ps2_mouse_left_held())
        {
            for (const Region& r : g_regions)
            {
                if (r.part == Part::Track)
                {
                    ScrollToTrack(r, g.my);
                }
            }
        }
        else
        {
            g.dragTrack = false;
        }
    }
    if (g.drag >= 0)
    {
        if (ps2_mouse_left_held())
        {
            for (const Region& r : g_regions)
            {
                if (r.part == Part::Bar && r.index == g.drag)
                {
                    SetBar(c, g.drag, r, g.mx);
                }
            }
        }
        else
        {
            g.drag = -1;
        }
    }
    while (ps2_take_click(&fx, &fy))
    {
        g.mx = static_cast<int>(fx * 640);
        g.my = static_cast<int>(fy * 448);
        if (Click(c, g.mx, g.my))
        {
            return true;
        }
    }
    while (ps2_take_mouse_event(&kind, &fx, &fy))
    {
        g.mx = static_cast<int>(fx * 640);
        g.my = static_cast<int>(fy * 448);
        if (kind == PS2_MOUSE_WHEEL_UP || kind == PS2_MOUSE_WHEEL_DOWN)
        {
            const int by = kind == PS2_MOUSE_WHEEL_UP ? -1 : 1;
            if (g.capturing || g.asking >= 0)
            {
                continue;
            }
            if (g.mx < Lay::divider)
            {
                g.page = (g.page + by + g.pages) % g.pages;
                Play(c, g_layout->soundMove);
            }
            else
            {
                Scroll(by * 3);
            }
        }
        else if (g.capturing && g.capWait <= 0)
        {
            ps2_settings_bind(g.page, g.capRow, g.capCol, 1, kind);
            EndCapture();
            Play(c, g_layout->soundChoose);
        }
    }
    return false;
}

std::vector<std::string>* g_cuts = nullptr; // set: what the screens cut is written there (RecordCuts)

// Text cut to the chars that fit, ending in two dots
std::string Fit(const std::string& text, int chars)
{
    if (static_cast<int>(text.size()) <= chars)
    {
        return text;
    }
    if (g_cuts != nullptr)
    {
        g_cuts->push_back(text);
    }
    return text.substr(0, static_cast<size_t>(std::max(0, chars - 2))) + "..";
}

std::string Upper(const char* text)
{
    std::string out;
    for (const char* q = text; *q != '\0'; q++)
    {
        out += static_cast<char>(std::toupper(static_cast<unsigned char>(*q)));
    }
    return out;
}

// Words broken into lines of at most `chars`
std::vector<std::string> Wrap(const std::string& text, int chars)
{
    std::vector<std::string> lines;
    std::string current, word;
    auto flush = [&] {
        if (!word.empty())
        {
            if (!current.empty() && static_cast<int>(current.size() + 1 + word.size()) > chars)
            {
                lines.push_back(current);
                current.clear();
            }
            current += (current.empty() ? "" : " ") + word;
            word.clear();
        }
    };
    for (char ch : text)
    {
        if (ch == ' ')
        {
            flush();
        }
        else
        {
            word += ch;
        }
    }
    flush();
    if (!current.empty())
    {
        lines.push_back(current);
    }
    return lines;
}
}

// A key's name as the cells show it: the side first as a letter, the mouse's buttons short ("Left Ctrl" is "L Ctrl", "Mouse Right" "Mouse R")
std::string ShortKey(std::string key)
{
    auto swap = [&](const char* from, const char* to) {
        if (key.rfind(from, 0) == 0)
        {
            key = std::string(to) + key.substr(std::string(from).size());
        }
    };
    if (key == "Mouse Left" || key == "Mouse Right" || key == "Mouse Middle")
    {
        return "Mouse " + key.substr(6, 1);
    }
    swap("Left ", "L ");
    swap("Right ", "R ");
    return key;
}

bool Open() { return g.open; }

namespace
{
bool g_leaveAsked = false; // AskLeave: the pause settings close at their next frame
}

void AskLeave() { g_leaveAsked = true; }

// --- the screen -------------------------------------------------------------------------------------------------------------

// The screen's input and its changes, once a frame (the pause's tick and the main menu's both run it)
void FrameEnd(Ps2Cpu* c)
{
    if (!g.title)
    {
        Call(c, g_layout->frameEnd);
    }
}

// The captured pad's buttons as the screen's own bits (direction, back, confirm), with edges and a repeat while a direction is held; circle
// confirms and cross goes back, as in the Japanese games
void RawButtons(uint32_t& buttons, bool& confirm)
{
    const uint32_t held = static_cast<uint32_t>(ps2_read_pad());
    const uint32_t fresh = held & ~g.heldBefore;
    uint32_t direction = 0;
    auto bits = [](uint32_t v, uint32_t up, uint32_t right, uint32_t down, uint32_t left) {
        return ((v >> 4) & 1 ? up : 0) | ((v >> 5) & 1 ? right : 0) | ((v >> 6) & 1 ? down : 0) | ((v >> 7) & 1 ? left : 0);
    };
    const uint32_t heldDirection = bits(held, Up, Right, Down, Left);
    direction = bits(fresh, Up, Right, Down, Left);
    g.heldFrames = heldDirection != 0 && (held & 0xF0u) == (g.heldBefore & 0xF0u) ? g.heldFrames + 1 : 0;
    if (heldDirection != 0 && g.heldFrames > 24 && g.heldFrames % 6 == 0)
    {
        direction = heldDirection; // held: it repeats
    }
    buttons = direction | ((fresh >> 14) & 1 ? Back : 0) | ((fresh >> 12) & 1 ? Back : 0);
    confirm = ((fresh >> 13) & 1) != 0;
    if ((fresh >> 3) & 1) // START: play with these settings
    {
        g.start = true;
    }
    g.heldBefore = held;
}

// What the cursor is on, said when it changes (the Audio tab's "Read menus aloud"): the tab's name, or the row's label and value
void Narrate()
{
    static std::string last;
    std::string line;
    if (g.onTabs)
    {
        line = ps2_settings_page_title(g.page);
    }
    else
    {
        const Ps2SettingsRow info = RowOf(g.page, g.row[static_cast<size_t>(g.page)]);
        line = std::string(info.label) + (info.value[0] != 0 ? ", " : "") + info.value;
    }
    if (line != last)
    {
        last = line;
        Narrator::Say(line.c_str());
    }
}

// The cursor kept on its row when rows above it have come or gone since the last frame (a switch that shows others, a tab put back),
// and off a heading or a row that is no longer there
void FollowRow()
{
    const int count = ps2_settings_row_count(g.page);
    int& row = g.row[static_cast<size_t>(g.page)];
    if (row < count && Rests(g.page, row) && (g.at.empty() || g.at == RowOf(g.page, row).label))
    {
        return;
    }
    for (int away = 1; !g.at.empty() && away < count + row; away++)
    {
        for (int r : {row - away, row + away})
        {
            if (r >= 0 && r < count && Rests(g.page, r) && g.at == RowOf(g.page, r).label)
            {
                g.scroll[static_cast<size_t>(g.page)] += r - row; // (the row stays where it was on the screen)
                row = r;
                return;
            }
        }
    }
    // The row itself is gone: the nearest one above it, or the first
    const int above = Find(g.page, std::min(row, count - 1), -1);
    row = above >= 0 ? above : std::max(0, Find(g.page, 0, 1));
}

void StepScreen(Ps2Cpu* c);

void Step(Ps2Cpu* c)
{
    FollowRow();
    StepScreen(c);
    if (g.open)
    {
        g.at = RowOf(g.page, g.row[static_cast<size_t>(g.page)]).label;
    }
}

void StepScreen(Ps2Cpu* c)
{
    g.frames++;
    if (AskOpen())
    {
        AskStep(c); // a line of text is being asked for: it takes the keys, the pad and the mouse
        return;
    }
    if (g_leaveAsked)
    {
        // A button on the screen asked it to close (photo mode's): only the pause settings do, as Back would
        g_leaveAsked = false;
        if (!g.title && !g.overlay)
        {
            Leave(c);
            return;
        }
    }
    if (g_quitFrames > 0)
    {
        if (--g_quitFrames == 0)
        {
            LeaveScenario(c);
        }
        FrameEnd(c);
        return;
    }
    const bool wasCapturing = g.capturing;
    Narrate();
    if (Input(c))
    {
        return;
    }
    uint32_t buttons = 0;
    bool confirm = false;
    if (g.overlay)
    {
        RawButtons(buttons, confirm);
        if (g.start)
        {
            Leave(c); // START: play with these settings
            return;
        }
    }
    else
    {
        buttons = rd32(g_layout->padRecord + 0x18) | rd32(g_layout->padRecord);
        confirm = g.title ? (rd32(g_layout->padRecord) & Confirm) != 0 : (rd32(g_layout->actionWord) & Confirm) != 0;
    }
    if (g.capturing || wasCapturing || g.settle > 0)
    {
        // A cell waits for its key, or the key just bound is still down: the pad is let go
        if (g.settle > 0 && !g.capturing)
        {
            g.settle--;
        }
        buttons = 0;
        confirm = false;
        wr32(g_layout->actionWord, rd32(g_layout->actionWord) & ~Confirm);
    }
    int& row = g.row[static_cast<size_t>(g.page)];
    if (g.asking >= 0)
    {
        // The question: Left and Right move between Yes and No, Confirm takes the one chosen, Back is No
        if (buttons & (Left | Right))
        {
            g.askingYes = (buttons & Left) != 0;
            Play(c, g_layout->soundMove);
        }
        else if (confirm || (buttons & Back))
        {
            Answer(c, confirm && g.askingYes);
        }
        if (confirm && !g.title)
        {
            wr32(g_layout->actionWord, rd32(g_layout->actionWord) & ~Confirm);
        }
        FrameEnd(c);
        return;
    }
    if (buttons & Back)
    {
        // Back from the rows goes to the tab list; from the list it leaves (the Difficulty screen has no list: Back leaves)
        if (g.onTabs || g.overlay)
        {
            Leave(c);
            return;
        }
        g.onTabs = true;
        Play(c, g_layout->soundBack);
    }
    else if (g.onTabs)
    {
        // The tab list on the left: Up and Down choose a tab, Right or Confirm go into its rows
        const int by = (buttons & Down) ? 1 : (buttons & Up) ? -1 : 0;
        if (by != 0)
        {
            g.page = (g.page + by + g.pages) % g.pages;
            Play(c, g_layout->soundMove);
        }
        else if ((buttons & Right) || confirm)
        {
            OpenTab(c);
        }
    }
    else
    {
        if (buttons & Up)
        {
            const int up = Find(g.page, row - 1, -1);
            if (up >= 0)
            {
                row = up;
                g.column = 0;
                Play(c, g_layout->soundMove);
            }
        }
        else if (buttons & Down)
        {
            const int down = Find(g.page, row + 1, 1);
            if (down >= 0)
            {
                row = down;
                g.column = 0;
                Play(c, g_layout->soundMove);
            }
        }
        else if (buttons & (Left | Right))
        {
            const Ps2SettingsRow info = RowOf(g.page, row);
            if (info.kind == 1)
            {
                if (info.enabled != 0)
                {
                    ps2_settings_change(g.page, row, (buttons & Right) ? 1 : -1);
                    Play(c, g_layout->soundMove);
                }
            }
            else if (info.kind == 3)
            {
                // A key row: Left and Right move between its cells; Left from the first goes back to the tabs
                if ((buttons & Right) && g.column + 1 < Columns())
                {
                    g.column++;
                    Play(c, g_layout->soundMove);
                }
                else if ((buttons & Left) && g.column > 0)
                {
                    g.column--;
                    Play(c, g_layout->soundMove);
                }
                else if (buttons & Left)
                {
                    g.onTabs = true;
                    Play(c, g_layout->soundBack);
                }
            }
            else if (buttons & Left)
            {
                g.onTabs = true; // a row with nothing to change: Left goes back to the tabs
                Play(c, g_layout->soundBack);
            }
        }
        else if (confirm)
        {
            const Ps2SettingsRow r = RowOf(g.page, row);
            if (r.kind == 2)
            {
                DoAction(c, row);
            }
            else if (r.kind == 1 && r.enabled != 0)
            {
                ps2_settings_change(g.page, row, 1);
                Play(c, g_layout->soundMove);
            }
            else if (r.kind == 3)
            {
                BeginCapture(row, g.column);
                Play(c, g_layout->soundChoose);
            }
        }
    }
    if (confirm)
    {
        if (!g.title)
        {
            wr32(g_layout->actionWord, rd32(g_layout->actionWord) & ~Confirm);
        }
    }
    FrameEnd(c);
}

// Whether the game's pause is up: the status task is among its active tasks
bool PauseUp()
{
    const uint32_t count = std::min<uint32_t>(rd32(g_layout->taskCount), 8);
    for (uint32_t n = 0; n < count; n++)
    {
        if (rd32(g_layout->taskList + 4 * n) == g_layout->statusTask)
        {
            return true;
        }
    }
    return false;
}

void Tick(Ps2Cpu* c, Ps2Function original)
{
    g_cpu = c;
    static const bool off = std::getenv("BH_NATIVE_SETTINGS_OFF") != nullptr; // (to see the game's own screen beside ours)
    if (off)
    {
        original(c);
        return;
    }
    if (g_layout == nullptr || rd8(g_layout->menuState) == 0)
    {
        g.open = false;
        original(c); // the game's own set-up
        return;
    }
    if (!g.open)
    {
        g_onlineGame = OnlineGame(c);
        Begin(false);
    }
    Step(c);
}


// --- the looks ----------------------------------------------------------------------------------------------------------------
// Three styles of the one screen, all made of the game's own boxes, font and window frame, after pieces of its other screens:
// Classic (the character select's blue highlight bar and outlined buttons), Tactical (numbered tabs, a hazard rule, segmented
// bars, corner brackets) and Dossier (the status screen's pill tabs across the top, and an info panel beside the rows)
namespace
{
enum Style { Classic, Tactical, Dossier, Styles };
int StyleNow()
{
    static const char* env = std::getenv("BH_NATIVE_STYLE"); // for the pictures: a number, or "cycle" (every 15 seconds)
    if (env != nullptr)
    {
        if (std::string(env) == "cycle")
        {
            return (g.frames / (15 * 60)) % Styles;
        }
        return std::clamp(std::atoi(env), 0, Styles - 1);
    }
    return g_styleRow >= 0 ? std::clamp(ModSettings::Choice(g_styleRow), 0, Styles - 1) : Classic;
}

// An outline of 1 pixel, over a fill
void Outline(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t line, uint32_t fill)
{
    Box(c, x0, y0, x1, y1, line);
    Box(c, x0 + 1, y0 + 1, x1 - 1, y1 - 1, fill);
}

// --- a line of text asked for (a module's: the rule sets' name) ----------------------------------------------------------------
// A box over the screen with the text, a grid of letters (the pad and the mouse choose from it) and DEL, OK and CANCEL; the keyboard
// types straight into it, Backspace deletes, Enter accepts and Escape cancels
struct AskState
{
    bool open = false;
    std::string title, text, problem;
    size_t max = 16;
    std::string (*accept)(const std::string&) = nullptr; // "" accepted, else what is wrong
    int row = 0, col = 0;
    uint32_t heldBefore = 0;
    int frames = 0;
};
AskState g_ask;
const char* const AskRows[] = {"ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "0123456789 ._-"};
constexpr int AskLetterRows = 3;
const char* const AskActions[] = {"DEL", "OK", "CANCEL"};

int AskRowLength(int row) { return row < AskLetterRows ? static_cast<int>(std::strlen(AskRows[row])) : 3; }

void AskKeyPlace(int row, int col, int& x0, int& y0, int& x1, int& y1)
{
    if (row < AskLetterRows)
    {
        x0 = 130 + col * 28;
        y0 = 214 + row * 30;
        x1 = x0 + 26;
        y1 = y0 + 24;
    }
    else
    {
        x0 = 130 + col * 128;
        y0 = 214 + AskLetterRows * 30 + 6;
        x1 = x0 + 120;
        y1 = y0 + 24;
    }
}

bool AskOpen() { return g_ask.open; }

void AskType(char ch)
{
    const bool plain = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '.' || ch == '_' || ch == '-';
    if (plain && g_ask.text.size() < g_ask.max)
    {
        g_ask.text += ch;
        g_ask.problem.clear();
    }
}

void AskAccept(Ps2Cpu* c)
{
    g_ask.problem = g_ask.accept != nullptr ? g_ask.accept(g_ask.text) : std::string();
    if (g_ask.problem.empty())
    {
        g_ask.open = false;
        g.settle = 8; // (the press that closed the box is not a press on the row under it)
        g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
        Play(c, g_layout->soundChoose);
    }
    else
    {
        Play(c, g_layout->soundBack);
    }
}

void AskCancel(Ps2Cpu* c)
{
    g_ask.open = false;
    g.settle = 8;
    g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
    Play(c, g_layout->soundBack);
}

void AskPress(Ps2Cpu* c, int row, int col)
{
    if (!g_ask.open)
    {
        return;
    }
    if (row < AskLetterRows)
    {
        AskType(AskRows[row][col]);
        Play(c, g_layout->soundMove);
    }
    else if (col == 0)
    {
        if (!g_ask.text.empty())
        {
            g_ask.text.pop_back();
        }
        g_ask.problem.clear();
        Play(c, g_layout->soundMove);
    }
    else if (col == 1)
    {
        AskAccept(c);
    }
    else
    {
        AskCancel(c);
    }
}

void AskStep(Ps2Cpu* c)
{
    g_ask.frames++;
    char typed[32];
    const int count = ps2_take_typed(typed, sizeof(typed));
    for (int i = 0; i < count; i++)
    {
        const char ch = typed[i];
        if (ch == '\b' || ch == 0x7F)
        {
            if (!g_ask.text.empty())
            {
                g_ask.text.pop_back();
            }
            g_ask.problem.clear();
        }
        else if (ch == '\r' || ch == '\n')
        {
            AskAccept(c);
            return;
        }
        else
        {
            AskType(ch);
        }
    }
    auto clampCol = [&] { g_ask.col = std::clamp(g_ask.col, 0, AskRowLength(g_ask.row) - 1); };
    auto move = [&](int dr, int dc) {
        g_ask.row = std::clamp(g_ask.row + dr, 0, AskLetterRows);
        g_ask.col = std::clamp(g_ask.col + dc, 0, AskRowLength(g_ask.row) - 1);
        clampCol();
        Play(c, g_layout->soundMove);
    };
    int key;
    bool arrow = false; // an arrow key moved the cursor this frame (the pad's direction it may also have pressed is then not a second move)
    while (ps2_take_key(&key))
    {
        switch (key)
        {
        case KeyEscape: AskCancel(c); return;
        case 40: AskPress(c, g_ask.row, g_ask.col); if (!g_ask.open) { return; } break; // Return presses the key the cursor is on
        case 79: move(0, 1); arrow = true; break;  // right
        case 80: move(0, -1); arrow = true; break; // left
        case 81: move(1, 0); arrow = true; break;  // down
        case 82: move(-1, 0); arrow = true; break; // up
        default: break;
        }
    }
    const uint32_t held = static_cast<uint32_t>(ps2_read_pad()), fresh = held & ~g_ask.heldBefore;
    g_ask.heldBefore = held;
    if (!arrow)
    {
        if ((fresh >> 4) & 1) move(-1, 0);
        if ((fresh >> 5) & 1) move(0, 1);
        if ((fresh >> 6) & 1) move(1, 0);
        if ((fresh >> 7) & 1) move(0, -1);
    }
    if ((fresh >> 15) & 1) // square deletes
    {
        AskPress(c, AskLetterRows, 0);
    }
    if ((fresh >> 14) & 1 || (fresh >> 12) & 1) // cross and triangle go back
    {
        AskCancel(c);
        return;
    }
    if ((fresh >> 13) & 1) // circle presses the key the cursor is on
    {
        AskPress(c, g_ask.row, g_ask.col);
        return;
    }
    float fx, fy;
    int kind;
    if (ps2_mouse_moved(&fx, &fy))
    {
        const Region* hit = At(static_cast<int>(fx * 640), static_cast<int>(fy * 448));
        if (hit != nullptr && hit->part == Part::AskKey && (hit->index / 100 != g_ask.row || hit->index % 100 != g_ask.col))
        {
            g_ask.row = hit->index / 100;
            g_ask.col = hit->index % 100;
        }
    }
    while (ps2_take_click(&fx, &fy))
    {
        // (the click's own place decides, as everywhere)
        const Region* hit = At(static_cast<int>(fx * 640), static_cast<int>(fy * 448));
        if (hit != nullptr && hit->part == Part::AskKey)
        {
            g_ask.row = hit->index / 100;
            g_ask.col = hit->index % 100;
            AskPress(c, g_ask.row, g_ask.col);
            if (!g_ask.open)
            {
                return;
            }
        }
    }
    while (ps2_take_mouse_event(&kind, &fx, &fy))
    {
    }
}

void AskPaint(Ps2Cpu* c)
{
    Outline(c, 112, 104, 528, 358, Accent, Rgb(18, 28, 66));
    Text(c, 128, 112, Rgb(255, 190, 80), g_ask.title);
    Outline(c, 128, 142, 512, 174, Rgb(80, 104, 160), Rgb(8, 12, 26));
    const bool blink = (g_ask.frames / 20) % 2 == 0;
    Text(c, 138, 148, White, g_ask.text + (blink ? "_" : ""));
    if (!g_ask.problem.empty())
    {
        Text(c, 128, 182, Rgb(255, 120, 100), g_ask.problem, 0x12);
    }
    else
    {
        Text(c, 128, 182, Dim, std::to_string(g_ask.text.size()) + " of " + std::to_string(g_ask.max) + " letters. Type, or choose keys", 0x12);
    }
    for (int row = 0; row <= AskLetterRows; row++)
    {
        for (int col = 0; col < AskRowLength(row); col++)
        {
            int x0, y0, x1, y1;
            AskKeyPlace(row, col, x0, y0, x1, y1);
            g_regions.push_back({x0, y0, x1, y1, Part::AskKey, row * 100 + col, 0});
            const bool here = row == g_ask.row && col == g_ask.col;
            Outline(c, x0, y0, x1, y1, here ? White : Rgb(80, 104, 160), here ? Rgb(34, 70, 160) : Rgb(24, 36, 64));
            if (row < AskLetterRows)
            {
                Text(c, x0 + 8, y0 + 2, White, std::string(1, AskRows[row][col]));
            }
            else
            {
                const std::string label = AskActions[col];
                Text(c, x0 + (120 - 10 * static_cast<int>(label.size())) / 2, y0 + 2, White, label);
            }
        }
    }
}

// Four corner marks round a rectangle, as the game's targeting marks
void Brackets(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t colour)
{
    constexpr int len = 7;
    Box(c, x0, y0, x0 + len, y0 + 2, colour);
    Box(c, x0, y0, x0 + 2, y0 + len, colour);
    Box(c, x1 - len, y0, x1, y0 + 2, colour);
    Box(c, x1 - 2, y0, x1, y0 + len, colour);
    Box(c, x0, y1 - 2, x0 + len, y1, colour);
    Box(c, x0, y1 - len, x0 + 2, y1, colour);
    Box(c, x1 - len, y1 - 2, x1, y1, colour);
    Box(c, x1 - 2, y1 - len, x1, y1, colour);
}

// A band of diagonal stripes as steps (the hazard rule)
void Hazard(Ps2Cpu* c, int x0, int y, int x1)
{
    for (int r = 0; r < 4; r++)
    {
        for (int x = x0 - r * 3; x < x1; x += 16)
        {
            const int a = std::max(x, x0), b = std::min(x + 8, x1);
            if (b > a)
            {
                Box(c, a, y + r * 2, b, y + r * 2 + 2, Accent);
            }
        }
    }
}

// Segments in a row, `lit` of `total` filled
void Segments(Ps2Cpu* c, int x, int y, int total, int lit, int w, uint32_t on, uint32_t off)
{
    for (int i = 0; i < total; i++)
    {
        Box(c, x + i * (w + 2), y, x + i * (w + 2) + w, y + 12, i < lit ? on : off);
    }
}

// What a tab is for, shown where a row's description goes while the tab list has the cursor
std::string Blurb(const char* title)
{
    const std::string t = title;
    if (t == "Display") return "The window and the picture";
    if (t == "Audio") return "Volumes, where the sound plays and the jukebox";
    if (t == "Controls") return "How the mouse, keyboard and controller behave";
    if (t == "Keys") return "Every key and button. Choose one and press the new key";
    if (t == "Camera") return "The original cameras, over the shoulder or first person";
    if (t == "Gameplay") return "Language, partners, item slots and saving time";
    if (t == "Comfort") return "Easier to see and hear, and extra information on screen";
    if (t == "Saves") return "Save profiles, backups and your statistics";
    if (t == "Cheats") return "For single play. Online they work only for the host";
    if (t == "Quit") return "Ends this scenario and goes back to the main menu";
    return "";
}

// The picture beside the rows for what they change: a strip of greys for brightness and gamma, a crosshair for the crosshair rows
void Preview(Ps2Cpu* c, int x0, int y0, int x1, int y1, const std::string& label, int place, int maximum)
{
    const std::string name = label;
    auto has = [&](const char* word) { return name.find(word) != std::string::npos; };
    if (has("rightness") || has("amma"))
    {
        const int w = (x1 - x0) / 8;
        for (int i = 0; i < 8; i++)
        {
            const int level = std::clamp(40 + i * 30 + (place - maximum / 2) * 8, 0, 255);
            Box(c, x0 + i * w, y0, x0 + (i + 1) * w, y1, Rgb(level, level, level));
        }
    }
    else if (has("rosshair"))
    {
        const int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        Box(c, cx - 14, cy - 1, cx + 14, cy + 1, White);
        Box(c, cx - 1, cy - 14, cx + 1, cy + 14, White);
    }
    else
    {
        Box(c, x0, y0, x1, y1, Rgb(24, 36, 64));
    }
}
}

// The question an action asks first, with what the action does under it, and Yes and No
void PaintQuestion(Ps2Cpu* c)
{
    using namespace Lay;
    constexpr int left = 110, right = 530, boxTop = 158, bottom = 306;
    const Ps2SettingsRow info = RowOf(g.page, g.asking);
    auto centred = [c](int y, uint32_t colour, const std::string& text) {
        Text(c, (left + right - static_cast<int>(text.size()) * charWidth) / 2, y, colour, text);
    };
    Outline(c, left, boxTop, right, bottom, Accent, Rgb(14, 20, 40));
    centred(boxTop + 16, Green, info.question);
    const std::vector<std::string> lines = Wrap(info.description, (right - left - 40) / charWidth);
    if (lines.size() > 2 && g_cuts != nullptr)
    {
        g_cuts->push_back(info.description);
    }
    for (size_t i = 0; i < lines.size() && i < 2; i++)
    {
        centred(boxTop + 46 + static_cast<int>(i) * 18, White, lines[i]);
    }
    auto button = [c](int x0, Part part, const char* name, bool here) {
        const int x1 = x0 + 120, y0 = bottom - 44, y1 = bottom - 16;
        g_regions.push_back({x0, y0, x1, y1, part, 0, 0});
        Outline(c, x0, y0, x1, y1, here ? Rgb(255, 255, 255) : Rgb(80, 104, 160), here ? Rgb(150, 90, 30) : Pill);
        Text(c, (x0 + x1 - static_cast<int>(std::strlen(name)) * charWidth) / 2, y0 + 5, White, name);
    };
    button(left + 60, Part::Yes, "Yes", g.askingYes);
    button(right - 180, Part::No, "No", !g.askingYes);
}

void PaintFrame(Ps2Cpu* c)
{
    using namespace Lay;
    const int style = StyleNow();
    g_regions.clear();
    if (g.title)
    {
        TitleWindow(c, x0, y0, x1, y1);
    }
    else
    {
        Window(c, x0, y0, x1, y1);
        Call(c, g_layout->drawEdges);
    }
    // The frosted panel: the picture dimmed behind the rows
    Box(c, x0 + 10, 84, x1 - 10, y1 - 8, Rgb(0, 8, 24, 0x30));
    if (AskOpen())
    {
        // A line of text is asked for: the box alone on the frame (the game draws its letters over every box, so the rows are not drawn beneath it)
        AskPaint(c);
        return;
    }
    if (g.asking >= 0)
    {
        PaintQuestion(c); // (alone on the frame, for the same reason)
        return;
    }
    const bool topTabs = style == Dossier;
    const int count = ps2_settings_row_count(g.page);
    const bool single = g.pages == 1; // one page (the Difficulty screen): no tab list
    const int rowsL = topTabs || single ? x0 + 28 : rowsLeft;
    const int panelW = topTabs ? 172 : 0;
    const int rowsR = topTabs ? x1 - 28 - panelW - 10 : rowsRight;
    const int rowTop = topTabs ? 124 : top;
    const int visible = topTabs ? 9 : shown;
    const bool pointer = g.mx >= 0;
    const Region* over = pointer ? At(g.mx, g.my) : nullptr;
    // The tabs
    if (topTabs)
    {
        // (the letters and the room round them get smaller until every tab is inside the frame)
        int letters = 0;
        for (int p = 0; p < g.pages; p++)
        {
            letters += static_cast<int>(std::strlen(ps2_settings_page_title(p)));
        }
        int size = 0x12, pad = 9;
        while (size > 0x0C && letters * size / 2 + g.pages * (2 * pad + 4) > x1 - x0 - 36)
        {
            pad = pad > 4 ? pad - 5 : pad;
            size -= pad > 4 ? 0 : 2;
        }
        int x = x0 + 18;
        for (int p = 0; p < g.pages; p++)
        {
            const std::string name = Upper(ps2_settings_page_title(p));
            const int w = static_cast<int>(name.size()) * size / 2 + 2 * pad;
            g_regions.push_back({x, 86, x + w, 108, Part::Tab, p, 0});
            const bool chosen = p == g.page;
            Outline(c, x, 86, x + w, 108, chosen ? Rgb(255, 255, 255) : Rgb(70, 96, 150),
                    chosen ? (g.onTabs ? Accent : AccentSoft) : (over != nullptr && over->part == Part::Tab && over->index == p ? Rgb(40, 56, 96) : Rgb(14, 22, 44)));
            Text(c, x + pad, 89 + (0x12 - size) / 2, chosen ? White : Dim, name, size);
            x += w + 4;
        }
        Box(c, x0 + 18, 112, x1 - 18, 113, Rgb(70, 96, 150));
    }
    else if (!single)
    {
        // (the tabs squeeze together when there are many: ten of them must still end above the frame's foot)
        const int pitch = std::min(tabPitch, (y1 - 44 - tabTop) / std::max(1, g.pages));
        const int rowHeight = std::min(36, pitch - 2); // each tab's box
        for (int p = 0; p < g.pages; p++)
        {
            const int y = tabTop + p * pitch;
            g_regions.push_back({listLeft - 8, y - 8, listRight, y - 8 + rowHeight, Part::Tab, p, 0});
            const bool chosen = p == g.page;
            if (chosen)
            {
                if (style == Classic)
                {
                    Outline(c, listLeft - 8, y - 8, listRight, y - 8 + rowHeight, Rgb(255, 255, 255), g.onTabs ? Rgb(40, 84, 190) : Rgb(26, 50, 110));
                }
                else
                {
                    Box(c, listLeft - 8, y - 8, listRight, y - 8 + rowHeight, g.onTabs ? Accent : AccentSoft);
                    Box(c, listLeft - 8, y - 8, listLeft - 4, y - 8 + rowHeight, Rgb(255, 230, 120));
                }
            }
            else if (over != nullptr && over->part == Part::Tab && over->index == p)
            {
                Box(c, listLeft - 8, y - 8, listRight, y - 8 + rowHeight, Hover);
            }
            std::string name = Upper(ps2_settings_page_title(p));
            if (style == Tactical)
            {
                Text(c, listLeft - 2, y + 2, chosen ? White : Accent, (p + 1 < 10 ? "0" : "") + std::to_string(p + 1), 0x12);
                Text(c, listLeft + 26, y + 1, chosen ? (g.onTabs ? White : Green) : Dim, name, 0x14);
            }
            else
            {
                Text(c, listLeft + 6, y, chosen ? (g.onTabs ? White : Green) : Dim, name, 0x16);
            }
        }
        Box(c, divider, 84, divider + 2, y1 - 36, Rgb(90, 110, 160));
        if (style == Tactical)
        {
            Hazard(c, rowsLeft, 84, rowsRight);
        }
    }
    // The rows of the chosen tab, as many as fit
    int& first = g.scroll[static_cast<size_t>(g.page)];
    const int row = g.row[static_cast<size_t>(g.page)];
    if (!g.onTabs)
    {
        if (row < first)
        {
            first = row;
        }
        if (row >= first + visible)
        {
            first = row - visible + 1;
        }
    }
    first = std::clamp(first, 0, std::max(0, count - visible));
    const int columns = Columns();
    const int pr = rowsR - 6;
    Ps2SettingsRow chosenInfo = {"", "", "", 0, 0, 0, 0, 0, 0, ""};
    for (int i = 0; i < visible && first + i < count; i++)
    {
        const int r = first + i;
        const Ps2SettingsRow info = RowOf(g.page, r);
        const int y = rowTop + (style == Tactical ? 8 : 0) + i * line;
        const bool here = !g.onTabs && r == row;
        if (here)
        {
            chosenInfo = info;
        }
        if (info.kind == 0)
        {
            Text(c, rowsL, y, HeadingText, Upper(info.label));
            Box(c, rowsL, y + 20, rowsR, y + 21, Rgb(120, 80, 20));
            continue;
        }
        g_regions.push_back({rowsL - 6, y - 3, rowsR, y + 21, Part::Row, r, 0});
        if (here)
        {
            if (style == Classic)
            {
                Outline(c, rowsL - 6, y - 3, rowsR, y + 21, Rgb(255, 255, 255), Rgb(34, 70, 160));
            }
            else if (style == Tactical)
            {
                Box(c, rowsL - 6, y - 3, rowsR, y + 21, Rgb(52, 32, 14));
                Brackets(c, rowsL - 6, y - 3, rowsR, y + 21, Accent);
            }
            else
            {
                Box(c, rowsL - 6, y - 3, rowsR, y + 21, Rgb(26, 52, 100));
                Box(c, rowsL - 6, y - 3, rowsL - 3, y + 21, Accent);
            }
        }
        const uint32_t labelColour = info.enabled == 0 ? Dim : here ? (style == Classic ? White : Green) : White;
        if (info.changed != 0)
        {
            Box(c, rowsL + 1, y + 8, rowsL + 6, y + 13, Accent); // a changed setting: a small orange mark by its name
        }
        if (info.kind == 3)
        {
            // (a binding's label is drawn a size smaller than the others', so the long ones ("Action, check, pick up") fit before the cells)
            const int labelChars = (pr - columns * (cellWidth + 8) - (rowsL + 10)) / 9;
            Text(c, rowsL + 10, y + 1, labelColour, Fit(info.label, labelChars), 0x12);
            for (int col = 0; col < columns; col++)
            {
                const int cx1 = pr - (columns - 1 - col) * (cellWidth + 8), cx0 = cx1 - cellWidth;
                g_regions.push_back({cx0, y - 2, cx1, y + 20, Part::Cell, r, col});
                const bool chosenCell = here && g.column == col;
                const bool waiting = g.capturing && g.capRow == r && g.capCol == col;
                Outline(c, cx0, y - 2, cx1, y + 20, waiting ? Green : chosenCell ? Rgb(255, 255, 255) : Rgb(80, 104, 160),
                        waiting ? Rgb(10, 70, 20) : chosenCell ? Rgb(150, 90, 30) : Rgb(24, 34, 66));
                std::string key = ps2_settings_binding_key(g.page, r, col);
                uint32_t colour = White;
                if (waiting)
                {
                    key = (g.frames / 20) % 2 == 0 ? "Press" : "";
                    colour = Green;
                }
                else if (key.empty())
                {
                    key = "(none)";
                    colour = Dim;
                }
                key = ShortKey(key);
                const int keySize = key.size() <= 7 ? 0x14 : key.size() <= 8 ? 0x12 : 0x10; // a longer name a size smaller, to fit its cell
                key = Fit(key, (cellWidth - 4) / (keySize / 2));
                Text(c, cx0 + (cellWidth - static_cast<int>(key.size()) * (keySize / 2)) / 2, y + (keySize < 0x14 ? 1 : 0), colour, key, keySize);
            }
        }
        else if (info.kind == 2)
        {
            Outline(c, rowsL + 10, y - 2, pr, y + 20, here ? Rgb(255, 255, 255) : Rgb(80, 104, 160), here ? Rgb(150, 90, 30) : Rgb(24, 34, 66));
            const std::string label = Fit(info.label, (pr - rowsL - 24) / charWidth);
            Text(c, rowsL + 10 + (pr - rowsL - 10 - static_cast<int>(label.size()) * charWidth) / 2, y, info.enabled == 0 ? Dim : White, label);
        }
        else if (info.bar != 0)
        {
            const int valueWidth = 6 * charWidth, trackW = style == Tactical ? 126 : 112;
            const int trackRight = pr - valueWidth - 6, trackLeft = trackRight - trackW;
            Text(c, rowsL + 10, y, labelColour, Fit(info.label, (trackLeft - rowsL - 18) / charWidth));
            g_regions.push_back({trackLeft - 4, y - 2, trackRight + 4, y + 20, Part::Bar, r, 0});
            if (style == Tactical)
            {
                const int total = 10, lit = info.maximum > 0 ? (info.place * total + info.maximum / 2) / info.maximum : 0;
                Segments(c, trackLeft, y + 3, total, lit, 10, info.enabled == 0 ? AccentSoft : Accent, Track);
            }
            else
            {
                Box(c, trackLeft, y + 7, trackRight, y + 13, Track);
                const int fill = info.maximum > 0 ? trackW * info.place / info.maximum : 0;
                Box(c, trackLeft, y + 7, trackLeft + fill, y + 13, info.enabled == 0 ? AccentSoft : Accent);
                Box(c, std::clamp(trackLeft + fill - 3, trackLeft, trackRight - 6), y + 3,
                    std::clamp(trackLeft + fill + 3, trackLeft + 6, trackRight), y + 17, White);
            }
            const std::string value = Fit(info.value, 6);
            Text(c, pr - static_cast<int>(value.size()) * charWidth, y, here ? (style == Classic ? White : Green) : White, value);
        }
        else
        {
            std::string value = info.value;
            const bool on = value == "On", off = value == "Off";
            const int pillW = static_cast<int>(value.size()) * charWidth + 34;
            const int px1 = pr, px0 = std::max(rowsL + 150, px1 - pillW);
            value = Fit(value, (px1 - px0 - 34) / charWidth);
            Text(c, rowsL + 10, y, labelColour, Fit(info.label, (px0 - rowsL - 18) / charWidth));
            if (info.enabled != 0)
            {
                g_regions.push_back({px0, y - 2, px0 + 17, y + 20, Part::Arrow, r, -1});
                g_regions.push_back({px1 - 17, y - 2, px1, y + 20, Part::Arrow, r, 1});
                g_regions.push_back({px0 + 17, y - 2, px1 - 17, y + 20, Part::Value, r, 0});
            }
            if (style == Tactical)
            {
                // No box: the value alone, with the arrows when chosen
                if (here && info.enabled != 0)
                {
                    Text(c, px0, y, Accent, "<");
                    Text(c, px1 - 10, y, Accent, ">");
                }
            }
            else
            {
                Outline(c, px0, y - 2, px1, y + 20, here ? Rgb(255, 255, 255) : Rgb(80, 104, 160),
                        here ? (style == Classic ? Rgb(150, 90, 30) : PillHot) : Pill);
                if (here && info.enabled != 0)
                {
                    Text(c, px0 + 4, y, White, "<");
                    Text(c, px1 - 14, y, White, ">");
                }
            }
            const uint32_t colour = info.enabled == 0 ? Dim : on ? OnText : off ? Dim : here ? (style == Classic ? White : Green) : White;
            Text(c, px0 + (px1 - px0 - static_cast<int>(value.size()) * charWidth) / 2, y, colour, value);
        }
    }
    if (count > visible)
    {
        const int track = visible * line, thumb = std::max(12, track * visible / count), at = (track - thumb) * first / (count - visible);
        g_regions.push_back({rowsR + 6, rowTop, rowsR + 16, rowTop + track, Part::Track, 0, 0});
        Box(c, rowsR + 8, rowTop, rowsR + 11, rowTop + track, Track);
        Box(c, rowsR + 8, rowTop + at, rowsR + 11, rowTop + at + thumb, Accent);
    }
    // What the chosen row is: under the rows, or in the panel beside them
    std::string text = chosenInfo.description;
    if (topTabs)
    {
        const int px0 = x1 - 28 - panelW, px1 = x1 - 28;
        Outline(c, px0, 118, px1, 352, Rgb(70, 96, 150), Rgb(10, 20, 44));
        Text(c, px0 + 8, 124, HeadingText, "INFO", 0x12);
        Box(c, px0 + 8, 142, px1 - 8, 143, Rgb(120, 80, 20));
        if (g.onTabs)
        {
            const std::vector<std::string> lines = Wrap(Blurb(ps2_settings_page_title(g.page)), (panelW - 16) / charWidth);
            for (size_t i = 0; i < lines.size() && i < 8; i++)
            {
                Text(c, px0 + 8, 150 + static_cast<int>(i) * 17, Dim, lines[i]);
            }
        }
        if (!g.onTabs && chosenInfo.kind != 0)
        {
            Preview(c, px0 + 8, 150, px1 - 8, 186, chosenInfo.label, chosenInfo.place, chosenInfo.maximum);
            const std::vector<std::string> lines = Wrap(text, (panelW - 16) / charWidth);
            if (lines.size() > 8 && g_cuts != nullptr)
            {
                g_cuts->push_back(text);
            }
            for (size_t i = 0; i < lines.size() && i < 8; i++)
            {
                Text(c, px0 + 8, 194 + static_cast<int>(i) * 17, Dim, lines[i]);
            }
        }
    }
    else
    {
        text = g.onTabs ? Blurb(ps2_settings_page_title(g.page)) : text;
        const std::vector<std::string> lines = Wrap(text, (rowsR - rowsL) / charWidth);
        if (lines.size() > 2 && g_cuts != nullptr)
        {
            g_cuts->push_back(text);
        }
        for (size_t i = 0; i < lines.size() && i < 2; i++)
        {
            Text(c, rowsL, 360 + static_cast<int>(i) * 17, Dim, lines[i]);
        }
    }
    Box(c, rowsL, 394, rowsR, 395, Rgb(80, 100, 150));
    // The key (or, with a controller's prompts, the button) that clears a cell or resets a setting
    char clearKey[32] = "Del";
    if (ps2_prompt_style() != 0)
    {
        ps2_control_name("square", ps2_prompt_style(), clearKey, sizeof(clearKey));
    }
    const std::string clear = clearKey;
    std::string hint = g.overlay ? (g.capturing ? "Press a key   Esc: cancel" : "Left/Right: change  Back: return")
                       : g.onTabs ? "Up/Down: tab  Right: open"
                       : g.capturing ? "Press a key   Esc: cancel"
                       : chosenInfo.kind == 3 ? "Left/Right: cell  Enter  " + clear
                       : g.overlay ? "Left/Right: change  START: play" : chosenInfo.kind == 2 ? "Enter: choose  Back: tabs"
                       : chosenInfo.changed != 0 ? "< >: change  " + clear + ": reset"
                                              : "Left/Right: change  Back: tabs";
    Text(c, rowsL, 399, Dim, Fit(hint, (rowsR - rowsL - (g.overlay ? 210 : 70)) / charWidth));
    g_regions.push_back({rowsR - 62, 397, rowsR, 417, Part::Back, 0, 0});
    Outline(c, rowsR - 62, 397, rowsR, 417, Rgb(80, 104, 160), Pill);
    Text(c, rowsR - 51, 399, White, "BACK");
    if (g.overlay)
    {
        // The Custom screen can start the scenario with its settings
        g_regions.push_back({rowsR - 62 - 126, 397, rowsR - 68, 417, Part::Start, 0, 0});
        Outline(c, rowsR - 62 - 126, 397, rowsR - 68, 417, Rgb(255, 255, 255), Rgb(150, 90, 30));
        // (the key bound to START: S is the menus' Down, so it cannot also start the scenario)
        char key[32] = "";
        if (ps2_prompt_style() == 0)
        {
            ps2_control_name("start", 0, key, sizeof(key));
        }
        Text(c, rowsR - 62 - 120, 399, White, key[0] != 0 ? Fit(std::string("START [") + key + "]", 11) : "START");
    }
    if (std::getenv("BH_NATIVE_GLYPHS") != nullptr && g.frames % 120 == 0)
    {
        std::fprintf(stderr, "[native] glyphs %u of %u (style %d)\n", rd32(g_layout->fontList + 0x64), rd32(g_layout->fontList + 0x60), style);
    }
}

// $BH_POINTER_LOG, for tools/input_audit.py: the places the pointer can act on (each at a change of them), and where the cursor is
// (at each change), as the pointer's finders log the game's own menus
const char* PartName(Part part)
{
    static const char* const Names[] = {"tab", "row", "arrow", "value", "bar", "cell", "back", "track", "yes", "no", "start", "askkey"};
    return Names[static_cast<int>(part)];
}

uint32_t g_lastShape = 0; // what LogScreen logged last (cleared when the screen closes, so that a screen opened again is logged again)
std::string g_lastLine;

void LogScreen()
{
    static const bool on = std::getenv("BH_POINTER_LOG") != nullptr;
    if (!on)
    {
        return;
    }
    uint32_t hash = 2166136261u;
    auto mix = [&hash](uint32_t v) { hash = (hash ^ v) * 16777619u; };
    mix(static_cast<uint32_t>(g.page));
    mix(g.title ? 1u : 0u);
    mix(g.overlay ? 1u : 0u);
    for (const Region& r : g_regions)
    {
        for (int v : {r.x0, r.y0, r.x1, r.y1, static_cast<int>(r.part), r.index, r.column})
        {
            mix(static_cast<uint32_t>(v));
        }
    }
    if (hash != g_lastShape)
    {
        g_lastShape = hash;
        Ps2::Log("pointer: native %s (%d regions)", AskOpen() ? "name entry" : g.overlay ? "custom settings" : g.title ? "title settings" : "settings",
                 static_cast<int>(g_regions.size()));
        for (const Region& r : g_regions)
        {
            // (the kind of the row a part belongs to, as ps2_settings_row says it: 1 a value, 2 an action, 3 a key binding)
            const bool ofRow = r.part == Part::Row || r.part == Part::Arrow || r.part == Part::Value || r.part == Part::Bar || r.part == Part::Cell;
            Ps2::Log("  region %d,%d-%d,%d %s %d %d kind %d", r.x0, r.y0, r.x1, r.y1, PartName(r.part), r.index, r.column,
                     ofRow ? RowOf(g.page, r.index).kind : -1);
        }
    }
    // Where the cursor is: the tab, or the row and its cell, what the row says, how far the list is scrolled
    char line[256];
    if (AskOpen())
    {
        std::snprintf(line, sizeof(line), "ask row %d col %d text '%s'", g_ask.row, g_ask.col, g_ask.text.c_str());
    }
    else
    {
        const int row = g.row[static_cast<size_t>(g.page)];
        const Ps2SettingsRow info = RowOf(g.page, row);
        std::snprintf(line, sizeof(line), "page %d %s %d col %d scroll %d capture %d quit %d '%s' = '%s'", g.page,
                      g.onTabs ? "tab, row" : "row", row, g.column, g.scroll[static_cast<size_t>(g.page)], g.capturing ? 1 : 0, g.asking >= 0 ? 1 : 0,
                      info.label != nullptr ? info.label : "", info.value != nullptr ? info.value : "");
    }
    if (g_lastLine != line)
    {
        g_lastLine = line;
        Ps2::Log("native: %s", line);
    }
}

// $BH_POINTER_LOG: the screen was closed (the audit tool reads the last of the places' and this line to know whether a native screen is up)
void LogClosed()
{
    static const bool on = std::getenv("BH_POINTER_LOG") != nullptr;
    static bool wasOpen = false;
    if (on && wasOpen && !g.open)
    {
        Ps2::Log("native: closed");
        g_lastShape = 0;
        g_lastLine.clear();
    }
    wasOpen = g.open;
}

void Paint(Ps2Cpu* c)
{
    PaintFrame(c);
    LogScreen();
}

void Draw(Ps2Cpu* c, Ps2Function original)
{
    g_cpu = c;
    if (g_layout == nullptr || !g.open)
    {
        original(c);
        return;
    }
    Paint(c);
}

void UseTitle(const TitleLayout& layout) { g_title = &layout; }

void TitleTick(Ps2Cpu* c, Ps2Function original)
{
    g_cpu = c;
    static const bool off = std::getenv("BH_NATIVE_SETTINGS_OFF") != nullptr;
    const uint32_t state = g_title != nullptr && !off ? (rd32(g_title->stateWord) & 0x1FFFFFFFu) : 0;
    // The list is ours only while it is choosing (its step 3); before and after, the title's own steps run. Its opening steps (1 and 2)
    // only count frames while the old Options list fades in and draws itself, which showed for a moment before ours: they are
    // skipped, the list goes to step 3 at once and ours is painted from that frame
    const bool opening = state != 0 && state < 0x1FFFFF0u && (rd8(state + 1) == 1 || rd8(state + 1) == 2);
    if (opening)
    {
        wr8(state + 1, 3);
        if (!g.open || !g.title)
        {
            Begin(true);
        }
        Paint(c);
        return;
    }
    if (state == 0 || state >= 0x1FFFFF0u || rd8(state + 1) != 3)
    {
        if (g.open && g.title)
        {
            g.open = false;
        }
        original(c);
        return;
    }
    if (!g.open || !g.title)
    {
        Begin(true);
    }
    Step(c);
    if (g.open)
    {
        Paint(c);
    }
}

void TitleDraw(Ps2Cpu* c, Ps2Function original)
{
    if (g.open && g.title)
    {
        return; // the list's own rows: ours are up
    }
    original(c);
}

// --- the difficulty select, made the Difficulty screen -------------------------------------------------------------------------

namespace
{
const SelectLayout* g_select = nullptr;
bool g_captured = false;   // the pad is ours while the difficulty select is up
bool g_handled = false;    // this visit to the select has been given the Difficulty screen (and answered)
bool g_startNow = false;   // the screen was left with START: the game gets the level's difficulty and a circle
bool g_backNow = false;    // the screen was left with Back: the game gets a cross
bool g_upNow = false;      // Up from the game's last row: its cursor moves up once the key is let go (see SelectFrame)
int g_wait = 0;              // frames spent waiting for the choosing key to be let go

// Whether the difficulty select is up (its screen byte is 11), and the title state's address
bool DifficultyActive(uint32_t& title)
{
    if (g_select == nullptr || g_layout == nullptr || !Pointer::OverlayLoaded(g_select->overlay) || std::getenv("BH_NATIVE_NO_DIFFICULTY") != nullptr)
    {
        return false; // (the variable leaves the game's own difficulty box, to look at it)
    }
    const uint32_t state = rd32(g_select->stateWord) & 0x1FFFFFFFu;
    title = rd32(g_select->titleWord) & 0x1FFFFFFFu;
    return state != 0 && state < 0x1FFFFF0u && title != 0 && title < 0x1FFFFF0u && rd8(state + g_select->screen) == 11;
}

void ReleasePad()
{
    if (g_captured)
    {
        ps2_capture_pad(0);
        g_captured = false;
    }
}
}

// The game's own difficulty box lists Easy, Normal, Hard and Very Hard (the last two shown once unlocked: the count at the title's
// byte 0xF); Custom is a fifth box under them, ours, reached by Down from the last (the game's own cursor is then parked: its step
// byte is set to one no step has) or by a click on it
namespace
{
constexpr int CustomLeft = 62, CustomRight = 307, CustomTop = 178 + 4 * 48, CustomBottom = CustomTop + 28;
// (the select's step byte is the one after its screen byte, wherever the game keeps that: File 2's block starts four bytes later)
constexpr int TitleCursor = 0x0E, TitleCount = 0x0F;
constexpr uint8_t WaitingStep = 5;
// The game's step while the cursor is on Custom (and while its page is up): one no step has, so the game marks none of its boxes and takes no
// input of its own. It draws none of its words then either, so the four are kept from the last frame it drew them and drawn here
constexpr uint8_t ParkedStep = 0x7F;
constexpr uint8_t LastRow = 3;
bool g_customCursor = false;  // the cursor is on the Custom box
bool g_openCustom = false;    // a click asked for the Custom settings
int g_firing = 0;             // frames the game is left alone after a press was handed to it

// The cursor on Custom: the game's own cursor kept on its last row, its step parked
void ParkOnCustom(uint32_t title, uint32_t state)
{
    g_customCursor = true;
    wr8(title + TitleCursor, LastRow);
    wr8(state + g_select->screen + 1, ParkedStep);
}

// The cursor off Custom, back on the game's last row, which takes input again
void LeaveCustom(uint32_t title, uint32_t state)
{
    g_customCursor = false;
    wr8(title + TitleCursor, LastRow);
    wr8(state + g_select->screen + 1, WaitingStep);
}

// The words of the game's four boxes (its strings drawn inside them, from the last frame it drew them: the language's own), and where
struct KeptWord
{
    std::string text;
    int x, y;
};
std::vector<KeptWord> g_words;

void KeepWords()
{
    const TextMap::Drawn* drawn;
    const int count = TextMap::Last(drawn);
    std::vector<KeptWord> found;
    for (int n = 0; n < count; n++)
    {
        const Pointer::Rect& at = drawn[n].place;
        if (at.x0 < CustomLeft || at.x0 > CustomRight || at.y0 < CustomTop - 4 * 48 - 12 || at.y0 > CustomTop - 12)
        {
            continue;
        }
        // (each word is drawn twice, a shadow two pixels right and down first: the one nearer the corner is the word)
        auto same = std::find_if(found.begin(), found.end(), [&](const KeptWord& w) { return w.text == drawn[n].bytes; });
        if (same == found.end())
        {
            found.push_back({drawn[n].bytes, static_cast<int>(at.x0), static_cast<int>(at.y0)});
        }
        else if (at.y0 < same->y)
        {
            *same = {drawn[n].bytes, static_cast<int>(at.x0), static_cast<int>(at.y0)};
        }
    }
    if (!found.empty())
    {
        g_words = found;
    }
}

bool OverCustom(float x, float y) { return x >= CustomLeft && x < CustomRight && y >= CustomTop && y < CustomBottom; }

// The pointer over the difficulty select (x, y in the picture): over the Custom box the cursor goes to it, as Down from the game's last row
// puts it (that row's, the pad ours, the game's step parked); anywhere else a cursor that was on Custom goes back to the game's last
// row first, so the game's own cursor and confirm work again for the target under the pointer
bool CustomHover(float x, float y)
{
    uint32_t title = 0;
    if (!DifficultyActive(title) || g.open)
    {
        return false;
    }
    const bool over = OverCustom(x, y);
    const uint32_t state = rd32(g_select->stateWord) & 0x1FFFFFFFu;
    if (over && !g_customCursor)
    {
        ParkOnCustom(title, state);
        if (!g_captured)
        {
            ps2_capture_pad(1);
            g_captured = true;
            g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
            g.heldFrames = 0;
        }
    }
    else if (!over && g_customCursor)
    {
        LeaveCustom(title, state);
    }
    return over;
}

bool CustomClick(float x, float y)
{
    if (!CustomHover(x, y))
    {
        return false;
    }
    g_openCustom = true;
    return true;
}

// $BH_POINTER_LOG, for tools/input_audit.py: the Custom box's place, and whether the cursor is on it, at each change
void LogCustomBox()
{
    static const bool on = std::getenv("BH_POINTER_LOG") != nullptr;
    static int last = -1;
    const int now = g_customCursor ? 1 : 0;
    if (on && now != last)
    {
        Ps2::Log("native: difficulty custom %d box %d,%d-%d,%d", now, CustomLeft, CustomTop, CustomRight, CustomBottom);
    }
    last = now;
}

void DrawCustomBox(Ps2Cpu* c)
{
    if (g_customCursor)
    {
        Box(c, CustomLeft - 1, CustomTop - 1, CustomRight + 1, CustomBottom + 1, White);
        Box(c, CustomLeft + 1, CustomTop + 1, CustomRight - 1, CustomBottom - 1, Rgb(20, 14, 10));
        Box(c, CustomLeft + 2, CustomTop + 2, CustomRight - 2, CustomTop + 14, Rgb(132, 86, 40));
        Box(c, CustomLeft + 2, CustomTop + 14, CustomRight - 2, CustomBottom - 2, Rgb(92, 58, 26));
        for (const KeptWord& word : g_words)
        {
            Text(c, word.x, word.y, White, word.text, 0x18);
        }
    }
    else
    {
        Box(c, CustomLeft, CustomTop, CustomRight, CustomBottom, Rgb(86, 104, 205));
        Box(c, CustomLeft + 1, CustomTop + 1, CustomRight - 1, CustomBottom - 1, Rgb(14, 22, 70));
        KeepWords();
    }
    Text(c, (CustomLeft + CustomRight) / 2 - 30, CustomTop + 6, White, "CUSTOM", 0x14);
}

// The Custom settings screen up over the difficulty box
void OpenCustom(Ps2Cpu* c)
{
    ps2_capture_pad(1);
    g_captured = true;
    Begin(true, true);
    g.open = true;
    Play(c, g_layout->soundChoose);
}
}

void UseSelect(const SelectLayout& layout)
{
    g_select = &layout;
    Pointer::SetClickHook(CustomClick);
    Pointer::SetHoverHook(CustomHover);
}

// The settings model written as text for tools/ui_preview (BH_DUMP_SETTINGS=FILE: written at the first frame, then the game ends): each context
// (title, play, rules) with its pages and rows, one tab-separated line a row
void DumpSettings(const char* path)
{
    std::FILE* out = std::fopen(path, "w");
    if (out == nullptr)
    {
        std::fprintf(stderr, "[native] cannot write %s\n", path);
        return;
    }
    auto clean = [](const char* text) {
        std::string t = text != nullptr ? text : "";
        for (char& ch : t)
        {
            if (ch == '\t' || ch == '\n' || ch == '\r')
            {
                ch = ' ';
            }
        }
        return t;
    };
    struct Context
    {
        const char* name;
        int (*open)();
    };
    const Context contexts[] = {{"title", ps2_settings_open_title}, {"play", ps2_settings_open}, {"rules", ps2_settings_open_rules}};
    for (const Context& context : contexts)
    {
        std::fprintf(out, "CONTEXT\t%s\n", context.name);
        const int pages = context.open();
        for (int p = 0; p < pages; p++)
        {
            std::fprintf(out, "PAGE\t%s\n", clean(ps2_settings_page_title(p)).c_str());
            const int rows = ps2_settings_row_count(p);
            for (int r = 0; r < rows; r++)
            {
                Ps2SettingsRow row;
                if (!ps2_settings_row(p, r, &row))
                {
                    continue;
                }
                std::fprintf(out, "ROW\t%d\t%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%s", row.kind, clean(row.label).c_str(), clean(row.value).c_str(),
                             clean(row.description).c_str(), row.place, row.maximum, row.bar, row.enabled, row.changed, clean(row.question).c_str());
                if (row.kind == 3)
                {
                    std::string cells;
                    for (int col = 0; col < ps2_settings_binding_columns(); col++)
                    {
                        cells += (col > 0 ? "|" : "") + clean(ps2_settings_binding_key(p, r, col));
                    }
                    std::fprintf(out, "\t%s\t%s", cells.c_str(), clean(ps2_settings_binding_pad(p, r)).c_str());
                }
                std::fprintf(out, "\n");
            }
        }
    }
    std::fclose(out);
}

void SelectFrame(Ps2Cpu* c)
{
    g_cpu = c;
    // SELECT, the pause's own key, ends the pause in the game's code (its task goes, its state byte stays set), and Tick no longer runs: the
    // screen is over then, and the game's keys are play's again
    if (g_layout != nullptr && g.open && !g.title && !g.overlay && !PauseUp())
    {
        g.open = false;
    }
    LogClosed();
    if (g_layout != nullptr && std::getenv("BH_FONT_SHEET") != nullptr)
    {
        DrawFontSheet(c);
        return;
    }
    static bool dumped = false;
    if (!dumped)
    {
        dumped = true;
        if (const char* path = std::getenv("BH_DUMP_SETTINGS"))
        {
            DumpSettings(path);
            std::fprintf(stderr, "[native] settings written to %s (mod rows %d of %d)\n", path, ModSettings::Count(), ModSettings::Capacity());
            std::_Exit(0);
        }
    }
    uint32_t title = 0;
    const bool active = DifficultyActive(title);
    g_inSelect = active;
    // The Custom level lasts from START through the scenario played, and ends when the title's code is loaded again (the game
    // is back at its menus: a new game goes through this screen again, a loaded one does not carry the numbers)
    static bool menusLoaded = false;
    const bool loaded = g_select != nullptr && Pointer::OverlayLoaded(g_select->overlay);
    if (loaded && !menusLoaded)
    {
        Rules::SetCustomActive(false);
        Mods::SetOriginal(false);
    }
    menusLoaded = loaded;
    if (!active)
    {
        if (g.open && g.overlay)
        {
            g.open = false; // the select went away under it
            g.overlay = false;
        }
        ReleasePad();
        g_handled = false;
        g_startNow = g_backNow = g_upNow = g_customCursor = g_openCustom = false;
        return;
    }
    const uint32_t state = rd32(g_select->stateWord) & 0x1FFFFFFFu;
    if (g.open && g.overlay)
    {
        g.frames++;
        Step(c);
        if (g.open)
        {
            Paint(c);
            return;
        }
        // The settings screen closed: START plays Custom (Normal underneath), Back returns to the box
        if (g.start)
        {
            g.start = false;
            Rules::SetCustomActive(true);
            Mods::SetOriginal(Mods::ClassicChosen()); // (the page's Classic (PS2) row: this scenario is the untouched game)
            wr8(title + TitleCursor, 1);
            wr8(state + g_select->screen + 1, WaitingStep);
            g_customCursor = false;
            g_startNow = true;
        }
        else
        {
            g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
            g.heldFrames = 0;
        }
    }
    if ((g_startNow || g_backNow || g_upNow) && g_wait < 90 && (static_cast<uint32_t>(ps2_read_pad()) & (g_upNow ? 0xF0u : 0xF008u)) != 0)
    {
        // The key or button that chose is still down: the game's pad stays ours until it is let go, or its press would not be a new one
        // (and, for Up, would move the game's own cursor a second row)
        g_wait++;
        return;
    }
    g_wait = 0;
    if (g_upNow)
    {
        g_upNow = false;
        wr8(title + TitleCursor, 2);
        ReleasePad();
        g_firing = 6;
        return;
    }
    if (g_startNow)
    {
        // The game confirms its own cursor row (Normal), as its own row would
        g_startNow = false;
        ReleasePad();
        g_firing = 40;
        ps2_press_buttons(1u << 13, 0.12);
        return;
    }
    if (g_backNow)
    {
        g_backNow = false;
        ReleasePad();
        g_firing = 40;
        ps2_press_buttons(1u << 14, 0.12);
        return;
    }
    if (!g_handled)
    {
        g_handled = true;
        g_customCursor = false;
        Rules::SetCustomActive(false);
        Mods::SetOriginal(false);
    }
    // Hard and Very Hard are the game's own levels: shown from the start
    if (rd8(state + g_select->screen + 1) >= 1 && rd8(title + TitleCount) >= 2 && rd8(title + TitleCount) < 4)
    {
        wr8(title + TitleCount, 4);
    }
    // The pad is ours while the cursor is on the game's last row or on Custom (a captured pad is read raw), so Down can go on to Custom;
    // the game gets what it should have had (a circle, a cross) one press later, and Up moves its cursor for it
    const uint8_t step = rd8(state + g_select->screen + 1);
    const bool onLast = step == WaitingStep && rd8(title + TitleCursor) == 3;
    const uint16_t navNow = rd16(state + g_select->screen + 8), pressedNow = rd16(state + g_select->screen + 6);
    if (std::getenv("BH_NATIVE_DIFF_LOG") != nullptr && (++g.frames % 20 == 0 || navNow != 0 || pressedNow != 0 || (ps2_read_pad() & 0xF0F0) != 0))
    {
        std::fprintf(stderr, "[native] difficulty: step %u cursor %u count %u captured %d custom %d pad %04x nav %04x pressed %04x\n", step,
                     rd8(title + TitleCursor), rd8(title + TitleCount), g_captured ? 1 : 0, g_customCursor ? 1 : 0,
                     static_cast<unsigned>(ps2_read_pad()) & 0xFFFFu, navNow, pressedNow);
    }
    if (g_firing > 0)
    {
        g_firing--;
    }
    else if (!g_captured && onLast)
    {
        ps2_capture_pad(1);
        g_captured = true;
        g.heldBefore = static_cast<uint32_t>(ps2_read_pad());
        g.heldFrames = 0;
    }
    else if (g_captured && !g_customCursor && !onLast && !g_startNow && !g_backNow)
    {
        ReleasePad(); // the cursor left the last row (the pointer moved it)
    }
    if (g_captured && !g.open && !g_startNow && !g_backNow)
    {
        uint32_t buttons = 0;
        bool confirm = false;
        RawButtons(buttons, confirm);
        g.start = false;
        if (!g_customCursor)
        {
            if (buttons & Down)
            {
                ParkOnCustom(title, state);
                Play(c, g_layout->soundMove);
            }
            else if (buttons & Up)
            {
                g_upNow = true;
                Play(c, g_layout->soundMove);
            }
            else if (confirm)
            {
                g_startNow = true;
            }
            else if (buttons & Back)
            {
                g_backNow = true;
            }
        }
        else if (buttons & Up)
        {
            LeaveCustom(title, state);
            Play(c, g_layout->soundMove);
        }
        else if (confirm)
        {
            g_openCustom = true;
        }
        else if (buttons & Back)
        {
            LeaveCustom(title, state);
            g_backNow = true;
        }
    }
    if (g_openCustom)
    {
        g_openCustom = false;
        ParkOnCustom(title, state);
        OpenCustom(c);
        return;
    }
    DrawCustomBox(c);
    LogCustomBox();
}

void RecordDrawing(std::vector<DrawOp>* out) { g_record = out; }
void RecordCuts(std::vector<std::string>* out) { g_cuts = out; }

void PreviewScreen(int which, int page, int row, int scroll, int mouseX, int mouseY, bool asking)
{
    static Ps2Cpu cpu{};
    g_cpu = &cpu;
    Begin(which != 0, which == 2);
    g.page = std::clamp(page, 0, std::max(0, g.pages - 1));
    g.onTabs = row < 0;
    if (row >= 0)
    {
        g.row[static_cast<size_t>(g.page)] = row;
    }
    g.scroll[static_cast<size_t>(g.page)] = scroll;
    g.asking = asking ? row : -1;
    g.mx = mouseX;
    g.my = mouseY;
    Paint(&cpu);
}

void DrawBox(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    if (g_layout != nullptr)
    {
        g_cpu = c;
        Box(c, x0, y0, x1, y1, rgba);
    }
}

void DrawText(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size)
{
    if (g_layout != nullptr)
    {
        g_cpu = c;
        Text(c, x, y, rgba, text, size);
    }
}

void PlaySound(Ps2Cpu* c, MenuSound sound)
{
    if (g_layout != nullptr && g_title != nullptr)
    {
        Call(c, g_title->sound, sound == MenuSound::Move ? 2u : sound == MenuSound::Back ? 1u : 4u);
    }
}

void DifficultyStep(Ps2Cpu* c, Ps2Function original)
{
    if (g.open && g.overlay)
    {
        return; // ours is up: nothing of the game's own difficulty screen runs or is drawn
    }
    original(c);
}

bool Typing() { return g_ask.open; }

void AskText(const std::string& title, const std::string& initial, size_t max, std::string (*accept)(const std::string&))
{
    g_ask = AskState{};
    g_ask.open = true;
    g_ask.title = title;
    g_ask.text = initial;
    g_ask.max = max;
    g_ask.accept = accept;
    g_ask.heldBefore = static_cast<uint32_t>(ps2_read_pad());
    g_ask.row = AskLetterRows;
    g_ask.col = 1;
}
}
