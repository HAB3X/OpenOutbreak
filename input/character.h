// What the game's side says of our character in one number, for input/remember.h.
#pragma once

enum {
    CHARACTER_CAN_OPEN = 1,          // the inventory and the map would open now
    CHARACTER_COULD_STAND = 2,       // it walks, runs or aims, and would stand if everything were let go
    CHARACTER_IS_READY = 4,          // the weapon is held still, so that a shot can be taken
    CHARACTER_CAN_LOAD = 8,          // it stands, with a weapon in hand that is not full and something to load it with
    CHARACTER_LOADS = 16,            // it is loading
    CHARACTER_CAN_TURN = 32,         // the game would take a quick turn now
    CHARACTER_STAGE = 8,             // from this bit on: how far it is in its step. It begins again after a shot
};
