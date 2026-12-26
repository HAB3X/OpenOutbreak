// The Outbreak ports' Options as the player sees them (menulayout.h)
#include "menulayout.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <utility>

namespace Ps2::Ui
{
namespace
{
// The page a row was built on and its name there (what options.txt calls it), and the name it is shown by (null: the same)
struct Place
{
    const char* page;
    const char* name;
    const char* shown = nullptr;
};

struct Section
{
    const char* tab;
    const char* heading;
    std::vector<Place> rows;
};

constexpr const char* Advanced = "Advanced";

// The tabs in order. What most players change comes first
const char* const Tabs[] = {"Display", "Audio", "Controls", "Keys", "Camera", "Gameplay", "Comfort", "Saves"};
// The tabs after any other tab of the game's own
const char* const LastTabs[] = {"Cheats", "Difficulty", "Quit"};

// Each tab from its top row down. The rarely used and technical rows are under Advanced, at the foot of their tab
const std::vector<Section>& Sections()
{
    static const std::vector<Section> sections = {
        {"Display", "Window", {
            {"Display", "Window mode"},
            {"Display", "Window resolution"},
            {"Display", "Aspect ratio"},
            {"Display", "Frame rate"}}},
        {"Display", "Picture", {
            {"Display", "Look", "Picture style"},
            {"Display", "Render resolution"},
            {"Display", "Brightness"},
            {"Display", "Gamma"},
            {"Display", "HUD placement"}}},
        {"Display", Advanced, {
            {"Display", "Anti-aliasing"},
            {"Display", "Texture filtering"},
            {"Display", "Texture upscale"},
            {"Display", "Shadow quality"},
            {"Display", "Picture scaling"},
            {"Display", "Picture fit"},
            {"Display", "In-between frames"},
            {"Display", "V-sync"},
            {"Display", "Renderer"},
            {"Display", "CRT filter"},
            {"Display", "Movie files"},
            {"Display", "Console brightness", "PS2 brightness"},
            {"Display", "Screen position across", "Screen left/right"},
            {"Display", "Screen position up and down", "Screen up/down"},
            {"Display", "Menu style"},
            {"Display", "Performance counter"}}},

        {"Audio", "Volume", {
            {"Sound", "Master volume"},
            {"Sound", "Music volume"},
            {"Sound", "Effects volume"},
            {"Sound", "Voice volume"},
            {"Sound", "Movie volume"},
            {"Sound", "Menu sounds"}}},
        {"Audio", "Output", {
            {"Sound", "Output device"},
            {"Sound", "Speakers"},
            {"Sound", "Mute in the background", "Mute in background"}}},
        {"Audio", "Jukebox", {
            {"Sound", "Music in this room", "This room's music"},
            {"Sound", "Music in every room", "Every room's music"},
            {"Sound", "Room music choices"}}},
        {"Audio", Advanced, {
            {"Sound", "Sound", "PS2 sound mode"},
            {"Sound", "Music level", "Music mix"},
            {"Sound", "Effects level", "Effects mix"},
            {"Sound", "Weapon volume", "Weapon mix"},
            {"Sound", "Enemy volume", "Enemy mix"},
            {"Sound", "Ambience volume", "Ambience mix"}}},

        {"Controls", "Mouse and keyboard", {
            {"Controls", "Control scheme"},
            {"Controls", "Mouse speed"},
            {"Controls", "Invert mouse aim up/down", "Invert mouse aim"},
            {"Controls", "Aim at the mouse pointer", "Aim at the pointer"},
            {"Controls", "Pointer aim mark"},
            {"Controls", "Drag items with the mouse", "Drag items"},
            {"Controls", "Wheel changes weapon"}}},
        {"Controls", "Controller", {
            {"Controls", "Controller type"},
            {"Controls", "Vibration"},
            {"Controls", "Light bar"}}},
        {"Controls", "Hold or toggle", {
            {"Controls", "Hold to toggle", "Toggle everything"},
            {"Controls", "Run"},
            {"Controls", "Ready weapon"},
            {"Controls", "Ready forward"},
            {"Controls", "Call a partner"}}},
        {"Controls", "Extra keys", {
            {"Controls", "Quick item keys"},
            {"Comfort", "Quick turn key"},
            {"Comfort", "Partner command keys"},
            {"Comfort", "Hold a key for the controls", "Show controls key"},
            {"Comfort", "Advanced controls", "More keys"},
            {"Comfort", "Recording key hides extras", "Recording key"},
            {"Comfort", "Screenshot key"},
            {"Comfort", "Fast-forward key"}}},
        {"Controls", Advanced, {
            {"Controls", "Button prompts"},
            {"Controls", "Mouse acceleration"},
            {"Controls", "Raw mouse input"},
            {"Controls", "Compensate game deadzone", "Skip stick dead zone"}}},

        {"Camera", "Camera view", {
            {"Camera", "View"},
            {"Camera", "Distance"},
            {"Camera", "Shoulder"},
            {"Camera", "Height"},
            {"Camera", "Field of view"},
            {"Camera", "Keep behind her"}}},
        {"Camera", "Looking around", {
            {"Camera", "Mouse sensitivity"},
            {"Camera", "Stick sensitivity"},
            {"Camera", "Invert up and down"}}},
        {"Camera", "Aiming", {
            {"Camera", "Modern aim"},
            {"Camera", "Free gun elevation"},
            {"Camera", "Lock on enemy"},
            {"Camera", "Aim sensitivity"},
            {"Camera", "Crosshair"},
            {"Camera", "Crosshair size"},
            {"Camera", "Crosshair colour"},
            {"Camera", "Free aim"},
            {"Camera", "Aim speed"},
            {"Camera", "Aim crosshair", "Crosshair"},
            {"Camera", "Aim cross colour", "Crosshair colour"},
            {"Camera", "Mark enemies"}}},
        {"Camera", Advanced, {
            {"Camera", "Shoulder offset"},
            {"Camera", "Aim distance"},
            {"Camera", "Aim field of view"},
            {"Camera", "Turn her to the camera"},
            {"Camera", "Look-angle boom"},
            {"Camera", "Crisp stops"},
            {"Camera", "Alt distance"},
            {"Camera", "Alt height"},
            {"Camera", "Alt field of view"},
            {"Camera", "Camera collision"},
            {"Camera", "Wall probes"},
            {"Camera", "Match the room's cameras", "Match room cameras"},
            {"Camera", "Show hidden objects"},
            {"Camera", "Character light"}}},

        {"Gameplay", "Game", {
            {"Language", "Language"},
            {"Help", "First-time hints"},
            {"Gameplay", "Pause in the background", "Pause in background"},
            {"Gameplay", "Skip intro movies"}}},
        {"Gameplay", "Partners", {
            {"Gameplay", "Partner AI"},
            {"Gameplay", "Partner aggression"},
            {"Gameplay", "Partner follow range"},
            {"Gameplay", "Partner key items"},
            {"Gameplay", "Advanced partners", "Partner abilities"},
            {"Gameplay", "Partner self-healing"},
            {"Gameplay", "Partner gives items"},
            {"Gameplay", "Partner uses doors"},
            {"Gameplay", "Partner uses guns"},
            {"Gameplay", "Partner obeys calls"}}},
        {"Gameplay", "Item slots", {
            {"Gameplay", "Your item slots", "You"},
            {"Gameplay", "Partner 1 item slots", "Partner 1"},
            {"Gameplay", "Partner 2 item slots", "Partner 2"},
            {"Gameplay", "Partner 3 item slots", "Partner 3"}}},
        {"Gameplay", "Saving time", {
            {"Comfort", "Status and map pause game", "Status screen pauses"},
            {"Comfort", "Door animation speed"},
            {"Comfort", "Instant menu fades"},
            {"Comfort", "Fast loading"},
            {"Comfort", "Quicker room changes"},
            {"Comfort", "Hold any button to skip", "Hold to skip scenes"},
            {"Comfort", "Remember last choices"},
            {"Comfort", "Unlock everything"}}},
        {"Gameplay", "Photo mode", {
            {"Comfort", "Photo mode camera speed", "Camera speed"},
            {"Comfort", "Start photo mode"}}},
        {"Gameplay", "Cheats", {
            {"Gameplay", "Cheats menu", "Cheats tab"}}},
        {"Gameplay", "Report a problem", {
            {"Help", "Last result", "Last report"},
            {"Help", "Make a problem report"}}},
        {"Gameplay", Advanced, {
            {"Gameplay", "Reconnect after a drop"},
            {"Gameplay", "Online preview mode"}}},

        {"Comfort", "Easier to see", {
            {"Comfort", "Interface size"},
            {"Comfort", "High contrast text"},
            {"Comfort", "Dark box behind subtitles", "Subtitle box"},
            {"Display", "Colour filter"},
            {"Display", "Reduce flashing"}}},
        {"Comfort", "Shown while you play", {
            {"Gameplay", "Run timer"},
            {"Comfort", "Scenario time on screen", "Scenario time"},
            {"Comfort", "Virus gauge as a percent", "Virus percent"},
            {"Comfort", "Enemy health bars"},
            {"Comfort", "Damage numbers"},
            {"Comfort", "Aim dot on the target", "Aim dot"}}},
        {"Comfort", "Read aloud and sound cues", {
            {"Sound", "Read menus aloud"},
            {"Sound", "Read text aloud"},
            {"Sound", "Speech speed"},
            {"Sound", "Door cues"},
            {"Sound", "Pickup cues"},
            {"Sound", "Cue range"},
            {"Sound", "Cue volume"}}},

        {"Saves", "Save", {
            {"Saves", "Save profile"},
            {"Saves", "Keep saves as"},
            {"Saves", "Save slot"},
            {"Saves", "New save slot"},
            {"Saves", "Copy save to a new slot"}}},
        {"Saves", "Backups", {
            {"Saves", "Last result"},
            {"Saves", "Back up the saves now"},
            {"Saves", "Put back the newest backup"}}},
        {"Saves", "Your statistics", {
            {"Help", "Time played"},
            {"Help", "Scenarios started"},
            {"Help", "Bites taken"},
            {"Help", "Hits taken"}}},
        {"Saves", Advanced, {
            {"Saves", "Save folder"},
            {"Saves", "Bring in a PCSX2 card"},
            {"Saves", "Write save as a PS2 card"}}},
    };
    return sections;
}

// The tab a page's rows go to when the layout does not name them ("" for a page of its own)
std::string TabOf(const std::string& page)
{
    static const std::map<std::string, std::string> Moved = {{"Sound", "Audio"}, {"Help", "Gameplay"}, {"Language", "Gameplay"}};
    const auto found = Moved.find(page);
    return found != Moved.end() ? found->second : page;
}

// A row as it was built: its page and the heading it was under there
struct Built
{
    std::string page;
    std::string heading;
    Row row;
    bool placed = false;
};

// Rows under a heading, added to a tab; the heading is on the page while any of its rows is
void AddRows(Page& tab, const std::string& heading, const std::vector<Row>& rows)
{
    if (rows.empty())
    {
        return;
    }
    if (!heading.empty())
    {
        Row title;
        title.kind = RowHeading;
        title.label = heading;
        title.shown = [rows] { return std::any_of(rows.begin(), rows.end(), [](const Row& r) { return !r.shown || r.shown(); }); };
        tab.rows.push_back(title);
    }
    tab.rows.insert(tab.rows.end(), rows.begin(), rows.end());
}

// Whether a row belongs to the place the settings are open from. The content packs are chosen in the launcher; the switch that turns
// cheats on is in the main menu; the cheats themselves, and leaving the scenario, are in the pause
bool Offered(const Built& b, SettingsContext context, bool cheatsOn)
{
    if (b.heading == "Content packs")
    {
        return context == SettingsContext::Launcher;
    }
    if (b.heading == "Cheats menu")
    {
        return context == SettingsContext::Title;
    }
    if (b.page == "Cheats")
    {
        return context == SettingsContext::Play && cheatsOn;
    }
    return b.page != "Quit" || context == SettingsContext::Play;
}

// Every row taken off its page, in order, less the headings (they are made again where the rows go) and the pages' own reset buttons
std::vector<Built> TakeRows(const std::vector<Page>& pages)
{
    std::vector<Built> out;
    for (const Page& page : pages)
    {
        std::string heading;
        for (const Row& row : page.rows)
        {
            if (row.kind == RowHeading)
            {
                heading = row.label;
            }
            else if (row.kind != RowHeader && !(row.kind == RowAction && row.label == "Reset to defaults"))
            {
                out.push_back({page.title, heading, row});
            }
        }
    }
    return out;
}

// The Keys tab: the keys by what they are for, the controller's buttons, and a button to put each set back
Page KeysTab(std::vector<Built>& rows)
{
    const std::vector<std::pair<std::string, std::string>> groups = {{"Play", "In play"},
                                                                     {"Extras", "Camera and extra keys"},
                                                                     {"Menus", "In menus"},
                                                                     {"Title, movies and cutscenes", "Title and movies"},
                                                                     {"Pause menu", "Pause menu"},
                                                                     {"Photo mode", "Photo mode"}};
    std::map<std::string, std::vector<Row>> keys;
    std::vector<Row> buttons, resets;
    std::vector<std::string> others; // (a mode this list does not name comes after those it does)
    // The game's own keys in play come first; the port's own (the camera, quick items) are a second run of the same heading
    std::string before;
    int playRuns = 0;
    for (Built& b : rows)
    {
        if (b.page != "Controls")
        {
            continue;
        }
        if (b.row.kind == RowBinding)
        {
            playRuns += b.heading == "Play" && before != "Play" ? 1 : 0;
            before = b.heading;
            const std::string group = b.heading == "Play" && playRuns > 1 ? "Extras" : b.heading;
            if (keys.find(group) == keys.end() && std::none_of(groups.begin(), groups.end(), [&](const auto& g) { return g.first == group; }))
            {
                others.push_back(group);
            }
            keys[group].push_back(b.row);
        }
        else if (b.row.kind == RowAction)
        {
            resets.push_back(b.row);
        }
        else if (b.heading == "Gamepad controls")
        {
            buttons.push_back(b.row);
        }
        else
        {
            continue;
        }
        b.placed = true;
    }
    Page tab{"Keys", {}};
    for (const auto& [group, heading] : groups)
    {
        AddRows(tab, heading, keys[group]);
    }
    for (const std::string& group : others)
    {
        AddRows(tab, group, keys[group]);
    }
    AddRows(tab, "Controller buttons", buttons);
    AddRows(tab, "Put back", resets);
    return tab;
}

// Every value on the rows back to the one it starts with
void ResetRows(const std::vector<Row>& rows)
{
    for (const Row& row : rows)
    {
        if (row.set && row.initial >= 0)
        {
            row.set(row.initial);
        }
    }
}

Row ResetButton(const std::string& label, const std::string& description, const std::string& question, std::function<void()> reset)
{
    Row row;
    row.kind = RowAction;
    row.label = label;
    row.description = description;
    row.question = question;
    row.activate = std::move(reset);
    return row;
}
}

std::vector<Page> ArrangeOutbreakTabs(const std::vector<Page>& built, SettingsContext context, const std::function<void()>& resetBindings)
{
    std::vector<Built> rows = TakeRows(built);
    const bool cheatsOn = std::any_of(rows.begin(), rows.end(), [](const Built& b) {
        return b.page == "Gameplay" && b.row.label == "Cheats menu" && b.row.get && b.row.get() != 0;
    });
    rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Built& b) { return !Offered(b, context, cheatsOn); }), rows.end());

    std::vector<Page> tabs;
    auto tabNamed = [&tabs](const std::string& title) -> Page& {
        const auto found = std::find_if(tabs.begin(), tabs.end(), [&](const Page& p) { return p.title == title; });
        return found != tabs.end() ? *found : tabs.emplace_back(Page{title, {}});
    };
    for (const char* title : Tabs)
    {
        tabNamed(title);
    }
    tabNamed("Keys") = KeysTab(rows);

    // The named rows go to their places; Advanced waits until the rows without a place are in
    std::vector<std::pair<std::string, std::vector<Row>>> advanced;
    for (const Section& section : Sections())
    {
        std::vector<Row> here;
        for (const Place& place : section.rows)
        {
            for (Built& b : rows)
            {
                if (!b.placed && b.page == place.page && b.row.label == place.name)
                {
                    b.placed = true;
                    here.push_back(b.row);
                    here.back().label = place.shown != nullptr ? place.shown : place.name;
                    break;
                }
            }
        }
        if (section.heading == Advanced)
        {
            advanced.push_back({section.tab, here});
        }
        else
        {
            AddRows(tabNamed(section.tab), section.heading, here);
        }
    }
    for (size_t i = 0; i < rows.size();)
    {
        // (a run of rows from one page under one heading stays together)
        const std::string page = rows[i].page, heading = rows[i].heading;
        std::vector<Row> run;
        for (; i < rows.size() && rows[i].page == page && rows[i].heading == heading; i++)
        {
            if (!rows[i].placed)
            {
                run.push_back(rows[i].row);
            }
        }
        if (!run.empty())
        {
            AddRows(tabNamed(TabOf(page)), heading, run);
        }
    }
    for (const auto& [tab, under] : advanced)
    {
        AddRows(tabNamed(tab), Advanced, under);
    }
    tabs.erase(std::remove_if(tabs.begin(), tabs.end(), [](const Page& p) { return p.rows.empty(); }), tabs.end());
    auto rank = [](const std::string& title) {
        for (size_t i = 0; i < std::size(LastTabs); i++)
        {
            if (title == LastTabs[i])
            {
                return static_cast<int>(i) + 1;
            }
        }
        return 0;
    };
    std::stable_sort(tabs.begin(), tabs.end(), [&](const Page& a, const Page& b) { return rank(a.title) < rank(b.title); });

    // A reset at the foot of each tab (Keys has its own two), and one for everything under Gameplay's
    std::vector<Row> everything;
    for (const Page& tab : tabs)
    {
        everything.insert(everything.end(), tab.rows.begin(), tab.rows.end());
    }
    for (Page& tab : tabs)
    {
        if (tab.title == "Keys" || tab.title == "Quit")
        {
            continue;
        }
        std::vector<Row> buttons = {ResetButton("Reset this tab",
                                                tab.title == "Display" ? "This tab back to how it was at first. The window stays as it is"
                                                : tab.title == "Saves" ? "Back to profile 1 on a PS2 card. No save is deleted"
                                                                       : "Every setting on this tab back to how it was at first",
                                                "Reset the " + tab.title + " tab?", [rows = tab.rows] { ResetRows(rows); })};
        if (tab.title == "Gameplay")
        {
            buttons.push_back(ResetButton("Reset everything", "Every setting and key on every tab back to how it was at first", "Reset every setting?",
                                          [everything, resetBindings] {
                                              ResetRows(everything);
                                              resetBindings();
                                          }));
        }
        AddRows(tab, "Reset", buttons);
    }
    return tabs;
}
}
