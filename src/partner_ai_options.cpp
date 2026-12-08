#include "partner_ai_options.h"

#include "mod_settings.h"

namespace PartnerAi
{
namespace
{
const char* const Tab = "Difficulty";
const char* const Group = "Partner AI";
const char* const ModeLabels[] = {"Original", "Improved", nullptr};
const char* const OffOn[] = {"Off", "On", nullptr};
const char* const KeyItemLabels[] = {"Left to you", "Partner keeps", "Hand to you", nullptr};
const char* const AggressionLabels[] = {"Defensive", "Balanced", "Aggressive", nullptr};
const char* const FollowLabels[] = {"Close", "Normal", "Far", nullptr};

int g_mode = -1, g_keyItems = -1, g_healing = -1, g_share = -1, g_doors = -1, g_weapons = -1, g_aggression = -1, g_follow = -1,
    g_commands = -1;

bool On(int row) { return ModSettings::Choice(row) != 0; }
}

void AddSettings()
{
    g_mode = ModSettings::Add({Tab, Group, "Partner AI",
                               "Original: the game's own partners, untouched. Improved: partners that stay with you, fight what threatens you and "
                               "use the abilities below",
                               ModeLabels, 0});
    g_keyItems = ModSettings::Add({Tab, nullptr, "Partners take key items",
                                   "Keys and other story items a partner finds: left for you, kept by the partner (as the game's own do), or "
                                   "picked up and handed to you when beside you",
                                   KeyItemLabels, 0});
    g_healing = ModSettings::Add({Tab, nullptr, "Partners heal themselves", "A hurt partner uses the recovery items it carries, and looks over its items now and then", OffOn, 1});
    g_share = ModSettings::Add({Tab, nullptr, "Partners give you items",
                                "A partner beside you gives you a recovery item when you are hurt, and ammunition when your gun is nearly empty",
                                OffOn, 1});
    g_doors = ModSettings::Add({Tab, nullptr, "Partners follow via doors", "Partners follow you through doors into the next room (locked doors stay shut)", OffOn, 1});
    g_weapons = ModSettings::Add({Tab, nullptr, "Partners use their guns", "Partners take out the loaded gun they carry, reload, and fire at once at what is on you", OffOn, 1});
    g_aggression = ModSettings::Add({Tab, nullptr, "Partner aggression",
                                     "Defensive: fight only what is after you or them. Balanced. Aggressive: take on every enemy about",
                                     AggressionLabels, 1});
    g_follow = ModSettings::Add({Tab, nullptr, "Partner follow distance", "How far a partner lets you get before coming back, and how close it stays", FollowLabels, 1});
    g_commands = ModSettings::Add({Tab, nullptr, "Partners obey your calls", "Partners answer Go!, This way!, Help me! and being called by name", OffOn, 1});
}

bool Improved() { return g_mode >= 0 && ModSettings::Choice(g_mode) != 0; }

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
