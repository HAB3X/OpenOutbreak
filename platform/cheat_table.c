#include "cheat_table.h"

const char *const cheat_group_names[CHEAT_GROUPS] = {"Player", "Items", "Enemies", "Partners", "Go To", "World"};

const CheatRow cheat_rows[CHEATS] = {
    [CHEAT_GOD] = {CHEATS_FOR_PLAYER, IS_SWITCH, "God Mode", "god", "Nothing can hurt you", 0},
    [CHEAT_HEAL] = {CHEATS_FOR_PLAYER, IS_DONE_ONCE, "Full Health", "heal", "Heals you, and stops bleeding and poison", 0},
    [CHEAT_NO_VIRUS] = {CHEATS_FOR_PLAYER, IS_SWITCH, "No Virus", "novirus", "Your infection stays at zero", 0},
    [CHEAT_ONE_HIT] = {CHEATS_FOR_PLAYER, IS_SWITCH, "One-Hit Kills", "onehit", "Every hit kills an enemy", 0},
    [CHEAT_INVISIBLE] = {CHEATS_FOR_PLAYER, IS_SWITCH, "Invisible to Enemies", "invisible", "Enemies do not notice you", 0},
    [CHEAT_NO_WALLS] = {CHEATS_FOR_PLAYER, IS_SWITCH, "Walk Through Walls", "noclip", "Walls and things do not stop you", 0},
    [CHEAT_GIVE] = {CHEATS_WITH_ITEMS, NEEDS_ITEM, "Give Item", "give", "Into your pockets, or on the floor when they are full", 0},
    [CHEAT_DROP] = {CHEATS_WITH_ITEMS, NEEDS_ITEM, "Put on Floor", "drop", "In front of you", 0},
    [CHEAT_AMMO] = {CHEATS_WITH_ITEMS, IS_SWITCH, "Never Out of Ammo", "ammo", "Shots use up no rounds", 0},
    [CHEAT_NO_WEAR] = {CHEATS_WITH_ITEMS, IS_SWITCH, "Weapons Don't Break", "nobreak", "Pipes, bats and the like last forever", 0},
    [CHEAT_FILL] = {CHEATS_WITH_ITEMS, IS_DONE_ONCE, "Fill Ammo", "fill", "All you carry is full again", 0},
    [CHEAT_CLEAR_ITEMS] = {CHEATS_WITH_ITEMS, IS_DONE_ONCE, "Clear Items", "clear items", "Takes away what cheats put on the floor", 0},
    [CHEAT_SPAWN] = {CHEATS_WITH_ENEMIES, NEEDS_ENEMY, "Spawn", "spawn", "Any enemy of this game. Add a number for more, like zombie 3", 0},
    [CHEAT_SPAWN_FRIEND] = {CHEATS_WITH_ENEMIES, NEEDS_ENEMY, "Spawn Friend", "friend", "An enemy that fights for you", 0},
    [CHEAT_SPAWN_ALONE] = {CHEATS_WITH_ENEMIES, NEEDS_ENEMY, "Spawn on Its Own", "stray", "An enemy that minds nobody", 0},
    [CHEAT_KILL_ALL] = {CHEATS_WITH_ENEMIES, IS_DONE_ONCE, "Kill All Here", "kill all", "Every enemy in this room", 0},
    [CHEAT_FREEZE] = {CHEATS_WITH_ENEMIES, IS_SWITCH, "Freeze", "freeze", "Enemies stand still", 0},
    [CHEAT_PERSON] = {CHEATS_WITH_PARTNERS, NEEDS_STRANGER, "Spawn Person", "person", "A special character stands by", 0},
    [CHEAT_HEAL_ALL] = {CHEATS_WITH_PARTNERS, IS_DONE_ONCE, "Heal All", "heal all", "You and your partners", 0},
    [CHEAT_PARTNERS_GOD] = {CHEATS_WITH_PARTNERS, IS_SWITCH, "Make Them Invincible", "god partners", "Nothing can hurt your partners", 0},
    [CHEAT_BRING_ALL] = {CHEATS_FOR_WAYS, IS_DONE_ONCE, "Bring Everyone Here", "bring all", "Partners in this room come to you", 0},
    [CHEAT_GO_TO] = {CHEATS_FOR_WAYS, NEEDS_PLACE, "Room or Partner", "goto", "A room of this scenario, or a partner in this room", 0},
    [CHEAT_STOP_CLOCK] = {CHEATS_IN_WORLD, IS_SWITCH, "Stop the Clock", "stop clock", "Countdowns stand still", 0},
    [CHEAT_MORE_TIME] = {CHEATS_IN_WORLD, TAKES_NUMBER, "Add Minutes", "time", "To a countdown that runs", 5},
};
