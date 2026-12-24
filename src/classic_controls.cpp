// The Classic (PS2) control scheme (classic_controls.h): one row in the Controls tab that sets the camera, aiming and display rows to the
// PS2 game's own and puts them back to what they were when the player switches to Modern.
#include "classic_controls.h"

#include "mod_settings.h"

#include "ps2/runtime.h"

#include <cstdio>
#include <vector>

namespace ClassicControls
{
namespace
{
// What the PS2 game had: the fixed cameras, the game's own three aiming angles and its own pad, at 30 frames a second. (Each row is
// found by its tab and name; a name that is not there is reported once, so a renamed row is noticed and not skipped quietly.)
struct Setting
{
    const char* tab;
    const char* name;
    const char* classic; // the label the row has in the PS2 game's own way
    const char* modern;  // the label a row goes to when there is no earlier choice to give back
};

const Setting Table[] = {
    {"Controls", "Controller type", "Type A", "Type A"},
    {"Camera", "View", "Original", "Original"},
    {"Camera", "Turn her to the camera", "Off", "Off"},
    {"Camera", "Modern aim", "Off", "On"},
    {"Camera", "Free gun elevation", "Off", "On"},
    {"Camera", "Lock on enemy", "Off", "On"},
    {"Camera", "Crosshair", "Off", "Dot"},
    {"Display", "Frame rate", "30 (original)", "30 (original)"},
};
constexpr int Count = sizeof(Table) / sizeof(Table[0]);

int g_row = -1;
int g_found[Count];
int g_before[Count]; // each row's choice when Classic was chosen (-1: none kept)
int g_promptsBefore = -1; // the button prompts' choice then
constexpr int PlayStationPrompts = 2; // (ps2_prompt_choice: 0 automatic, 1 keyboard, 2 PlayStation)
bool g_looked = false;

void Look()
{
    if (g_looked)
    {
        return;
    }
    g_looked = true;
    for (int i = 0; i < Count; i++)
    {
        g_found[i] = ModSettings::Find(Table[i].tab, Table[i].name);
        g_before[i] = -1;
        if (g_found[i] < 0)
        {
            std::fprintf(stderr, "classic controls: there is no row \"%s\" on the %s tab\n", Table[i].name, Table[i].tab);
        }
        else if (ModSettings::ChoiceNamed(g_found[i], Table[i].classic) < 0)
        {
            std::fprintf(stderr, "classic controls: \"%s\" has no choice \"%s\"\n", Table[i].name, Table[i].classic);
            g_found[i] = -1;
        }
    }
}

// Whether every row there is stands at the PS2 game's own
int Read()
{
    Look();
    int found = 0;
    for (int i = 0; i < Count; i++)
    {
        if (g_found[i] < 0)
        {
            continue;
        }
        found++;
        if (ModSettings::Stored(g_found[i]) != ModSettings::ChoiceNamed(g_found[i], Table[i].classic))
        {
            return 0;
        }
    }
    return found > 0 && ps2_prompt_choice() == PlayStationPrompts ? 1 : 0;
}

void Write(int choice)
{
    Look();
    const bool classic = Read() == 1;
    if (choice == 1 && !classic)
    {
        g_promptsBefore = ps2_prompt_choice();
        ps2_set_prompt_choice(PlayStationPrompts);
        for (int i = 0; i < Count; i++)
        {
            if (g_found[i] >= 0)
            {
                g_before[i] = ModSettings::Stored(g_found[i]);
                ModSettings::Put(g_found[i], ModSettings::ChoiceNamed(g_found[i], Table[i].classic));
            }
        }
    }
    else if (choice == 0 && classic)
    {
        ps2_set_prompt_choice(g_promptsBefore >= 0 && g_promptsBefore != PlayStationPrompts ? g_promptsBefore : 0);
        // Back to what they were (or, when the game started in Classic, to the modern choices)
        for (int i = 0; i < Count; i++)
        {
            if (g_found[i] < 0)
            {
                continue;
            }
            const int modern = ModSettings::ChoiceNamed(g_found[i], Table[i].modern);
            ModSettings::Put(g_found[i], g_before[i] >= 0 ? g_before[i] : modern >= 0 ? modern : ModSettings::Initial(g_found[i]));
        }
    }
}

const char* const Choices[] = {"Modern", "Classic (PS2)", nullptr};
}

void AddSettings()
{
    g_row = ModSettings::Add({"Controls", "Scheme", "Control scheme",
                              "Classic: the PS2's cameras, aiming, prompts and 30 fps. Modern: your own",
                              Choices, 0, Read, Write});
    // The same table is what these rows read as while the Original gate is on (src/original.h): some start at this port's choice
    Look();
    for (int i = 0; i < Count; i++)
    {
        if (g_found[i] >= 0)
        {
            ModSettings::OriginalIs(g_found[i], ModSettings::ChoiceNamed(g_found[i], Table[i].classic));
        }
    }
}
}
