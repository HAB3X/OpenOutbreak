// The native screens drawn without a game (docs/research/ui-preview.md): the screens' own drawing code (src/native_settings.cpp) is run
// against a model of the settings read from a file the game wrote (BH_DUMP_SETTINGS), and what it draws is written as one line a
// box or text, for tools/ui_render.py to turn into a picture. No disc, no game, no slot.
//
//   ui_preview ROWS.tsv SCREEN [--page N] [--row N] [--scroll N] [--mouse X Y] [--style N] > ops.txt
//   SCREEN: pause (the pause settings), options (the main menu's), custom (the Custom difficulty page)
//   ui_preview ROWS.tsv check [--style N]: every row of every page of the three screens chosen in turn; prints each text the screen cuts to fit
//   ("CUT", where, the whole text) and ends with 1 when there was any (tools/ui_text_check.py runs it on both games' rows)
#include "native_settings.h"
#include "pointer.h"
#include "rules.h"
#include "text_map.h"

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// --- the stand-ins for what the game side gives ---------------------------------------------------------------------------------
static u8 g_memory[1 << 20];
u8* ps2_mem = g_memory;
u8 ps2_io_read8(u32) { return 0; }
u16 ps2_io_read16(u32) { return 0; }
u32 ps2_io_read32(u32) { return 0; }
void ps2_io_write8(u32, u8) {}
void ps2_io_write16(u32, u16) {}
void ps2_io_write32(u32, u32) {}
void ps2_call(Ps2Cpu*, u32) {}

namespace Pointer
{
void SetClickHook(bool (*)(float, float)) {}
void SetHoverHook(bool (*)(float, float)) {}
bool OverlayLoaded(const char*) { return false; }
}
namespace Ps2
{
void Log(const char*, ...) {}
}
// The strings the game drew: none, without a game
namespace TextMap
{
int Last(const Drawn*& drawn)
{
    drawn = nullptr;
    return 0;
}
void Ours(bool) {}
}
// The spoken menus: nothing is said in a picture
namespace Narrator
{
void Say(const char*) {}
}
namespace Rules
{
void SetCustomActive(bool) {}
}

extern "C"
{
int ps2_mouse_moved(float*, float*) { return 0; }
int ps2_take_click(float*, float*) { return 0; }
int ps2_take_key(int*) { return 0; }
int ps2_take_typed(char*, int) { return 0; }
void ps2_capture_pad(int) {}
int ps2_read_pad(void) { return 0; }
int ps2_take_mouse_event(int*, float*, float*) { return 0; }
int ps2_mouse_left_held(void) { return 0; }
void ps2_press_buttons(uint32_t, double) {}
int ps2_prompt_style(void) { return 0; }
int ps2_control_name(const char*, int, char* out, int) { out[0] = 0; return 0; }
}

// --- the settings model, read from the file the game wrote ---------------------------------------------------------------------
struct Row
{
    std::string label, value, description;
    int kind = 1, place = 0, maximum = 0, bar = 0, enabled = 1, changed = 0;
    std::string question;
    std::vector<std::string> cells;
    std::string pad;
};
struct Page
{
    std::string title;
    std::vector<Row> rows;
};
static std::map<std::string, std::vector<Page>> g_contexts;
static std::vector<Page>* g_now = nullptr;

static std::vector<std::string> Split(const std::string& line, char sep)
{
    std::vector<std::string> out;
    std::string cur;
    std::istringstream in(line);
    while (std::getline(in, cur, sep))
    {
        out.push_back(cur);
    }
    if (!line.empty() && line.back() == sep)
    {
        out.push_back("");
    }
    return out;
}

static bool Load(const char* path)
{
    std::ifstream in(path);
    if (!in)
    {
        return false;
    }
    std::string line;
    std::vector<Page>* ctx = nullptr;
    while (std::getline(in, line))
    {
        const std::vector<std::string> f = Split(line, '\t');
        if (f.empty())
        {
            continue;
        }
        if (f[0] == "CONTEXT" && f.size() > 1)
        {
            ctx = &g_contexts[f[1]];
        }
        else if (f[0] == "PAGE" && ctx != nullptr && f.size() > 1)
        {
            ctx->push_back({f[1], {}});
        }
        else if (f[0] == "ROW" && ctx != nullptr && !ctx->empty() && f.size() >= 10)
        {
            Row r;
            r.kind = std::atoi(f[1].c_str());
            r.label = f[2];
            r.value = f[3];
            r.description = f[4];
            r.place = std::atoi(f[5].c_str());
            r.maximum = std::atoi(f[6].c_str());
            r.bar = std::atoi(f[7].c_str());
            r.enabled = std::atoi(f[8].c_str());
            r.changed = std::atoi(f[9].c_str());
            if (f.size() > 10)
            {
                r.question = f[10];
            }
            if (f.size() > 11)
            {
                r.cells = Split(f[11], '|');
            }
            if (f.size() > 12)
            {
                r.pad = f[12];
            }
            ctx->back().rows.push_back(r);
        }
    }
    return true;
}

static int Open(const char* name)
{
    auto it = g_contexts.find(name);
    g_now = it == g_contexts.end() ? nullptr : &it->second;
    return g_now == nullptr ? 0 : static_cast<int>(g_now->size());
}

extern "C"
{
int ps2_settings_open(void) { return Open("play"); }
int ps2_settings_open_title(void) { return Open("title"); }
int ps2_settings_open_rules(void) { return Open("rules"); }
const char* ps2_settings_page_title(int page) { return g_now != nullptr && page >= 0 && page < static_cast<int>(g_now->size()) ? (*g_now)[page].title.c_str() : ""; }
int ps2_settings_row_count(int page) { return g_now != nullptr && page >= 0 && page < static_cast<int>(g_now->size()) ? static_cast<int>((*g_now)[page].rows.size()) : 0; }
int ps2_settings_row(int page, int row, Ps2SettingsRow* out)
{
    if (g_now == nullptr || page < 0 || page >= static_cast<int>(g_now->size()) || row < 0 || row >= static_cast<int>((*g_now)[page].rows.size()))
    {
        return 0;
    }
    const Row& r = (*g_now)[page].rows[row];
    *out = {r.label.c_str(), r.value.c_str(), r.description.c_str(), r.kind, r.place, r.maximum, r.bar, r.enabled, r.changed, r.question.c_str()};
    return 1;
}
void ps2_settings_change(int, int, int) {}
void ps2_settings_activate(int, int) {}
int ps2_settings_binding_columns(void) { return 2; }
const char* ps2_settings_binding_key(int page, int row, int column)
{
    if (g_now == nullptr || page < 0 || page >= static_cast<int>(g_now->size()) || row < 0 || row >= static_cast<int>((*g_now)[page].rows.size()))
    {
        return "";
    }
    const Row& r = (*g_now)[page].rows[row];
    return column >= 0 && column < static_cast<int>(r.cells.size()) ? r.cells[column].c_str() : "";
}
const char* ps2_settings_binding_pad(int page, int row)
{
    if (g_now == nullptr || page < 0 || page >= static_cast<int>(g_now->size()) || row < 0 || row >= static_cast<int>((*g_now)[page].rows.size()))
    {
        return "";
    }
    return (*g_now)[page].rows[row].pad.c_str();
}
void ps2_settings_bind(int, int, int, int, int) {}
void ps2_settings_clear_key(int, int, int) {}
void ps2_settings_reset_row(int, int) {}
}

// Every row of every page of the three screens chosen in turn, the tab list and the rows drawn as the player sees them: the texts cut are listed
static int Check()
{
    static const struct
    {
        const char* context;
        int which;
    } screens[] = {{"play", 0}, {"title", 1}, {"rules", 2}};
    std::vector<std::string> cuts;
    NativeSettings::RecordCuts(&cuts);
    std::vector<NativeSettings::DrawOp> ops;
    NativeSettings::RecordDrawing(&ops);
    std::map<std::string, std::string> found; // each text once, with where it was first seen
    for (const auto& screen : screens)
    {
        auto it = g_contexts.find(screen.context);
        if (it == g_contexts.end())
        {
            continue;
        }
        for (size_t page = 0; page < it->second.size(); page++)
        {
            const std::vector<Row>& rows = it->second[page].rows;
            // (-1: the tab list has the cursor, and the tab's own line is shown)
            for (int row = -1; row < static_cast<int>(rows.size()); row++)
            {
                if (row >= 0 && rows[static_cast<size_t>(row)].kind == 0)
                {
                    continue;
                }
                cuts.clear();
                ops.clear();
                NativeSettings::PreviewScreen(screen.which, static_cast<int>(page), row, std::max(0, row - 4), -1, -1);
                const std::string label = row < 0 ? "(the tab list)" : rows[static_cast<size_t>(row)].label;
                if (row >= 0 && !rows[static_cast<size_t>(row)].question.empty())
                {
                    NativeSettings::PreviewScreen(screen.which, static_cast<int>(page), row, 0, -1, -1, true);
                }
                for (const std::string& text : cuts)
                {
                    found.emplace(text, std::string(screen.context) + " / " + it->second[page].title + " / " + label);
                }
            }
        }
    }
    for (const auto& [text, where] : found)
    {
        std::printf("CUT\t%s\t%s\n", where.c_str(), text.c_str());
    }
    return found.empty() ? 0 : 1;
}

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: ui_preview ROWS.tsv pause|options|custom [--page N] [--row N] [--scroll N] [--mouse X Y] [--style N] [--asking]\n");
        return 2;
    }
    if (!Load(argv[1]))
    {
        std::fprintf(stderr, "ui_preview: cannot read %s\n", argv[1]);
        return 1;
    }
    const std::string screen = argv[2];
    static const NativeSettings::Layout checkLayout{};
    if (screen == "check")
    {
        for (int i = 3; i < argc; i++)
        {
            if (std::string(argv[i]) == "--style" && i + 1 < argc)
            {
                setenv("BH_NATIVE_STYLE", argv[++i], 1);
            }
        }
        NativeSettings::Use(checkLayout);
        return Check();
    }
    int which = screen == "pause" ? 0 : screen == "options" ? 1 : screen == "custom" ? 2 : -1;
    if (which < 0)
    {
        std::fprintf(stderr, "ui_preview: no screen called %s\n", screen.c_str());
        return 2;
    }
    int page = 0, row = -1, scroll = 0, mx = -1, my = -1;
    bool asking = false;
    for (int i = 3; i < argc; i++)
    {
        const std::string a = argv[i];
        if (a == "--page" && i + 1 < argc) page = std::atoi(argv[++i]);
        else if (a == "--row" && i + 1 < argc) row = std::atoi(argv[++i]);
        else if (a == "--scroll" && i + 1 < argc) scroll = std::atoi(argv[++i]);
        else if (a == "--asking") asking = true;
        else if (a == "--mouse" && i + 2 < argc) { mx = std::atoi(argv[i + 1]); my = std::atoi(argv[i + 2]); i += 2; }
        else if (a == "--style" && i + 1 < argc) setenv("BH_NATIVE_STYLE", argv[++i], 1);
    }
    static const NativeSettings::Layout layout{};
    NativeSettings::Use(layout);
    std::vector<NativeSettings::DrawOp> ops;
    NativeSettings::RecordDrawing(&ops);
    NativeSettings::PreviewScreen(which, page, row, scroll, mx, my, asking);
    for (const NativeSettings::DrawOp& op : ops)
    {
        if (op.kind == 0)
        {
            std::printf("box\t%d\t%d\t%d\t%d\t%08x\n", op.x0, op.y0, op.x1, op.y1, op.rgba);
        }
        else
        {
            std::printf("text\t%d\t%d\t%08x\t%d\t%s\n", op.x0, op.y0, op.rgba, op.size, op.text.c_str());
        }
    }
    return 0;
}
