// Resident Evil 4's doors in Outbreak: a door the Studio put in a room (an RE4 door model as one of the room model's objects)
// swings open as RE4's does when the player presses the action key beside it.
//
// The Studio's build gives each such door a trigger area (tools/bh_studio.py, re4_door_areas): a script zone (tag 12) whose
// field 12 is a mark, field 13 the door's object number and the fields after it RE4's door-open motion as turns about the
// door's hinge, and field 41 where the door's wall triangles are (counted from the end of the room's walls file: closed, open
// one way, open the other; the open ones stand parked below the room). Outbreak has no part that swings a new object, so this does: once a frame it looks through the room's trigger
// areas for those marks and, for a door being opened or open, writes the object's matrix every frame (the game draws each room
// object with its matrix from a table, and writes it again only now and then: docs/research/interactions.md has the evidence).
// Kevin opening one plays Leon's door-open motion, put in his motion banks by the build (tools/guest/re4_player_motion.py),
// stepping to the door and turning to it as Leon does. The player is held still while a door opens, as RE4's plemDoorOpen
// holds Leon until his motion ends: no moving, aiming or attacking.
// Single play only.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Re4Doors
{
struct Layout
{
    uint32_t playMode;        // u8: 0 single play
    uint32_t areaList;        // u32: the room's first trigger area (a list)
    uint32_t objectMatrices;  // the room objects' matrices, 64 bytes each, by object number
    uint32_t walls;           // u32: the room's walls file as loaded (w0NNMM00.bin: tools/bh_collision.py)
    uint32_t player;          // the player's character record
    uint32_t playerX, playerZ;   // floats in that record
    uint32_t characters, characterSize, characterCount;   // the characters' records (the player's the first)
    uint32_t enemies, enemySize, enemyCount;              // the enemies' records
    uint32_t active, room;    // in either record: u8 in use, s16 the room it is in
    uint32_t currentRoom;     // s16: the room being played
    uint32_t facing;          // u16 in a character's record: its facing (65536 a turn; 0 faces +z, 16384 +x)
    uint32_t id;              // u8 in a character's record: which character (0 Kevin)
    uint32_t motionIds;       // s16 in a character's record: the lower body's motion id, the upper's 32 bytes on
    uint32_t motionBanks;     // u32s in a character's record: the motion banks (the action table's bank picks one)
    uint32_t startMotion;     // the game's motion start (the record, a bank, the motion id, the half; f12, f13)
    uint32_t blendScale;      // u8 at gp + this: the set-action code's blend scale (f13 = 10 x it)
    uint32_t pressed;         // u32 in that record: this frame's new presses
    uint32_t held;            // u32 in that record: the buttons held
    uint32_t sticks;          // in that record: the left and right sticks, 8 bytes each (u16 push, u16 angle, then x and y)
    uint32_t actionButton;    // the action key's bit in them
};

extern const Layout File1;

void Use(const Layout& layout);
// Once a frame, after the game's frame
void Frame(Ps2Cpu* c);
// A character's control step (a0 its record), right after its pad is copied in: the player's buttons taken away while a door
// he opened is opening, then `original`
void ControlStep(Ps2Cpu* c, Ps2Function original);
}
