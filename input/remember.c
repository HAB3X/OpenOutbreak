#include "remember.h"

#include <string.h>

enum { OPENERS = PAD_START | PAD_TRIANGLE, HALF_A_SECOND = 15, WEAPON_DOWN = 30, OPENS_WITHIN = 12, WEAPON_DRAWN = 30 };

static uint16_t buttons_before;                 // as the player had them
static uint16_t opener;                         // waits to be pressed
static int opener_steps, opening;                 // steps left to wait; steps left for the menu to come up
static struct { bool waits, tried; int steps, stage; } shot;
static struct { bool waits, tried; int steps; } load;
static struct { int waiting; bool down; } struggle;
static bool gave_fire;                          // the game has it down since the last step

void remember_nothing(void) {
    opener = 0;
    opening = 0;
    memset(&shot, 0, sizeof shot);
    memset(&load, 0, sizeof load);
    gave_fire = false;
    buttons_before = 0xFFFF;                    // what is held when play goes on was not pressed in it
}

// While the character is to stand still for it, nothing else gets through.
static bool open_menu(PadInput *pad, int32_t character, uint16_t pressed) {
    if (pressed & OPENERS && !(character & CHARACTER_CAN_OPEN)) {
        opener = pressed & OPENERS;
        // The game takes 18 steps to lower a weapon, and nothing opens before
        opener_steps = character & CHARACTER_COULD_STAND ? WEAPON_DOWN : HALF_A_SECOND;
    }
    if (opening) {
        // The map closes again at the button for running
        opening--;
        *pad = (PadInput){0, {0x80, 0x80, 0x80, 0x80}};
        return true;
    }
    if (!opener)
        return false;
    if (character & CHARACTER_CAN_OPEN) {
        *pad = (PadInput){opener, {0x80, 0x80, 0x80, 0x80}};
        opener = 0;
        opening = OPENS_WITHIN;
        return true;
    }
    bool stops = character & CHARACTER_COULD_STAND;
    if (stops)
        *pad = (PadInput){0, {0x80, 0x80, 0x80, 0x80}};
    pad->buttons &= (uint16_t)~OPENERS;
    if (--opener_steps == 0)
        opener = 0;
    return stops;
}

// One shot ahead and never more. Whether the game took a press shows a step later: then the weapon is not ready, or, when it was
// empty, begins to be held still again.
static void fire_when_ready(PadInput *pad, int32_t character, uint16_t fire, bool pressed) {
    bool is_ready = character & CHARACTER_IS_READY;
    int32_t stage = character >> CHARACTER_STAGE;
    if (!(pad->buttons & (PAD_R1 | PAD_R2))) {
        memset(&shot, 0, sizeof shot);
        gave_fire = pad->buttons & fire;
        return;
    }
    if (shot.tried && (!is_ready || stage < shot.stage))
        memset(&shot, 0, sizeof shot);
    if (pressed) {
        shot.waits = true;
        shot.tried = false;
        shot.steps = HALF_A_SECOND;
    }
    if (!shot.waits) {
        gave_fire = pad->buttons & fire;
        return;
    }
    // The game counts a press only after a step without the button
    bool now = is_ready && !gave_fire;
    pad->buttons = (uint16_t)(now ? pad->buttons | fire : pad->buttons & ~fire);
    shot.tried |= now;
    shot.stage = stage;
    gave_fire = now;
    if (is_ready && --shot.steps == 0)
        shot.waits = false;                     // the game will not have it: there is nothing to shoot with
}

// The key for loading, pressed while running or while the weapon is still being drawn, counts as soon as the character can load; held, it waits
// as long as it is held. The game sees a press only where the button was up the step before.
static void load_when_standing(PadInput *pad, int32_t character, bool pressed) {
    bool held = pad->buttons & PAD_L1;
    if (character & CHARACTER_LOADS || pad->buttons & (PAD_R1 | PAD_R2))
        load.waits = false;                     // it has begun; or the button has other work, with the weapon up
    if (pressed && !(character & CHARACTER_LOADS) && !(pad->buttons & (PAD_R1 | PAD_R2))) {
        load.waits = true;
        load.tried = false;
        load.steps = WEAPON_DRAWN;
    }
    if (!load.waits)
        return;
    load.tried = character & CHARACTER_CAN_LOAD && !load.tried;
    pad->buttons = (uint16_t)(load.tried ? pad->buttons | PAD_L1 : pad->buttons & ~PAD_L1);
    if (!held && --load.steps == 0)
        load.waits = false;
}

void remember_step(PadInput *pad, int32_t character, uint16_t fire) {
    uint16_t buttons = pad->buttons, pressed = buttons & ~buttons_before;
    buttons_before = buttons;
    memset(&struggle, 0, sizeof struggle);
    if (open_menu(pad, character, pressed))
        return;
    fire_when_ready(pad, character, fire, pressed & fire);
    load_when_standing(pad, character, pressed & PAD_L1);
}

void struggle_step(PadInput *pad, int presses, uint16_t button) {
    enum { FOR_ONE = 2, MOST_WAITING = 4 };
    struggle.waiting += presses * FOR_ONE;
    if (struggle.waiting > MOST_WAITING)
        struggle.waiting = MOST_WAITING;
    // A key that is held down is one press
    struggle.down = !struggle.down && struggle.waiting > 0;
    struggle.waiting -= struggle.down;
    pad->buttons = (uint16_t)(struggle.down ? pad->buttons | button : pad->buttons & ~button);
}
