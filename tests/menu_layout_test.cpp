// The Options' tabs (ps2-native-runtime/runtime/src/ui/menulayout.h), without a game or a window: each setting goes to its tab, one the
// layout does not know is kept, Advanced and the reset are last, headings go with their rows, what belongs to the main menu or the
// pause only is there only, and a reset puts every row back. Prints one line and returns nonzero on a failure.
#include "ui/menulayout.h"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace Ps2::Ui;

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

namespace
{
int g_look = 2, g_filter = 1, g_cheats = 0, g_bindingResets = 0;

Row Heading(const char* label)
{
    Row row;
    row.kind = RowHeading;
    row.label = label;
    return row;
}

Row Value(const char* label, int* value = nullptr)
{
    Row row;
    row.kind = RowChoice;
    row.label = label;
    if (value != nullptr)
    {
        row.get = [value] { return *value; };
        row.set = [value](int v) { *value = v; };
        row.initial = 0;
    }
    return row;
}

Row Button(const char* label)
{
    Row row;
    row.label = label;
    return row;
}

Row Key(const char* label)
{
    Row row;
    row.kind = RowBinding;
    row.label = label;
    return row;
}

// Pages as the runtime builds them
std::vector<Page> Built()
{
    return {
        {"Gameplay", {Value("Pause in the background"), Heading("Cheats menu"), Value("Cheats menu", &g_cheats), Heading("Content packs"), Value("A pack"),
                      Heading("New feature"), Value("Something new"), Button("Reset to defaults")}},
        {"Display", {Value("Look", &g_look), Value("Texture filtering", &g_filter), Value("Window mode"), Value("Colour filter")}},
        {"Controls", {Heading("Play"), Key("Move forward"), Heading("Menus"), Key("Confirm"), Heading("Play"), Key("Quick turn"), Heading("Menus"),
                      Key("Ready mark"), Button("Reset the keyboard controls"), Heading("Gamepad controls"), Value("Cross")}},
        {"Help", {Value("Time played")}},
        {"Cheats", {Value("Infinite health")}},
        {"Quit", {Button("Quit to main menu")}},
    };
}

const Page* Tab(const std::vector<Page>& tabs, const std::string& title)
{
    const auto found = std::find_if(tabs.begin(), tabs.end(), [&](const Page& p) { return p.title == title; });
    return found != tabs.end() ? &*found : nullptr;
}

// The place of a row on a tab, -1 when it isn't there
int At(const std::vector<Page>& tabs, const std::string& tab, const std::string& label)
{
    const Page* page = Tab(tabs, tab);
    for (size_t i = 0; page != nullptr && i < page->rows.size(); i++)
    {
        if (page->rows[i].label == label)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<Page> Arranged(SettingsContext context) { return ArrangeOutbreakTabs(Built(), context, [] { g_bindingResets++; }); }

void Places()
{
    const std::vector<Page> tabs = Arranged(SettingsContext::Play);
    CHECK(tabs.front().title == "Display" && tabs.back().title == "Quit");
    // A row moved to another tab, one shown by another name
    CHECK(At(tabs, "Comfort", "Colour filter") >= 0 && At(tabs, "Display", "Colour filter") < 0);
    CHECK(At(tabs, "Display", "Picture style") >= 0 && At(tabs, "Saves", "Time played") >= 0);
    // Advanced under the everyday rows, the reset last
    CHECK(At(tabs, "Display", "Window mode") < At(tabs, "Display", "Advanced"));
    CHECK(At(tabs, "Display", "Advanced") < At(tabs, "Display", "Texture filtering"));
    CHECK(Tab(tabs, "Display")->rows.back().label == "Reset this tab");
    // A row the layout does not name is kept, under its own heading
    CHECK(At(tabs, "Gameplay", "Something new") == At(tabs, "Gameplay", "New feature") + 1 && At(tabs, "Gameplay", "New feature") >= 0);
}

void Keys()
{
    const std::vector<Page> tabs = Arranged(SettingsContext::Title);
    const char* const wanted[] = {"In play", "Move forward", "Camera and extra keys", "Quick turn", "In menus", "Confirm", "Ready mark",
                                  "Controller buttons", "Cross", "Put back", "Reset the keyboard controls"};
    const Page* keys = Tab(tabs, "Keys");
    CHECK(keys != nullptr && keys->rows.size() == std::size(wanted));
    for (size_t i = 0; keys != nullptr && i < std::min(keys->rows.size(), std::size(wanted)); i++)
    {
        CHECK(keys->rows[i].label == wanted[i]);
    }
}

void Contexts()
{
    std::vector<Page> tabs = Arranged(SettingsContext::Title);
    CHECK(At(tabs, "Gameplay", "Cheats tab") >= 0 && Tab(tabs, "Quit") == nullptr && Tab(tabs, "Cheats") == nullptr);
    CHECK(At(tabs, "Gameplay", "A pack") < 0);
    tabs = Arranged(SettingsContext::Play);
    CHECK(At(tabs, "Gameplay", "Cheats tab") < 0 && Tab(tabs, "Quit") != nullptr && Tab(tabs, "Cheats") == nullptr);
    g_cheats = 1;
    CHECK(Tab(Arranged(SettingsContext::Play), "Cheats") != nullptr);
    g_cheats = 0;
}

// A heading is on the page only while a row under it is
void HeadingsFollowTheirRows()
{
    bool shown = false;
    Row timer = Value("Run timer");
    timer.shown = [&shown] { return shown; };
    const std::vector<Page> tabs = ArrangeOutbreakTabs({{"Gameplay", {timer}}}, SettingsContext::Title, [] {});
    const Row& heading = Tab(tabs, "Comfort")->rows.front();
    CHECK(heading.kind == RowHeading && !heading.shown());
    shown = true;
    CHECK(heading.shown());
}

void Resets()
{
    const std::vector<Page> tabs = Arranged(SettingsContext::Title);
    const Row& tab = Tab(tabs, "Display")->rows.back();
    CHECK(!tab.question.empty());
    tab.activate();
    CHECK(g_look == 0 && g_filter == 0 && g_bindingResets == 0);
    g_look = 3;
    const Row& everything = Tab(tabs, "Gameplay")->rows.back();
    CHECK(everything.label == "Reset everything" && !everything.question.empty());
    everything.activate();
    CHECK(g_look == 0 && g_bindingResets == 1);
}
}

int main()
{
    Places();
    Keys();
    Contexts();
    HeadingsFollowTheirRows();
    Resets();
    std::printf("menu layout: %s\n", g_failures == 0 ? "ok" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
