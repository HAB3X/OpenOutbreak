#include "partner_ai_options.h"

#include "mod_settings.h"

namespace PartnerAi
{
namespace
{
// The abilities are on the Gameplay tab and listed on the Difficulty screen's custom page too (one value)
const char* const Tab = "Gameplay";
const char* const AlsoTab = "Difficulty";
const char* const Group = "Partner AI";
const char* const ModeLabels[] = {"Original", "Improved", nullptr};
const char* const OffOn[] = {"Off", "On", nullptr};
const char* const KeyItemLabels[] = {"Left to you", "Partner keeps", "Hand to you", nullptr};
const char* const AggressionLabels[] = {"Defensive", "Balanced", "Aggressive", nullptr};
const char* const FollowLabels[] = {"Close", "Normal", "Far", nullptr};

int g_mode = -1, g_fold = -1, g_keyItems = -1, g_healing = -1, g_share = -1, g_doors = -1, g_weapons = -1, g_aggression = -1,
    g_follow = -1, g_commands = -1;

bool On(int row) { return ModSettings::Choice(row) != 0; }
bool ImprovedChosen() { return g_mode >= 0 && ModSettings::Choice(g_mode) != 0; }
// The abilities folded under "Advanced partner settings"
bool AdvancedShown() { return ImprovedChosen() && ModSettings::Shown(g_fold); }

int AddRow(const char* group, const char* name, const char* description, const char* const* choices, int initial, bool (*visible)())
{
    ModSettings::Row row{Tab, group, name, description, choices, initial};
    row.visible = visible;
    row.alsoTab = AlsoTab;
    return ModSettings::Add(row);
}
}

void AddSettings()
{
    g_mode = AddRow(Group, "Partner AI",
                    "Original: the game's own partners. Improved: better ones",
                    ModeLabels, 0, nullptr);
    g_aggression = AddRow(nullptr, "Partner aggression",
                          "How readily partners fight: only what attacks, or all", AggressionLabels, 1,
                          ImprovedChosen);
    g_follow = AddRow(nullptr, "Partner follow distance", "How far you can get before a partner comes back", FollowLabels, 1,
                      ImprovedChosen);
    g_keyItems = AddRow(nullptr, "Partners take key items",
                        "Story items a partner finds: leave, keep or hand over",
                        KeyItemLabels, 0, ImprovedChosen);
    g_fold = ModSettings::AddFold(Tab, nullptr, "Advanced partner settings", "Show or hide the switch for each ability", ImprovedChosen, AlsoTab);
    g_healing = AddRow(nullptr, "Partners heal themselves", "A hurt partner uses the recovery items it carries", OffOn, 1,
                       AdvancedShown);
    g_share = AddRow(nullptr, "Partners give you items",
                     "A partner gives you herbs when hurt, ammo when empty", OffOn, 1,
                     AdvancedShown);
    g_doors = AddRow(nullptr, "Partners follow via doors", "Partners follow you through doors (never locked ones)", OffOn, 1,
                     AdvancedShown);
    g_weapons = AddRow(nullptr, "Partners use their guns", "Partners take out a gun, reload, and fire at once", OffOn,
                       1, AdvancedShown);
    g_commands = AddRow(nullptr, "Partners obey your calls", "Partners answer Go!, This way! and Help me!", OffOn, 1,
                        AdvancedShown);
}

bool Improved() { return ImprovedChosen(); }

Policy CurrentPolicy()
{
    Policy p;
    p.keyItems = static_cast<KeyItems>(ModSettings::Choice(g_keyItems));
    p.useHealing = On(g_healing);
    p.shareItems = On(g_share);
    p.openDoors = On(g_doors);
    p.useWeapons = On(g_weapons);
    p.aggression = static_cast<Aggression>(ModSettings::Choice(g_aggression));
    p.follow = static_cast<FollowDistance>(ModSettings::Choice(g_follow));
    p.obeyCommands = On(g_commands);
    return p;
}
}
