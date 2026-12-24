// The control schemes (classic_controls.h): one row in the Controls tab, "Control scheme", with three choices. Classic (PS2) sets the
// camera, aiming and display rows to the PS2 game's own; Modern sets them to the mouse-look camera with W A S D moving her the way the
// camera looks; Custom gives the rows back as the player had them before choosing a scheme.
#include "classic_controls.h"

#include "mod_settings.h"

#include "ps2/runtime.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

namespace ClassicControls
{
namespace
{
// The rows a scheme sets, each found by its tab and name (a name that is not there is reported once, so a renamed row is noticed and
// not skipped quietly), and the label each scheme gives it:
// - classic: what the PS2 game had: the fixed cameras, the game's own three aiming angles and its own pad, at 30 frames a second;
// - modern: the mouse turns an over-the-shoulder camera, W A S D move her the way the camera looks, and she aims where it looks
//   (NULL: the Modern scheme leaves that row as the player has it);
// - fallback: where a row goes back to when the player leaves a scheme and there is no earlier choice of theirs to give back.
struct Setting
{
    const char* tab;
    const char* name;
    const char* classic;
    const char* modern;
    const char* fallback;
};

const Setting Table[] = {
    {"Controls", "Controller type", "Type A", "Type A", "Type A"},
    {"Camera", "View", "Original", "Modern", "Original"},
    {"Camera", "Turn her to the camera", "Off", "Moving", "Off"},
    {"Camera", "Modern aim", "Off", "On", "On"},
    {"Camera", "Free gun elevation", "Off", "On", "On"},
    {"Camera", "Lock on enemy", "Off", nullptr, "On"},
    {"Camera", "Crosshair", "Off", "Dot", "Dot"},
    {"Display", "Frame rate", "30 (original)", nullptr, "30 (original)"},
};
constexpr int Count = sizeof(Table) / sizeof(Table[0]);

// The row's three choices, in this order (the numbers are what Read gives and Write takes)
enum Scheme : int
{
    Custom = 0,  // the player's own rows, whatever they are
    Classic = 1, // every row at the PS2 game's own, and PlayStation prompts
    Modern = 2,  // the mouse-look camera and camera-relative movement
};

int g_row = -1;
int g_found[Count];
int g_before[Count];      // each row's choice when the player last left Custom for a scheme (-1: none kept)
int g_promptsBefore = -1; // the button prompts' choice when Classic was chosen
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
            continue;
        }
        // Every label the table names must be one of the row's choices: a label that is not is a mistake in the table
        for (const char* label : {Table[i].classic, Table[i].modern, Table[i].fallback})
        {
            if (label != nullptr && ModSettings::ChoiceNamed(g_found[i], label) < 0)
            {
                std::fprintf(stderr, "classic controls: \"%s\" has no choice \"%s\"\n", Table[i].name, label);
                g_found[i] = -1;
                break;
            }
        }
    }
}

// The label a scheme gives row i (NULL: it leaves the row alone)
const char* LabelFor(int i, Scheme scheme) { return scheme == Classic ? Table[i].classic : Table[i].modern; }

// Whether every row the scheme sets stands at the scheme's label (false when none of its rows exists)
bool RowsMatch(Scheme scheme)
{
    int found = 0;
    for (int i = 0; i < Count; i++)
    {
        const char* label = LabelFor(i, scheme);
        if (g_found[i] < 0 || label == nullptr)
        {
            continue;
        }
        found++;
        if (ModSettings::Stored(g_found[i]) != ModSettings::ChoiceNamed(g_found[i], label))
        {
            return false;
        }
    }
    return found > 0;
}

// The scheme the rows stand at now. Classic also needs the PlayStation prompts; Classic is asked first, so rows that happen to fit
// both are Classic
int Read()
{
    Look();
    if (RowsMatch(Classic) && ps2_prompt_choice() == PlayStationPrompts)
    {
        return Classic;
    }
    return RowsMatch(Modern) ? Modern : Custom;
}

// The prompts given back as they were before Classic (or to automatic)
void RestorePrompts()
{
    if (ps2_prompt_choice() == PlayStationPrompts)
    {
        ps2_set_prompt_choice(g_promptsBefore >= 0 && g_promptsBefore != PlayStationPrompts ? g_promptsBefore : 0);
    }
}

void Write(int choice)
{
    Look();
    const int now = Read();
    if (choice == now)
    {
        return;
    }
    if (choice == Custom)
    {
        // Back to what the rows were before a scheme was chosen (or, when the game started in a scheme, to the fallbacks)
        if (now == Classic)
        {
            RestorePrompts();
        }
        for (int i = 0; i < Count; i++)
        {
            if (g_found[i] < 0)
            {
                continue;
            }
            const int fallback = ModSettings::ChoiceNamed(g_found[i], Table[i].fallback);
            ModSettings::Put(g_found[i], g_before[i] >= 0 ? g_before[i] : fallback >= 0 ? fallback : ModSettings::Initial(g_found[i]));
        }
        return;
    }
    // Into a scheme. The player's own rows are kept only when they were their own (Custom): going from one scheme straight to the
    // other must not record the first scheme's rows as the player's
    if (now == Custom)
    {
        for (int i = 0; i < Count; i++)
        {
            g_before[i] = g_found[i] >= 0 ? ModSettings::Stored(g_found[i]) : -1;
        }
    }
    const Scheme scheme = choice == Classic ? Classic : Modern;
    if (scheme == Classic)
    {
        g_promptsBefore = ps2_prompt_choice();
        ps2_set_prompt_choice(PlayStationPrompts);
    }
    else if (now == Classic)
    {
        RestorePrompts();
    }
    for (int i = 0; i < Count; i++)
    {
        const char* label = LabelFor(i, scheme);
        if (g_found[i] < 0)
        {
            continue;
        }
        if (label != nullptr)
        {
            ModSettings::Put(g_found[i], ModSettings::ChoiceNamed(g_found[i], label));
        }
        else if (now == Classic)
        {
            // A row Modern leaves alone, coming from Classic: it goes back to the player's own
            const int fallback = ModSettings::ChoiceNamed(g_found[i], Table[i].fallback);
            ModSettings::Put(g_found[i], g_before[i] >= 0 ? g_before[i] : fallback);
        }
    }
}

const char* const Choices[] = {"Custom", "Classic (PS2)", "Modern", nullptr};
}

void AddSettings()
{
    g_row = ModSettings::Add({"Controls", "Scheme", "Control scheme",
                              "Classic: as on the PS2. Modern: mouse camera, WASD its way. Custom: your own",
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
