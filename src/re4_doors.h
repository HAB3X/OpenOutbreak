// Resident Evil 4's doors in Outbreak: a door the Studio put in a room (an RE4 door model as one of the room model's objects)
// swings open as RE4's does when the player presses the action key beside it.
//
// The Studio's build gives each such door a trigger area (tools/bh_studio.py, re4_door_areas): a script zone (tag 12) whose
// field 12 is a mark, field 13 the door's object number and the fields after it RE4's door-open motion as turns about the
// door's hinge. Outbreak has no part that swings a new object, so this does: once a frame it looks through the room's trigger
// areas for those marks and, for a door being opened or open, writes the object's matrix every frame (the game draws each room
// object with its matrix from a table, and writes it again only now and then: docs/research/interactions.md has the evidence).
// Single play only.
#pragma once

#include <cstdint>

namespace Re4Doors
{
struct Layout
{
    uint32_t playMode;        // u8: 0 single play
    uint32_t areaList;        // u32: the room's first trigger area (a list)
    uint32_t objectMatrices;  // the room objects' matrices, 64 bytes each, by object number
    uint32_t player;          // the player's character record
    uint32_t playerX, playerZ;   // floats in that record
    uint32_t pressed;         // u32 in that record: this frame's new presses
    uint32_t actionButton;    // the action key's bit in them
};

extern const Layout File1;

void Use(const Layout& layout);
// Once a frame, after the game's frame
void Frame();
}
