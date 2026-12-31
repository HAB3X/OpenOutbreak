/* The cheats, for the game's side and for the PC's. What each is called, its code and its line of help stand once: platform/cheat_table.c. */
#ifndef CHEAT_NAMES_H
#define CHEAT_NAMES_H

typedef enum Cheat {
    CHEAT_GOD, CHEAT_HEAL, CHEAT_NO_VIRUS, CHEAT_ONE_HIT, CHEAT_INVISIBLE, CHEAT_NO_WALLS,
    CHEAT_GIVE, CHEAT_DROP, CHEAT_AMMO, CHEAT_NO_WEAR, CHEAT_FILL, CHEAT_CLEAR_ITEMS,
    CHEAT_SPAWN, CHEAT_SPAWN_FRIEND, CHEAT_SPAWN_ALONE, CHEAT_KILL_ALL, CHEAT_FREEZE, CHEAT_PERSON,
    CHEAT_HEAL_ALL, CHEAT_PARTNERS_GOD, CHEAT_BRING_ALL, CHEAT_GO_TO,
    CHEAT_STOP_CLOCK, CHEAT_MORE_TIME,
    CHEATS
} Cheat;

/* What the game answers */
typedef enum CheatAnswer { CHEAT_WAS_DONE, CHEAT_ON_THE_FLOOR, CHEAT_NO_PLACE, CHEAT_NOBODY, CHEAT_NO_CLOCK, CHEAT_REST_LEFT, CHEAT_ONLY_SOME, CHEAT_TOO_MANY, CHEAT_NOT_NOW, CHEAT_LEAVES, CHEAT_ANSWERS } CheatAnswer;

/* In place of one item: all of one class, as the game sorts them (ItemSlot_GetClass) */
enum { ALL_ITEMS = 1000, ALL_HEALING, ALL_WEAPONS, ALL_AMMUNITION, ALL_ENDS };

/* What Go To takes: a partner, by the number among the players, or this, the way in and the number of a room */
enum { CHEAT_ROOMS = 1 << 24 };

enum { CHEAT_NAME_ROOM = 40 };          /* a name of the game's with its end */

#endif
