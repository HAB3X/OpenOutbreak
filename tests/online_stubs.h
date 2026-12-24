// The game's side stood in for, for the Online screens' tests (tests/native_online_test.cpp, tests/native_online_audit_test.cpp): drawing recorded,
// pad, keys and mouse scripted. Header only: each test is one program
#pragma once

#include "hud.h"
#include "mod_settings.h"
#include "native_online.h"
#include "native_settings.h"
#include "online_client.h"
#include "online_preview.h"
#include "online_server.h"
#include "online_session.h"
#include "rules.h"
#include "typing.h"

#include "ps2/runtime.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <set>
#include <string>
#include <thread>
#include <vector>

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// --- the game's side, stood in for -------------------------------------------------------------------------------------------

namespace ModSettings
{
namespace
{
std::vector<int> g_values;
std::vector<Row> g_rows;
}
int Add(const Row& row)
{
    g_rows.push_back(row);
    g_values.push_back(row.initial);
    return static_cast<int>(g_rows.size()) - 1;
}
int AddKept(const Row& row) { return Add(row); }
int Choice(int index) { return g_values[static_cast<size_t>(index)]; }
int Stored(int index) { return Choice(index); }
void Put(int index, int choice) { g_values[static_cast<size_t>(index)] = choice; }
int Initial(int index) { return g_rows[static_cast<size_t>(index)].initial; }
int ChoiceCount(int index)
{
    int n = 0;
    while (g_rows[static_cast<size_t>(index)].choices[n] != nullptr)
    {
        n++;
    }
    return n;
}
}

// (the game side of a new scenario: the scaled enemies forgotten, src/rules_hooks.cpp)
namespace Rules
{
void NewScenario() {}
}

struct Drawn
{
    int x, y;
    std::string text;
    int size;
    uint32_t rgba;
};
static std::vector<Drawn> g_text;
static int g_boxes = 0;
struct DrawnBox
{
    int x0, y0, x1, y1;
    uint32_t rgba;
};
static std::vector<DrawnBox> g_boxList;
static int g_sounds = 0;
static bool g_claimed = false;
static std::string g_dns;
static int g_cancelCalls = 0;
static uint32_t g_cancelAddress = 0;

namespace Hud
{
void Box(Ps2Cpu*, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    g_boxes++;
    g_boxList.push_back({x0, y0, x1, y1, rgba});
}
void Text(Ps2Cpu*, int x, int y, uint32_t rgba, const std::string& text, int size) { g_text.push_back({x, y, text, size, rgba}); }
}
namespace NativeSettings
{
void PlaySound(Ps2Cpu*, MenuSound) { g_sounds++; }
}
namespace Typing
{
void Claim(bool on) { g_claimed = on; }
}

static uint32_t g_pad = 0;
static std::deque<int> g_keys;
static std::string g_typed;
static std::deque<std::pair<float, float>> g_moves, g_clicks;
static std::deque<std::pair<int, std::pair<float, float>>> g_events;
static bool g_padCaptured = false;
static bool g_held = false;

extern "C"
{
int ps2_read_pad(void) { return static_cast<int>(g_pad); }
void ps2_capture_pad(int on) { g_padCaptured = on != 0; }
int ps2_take_key(int* key)
{
    if (g_keys.empty()) return 0;
    *key = g_keys.front();
    g_keys.pop_front();
    return 1;
}
int ps2_take_typed(char* out, int max)
{
    const int n = std::min(max, static_cast<int>(g_typed.size()));
    for (int i = 0; i < n; i++) out[i] = g_typed[static_cast<size_t>(i)];
    g_typed.erase(0, static_cast<size_t>(n));
    return n;
}
int ps2_mouse_moved(float* x, float* y)
{
    if (g_moves.empty()) return 0;
    *x = g_moves.back().first;
    *y = g_moves.back().second;
    g_moves.clear();
    return 1;
}
int ps2_take_click(float* x, float* y)
{
    if (g_clicks.empty()) return 0;
    *x = g_clicks.front().first;
    *y = g_clicks.front().second;
    g_clicks.pop_front();
    return 1;
}
int ps2_mouse_left_held(void) { return g_held ? 1 : 0; }
int ps2_online_preview(void) { return 0; }
int ps2_take_mouse_event(int* kind, float* x, float* y)
{
    if (g_events.empty()) return 0;
    *kind = g_events.front().first;
    *x = g_events.front().second.first;
    *y = g_events.front().second.second;
    g_events.pop_front();
    return 1;
}
void ps2_network_set_dns(const char* address) { g_dns = address; }
static std::string g_clipboard;
void ps2_set_clipboard(const char* text) { g_clipboard = text; }
void ps2_call(Ps2Cpu*, u32 address)
{
    g_cancelCalls++;
    g_cancelAddress = address;
}
}

// --- driving the screen ------------------------------------------------------------------------------------------------------

static Ps2Cpu g_cpu;
static int g_originalCalls = 0;
static void Original(Ps2Cpu*) { g_originalCalls++; }

// The pad buttons, PS2 bits
constexpr uint32_t Up = 1u << 4, Right = 1u << 5, Down = 1u << 6, Left = 1u << 7, Circle = 1u << 13, Cross = 1u << 14;

// No text runs off its line: every line starts on the picture and ends inside the innermost box it starts in (a row, a button, a plate, a window), above
// the bottom bar's text line. This is the one-line rule: a text longer than its box is a failure, never wrapped. Checked on every frame drawn
static std::set<std::string> g_reportedLong;
static void CheckFits()
{
    for (const Drawn& d : g_text)
    {
        const int width = NativeOnline::TextWidth(d.text, d.size);
        int limit = 624;
        int smallest = 640 * 448;
        for (const DrawnBox& b : g_boxList)
        {
            const int area = (b.x1 - b.x0) * (b.y1 - b.y0);
            if (b.x1 - b.x0 >= 20 && b.y1 - b.y0 >= 10 && b.x1 - b.x0 < 640 && b.x0 <= d.x + 1 && d.x + 1 < b.x1 && b.y0 <= d.y + 4 && d.y + 4 < b.y1 && area < smallest)
            {
                smallest = area;
                limit = b.x1 - 3;
            }
        }
        if (d.x < 16 || d.x + width > limit || d.y < 8 || d.y > 420)
        {
            if (g_reportedLong.insert(d.text).second)
            {
                std::printf("  does not fit its line (%d wide at %d, ends by %d): (%d,%d) size %x \"%s\"\n", width, d.x, limit, d.x, d.y, d.size, d.text.c_str());
                g_failures++;
            }
        }
    }
}

static void Frame()
{
    g_text.clear();
    g_boxList.clear();
    NativeOnline::NetworkRow(&g_cpu, Original);
    CheckFits();
}

// A button pressed and let go, a frame each
static void Tap(uint32_t button)
{
    g_pad = button;
    Frame();
    g_pad = 0;
    Frame();
}

static void Frames(int n)
{
    for (int i = 0; i < n; i++)
    {
        Frame();
    }
}

// With $ONLINE_TEST_PICS set, the frame as a list of boxes and text (tools/online_preview.py draws it): a preview of the layout, in a stand-in font
static void Picture(const char* name)
{
    const char* dir = std::getenv("ONLINE_TEST_PICS");
    if (dir == nullptr)
    {
        return;
    }
    FILE* out = std::fopen((std::string(dir) + "/" + name + ".txt").c_str(), "w");
    if (out == nullptr)
    {
        return;
    }
    for (const DrawnBox& b : g_boxList)
    {
        std::fprintf(out, "B %d %d %d %d %u\n", b.x0, b.y0, b.x1, b.y1, b.rgba);
    }
    for (const Drawn& d : g_text)
    {
        std::fprintf(out, "T %d %d %d %u %s\n", d.x, d.y, d.size, d.rgba, d.text.c_str());
    }
    std::fclose(out);
}

static bool Has(const std::string& text)
{
    for (const Drawn& d : g_text)
    {
        if (d.text.find(text) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// Frames until the text is on the picture (the servers answer from other threads), up to a few seconds
static void Dump()
{
    for (const Drawn& d : g_text)
    {
        std::printf("    (%3d,%3d) %s\n", d.x, d.y, d.text.c_str());
    }
}

static bool WaitFor(const std::string& text, int milliseconds = 4000)
{
    for (int i = 0; i < milliseconds / 20; i++)
    {
        Frame();
        if (Has(text))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

static void Click(int x, int y) { g_clicks.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
static void Hover(int x, int y) { g_moves.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
static int RowY(int index) { return 56 + index * 26 + 10; }   // (the list's rows: 26 apart from y 56)
static void Type(const std::string& text) { g_typed += text; }

namespace Network
{
static std::string g_lobbyText;   // the lobby the game was last pointed at ("" after the PS2 servers' way)
bool LobbyRedirected() { return !g_lobbyText.empty(); }
bool UseLobby(const std::string& text)
{
    g_lobbyText = text;
    return true;
}
void ClearLobby() { g_lobbyText.clear(); }
}
