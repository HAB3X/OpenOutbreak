// Resident Evil 4's room objects in Outbreak, used as RE4 has them used: an object the Studio put in a room (an RE4 model as one
// of the room model's objects) gets trigger areas from the Studio's build (tools/bh_studio.py, re4_object_areas): script zones
// (tag 12) whose field 12 is a mark, field 13 the object's number, the fields after it what RE4 does with it, and field 41 where
// its wall triangles are (counted from the end of the room's walls file). Outbreak has no part that runs them, so this does:
// once a frame it looks through the room's trigger areas for those marks.
// - A door (re4_doors.cpp) swings open as RE4's does when the player presses the action key beside it, and shut again when
//   nobody is near. The game draws each room object with its matrix from a table and writes it again only now and then, so a
//   moving door's matrix is written every frame (docs/research/interactions.md has the evidence).
// - A window (re4_windows.cpp) is gone through as RE4's ExeWindowEvent does: the player put at the window and moved by Leon's
//   motion's travel to the other side.
// Every character plays RE4's own motions for them, the men Leon's and the women Ada's, put in each one's motion banks by the
// build (tools/guest/re4_player_motion.py); a window and a rack have an area for each body, as Leon and Ada go over a window and
// push differently far. The player is held still while using one, as RE4 holds Leon until his motion ends: no moving, aiming or
// attacking.
// Single play only.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Re4Objects
{
struct Layout
{
    uint32_t playMode;        // u8: 0 single play
    uint32_t areaList;        // u32: the room's first trigger area (a list)
    uint32_t objectMatrices;  // the room objects' matrices, 64 bytes each, by object number
    uint32_t walls;           // u32: the room's walls file's cell table as loaded (w0NNMM00.bin's +40: tools/bh_collision.py)
    uint32_t ground;          // u32: the room's ground file's cell table as loaded (g0NNMM00.bin's +40; the game makes its lists'
                              // offsets into addresses); people stand at its triangles' y (the bar's floor behind the counter is at
                              // y 20, and Kevin stands at 20 there)
    uint32_t player;          // the player's character record
    uint32_t playerX, playerY, playerZ;   // floats in that record (y up)
    uint32_t characters, characterSize, characterCount;   // the characters' records (the player's the first)
    uint32_t enemies, enemySize, enemyCount;              // the enemies' records
    uint32_t active, room;    // in either record: u8 in use, s16 the room it is in
    uint32_t currentRoom;     // s16: the room being played
    uint32_t facing;          // u16 in a character's record: its facing (65536 a turn; 0 faces +z, 16384 +x)
    uint32_t id;              // u8 in a character's record: its slot (0 the player's, then the partners')
    uint32_t character;       // u8 in a character's record: which character (0 Kevin ... 7 Cindy, Parts::Characters)
    uint32_t motionIds;       // s16 in a character's record: the lower body's motion id, the upper's 32 bytes on
    uint32_t motionFrame;     // float in a character's record: the lower body's motion's frame, the upper's 32 bytes on
    uint32_t motionBanks;     // u32s in a character's record: the motion banks (the action table's bank picks one)
    uint32_t startMotion;     // the game's motion start (the record, a bank, the motion id, the half; f12, f13)
    uint32_t blendScale;      // u8 at gp + this: the set-action code's blend scale (f13 = 10 x it)
    uint32_t pressed;         // u32 in that record: this frame's new presses
    uint32_t held;            // u32 in that record: the buttons held
    uint32_t sticks;          // in that record: the left and right sticks, 8 bytes each (u16 push, u16 angle, then x and y)
    uint32_t actionButton;    // the action key's bit in them
    uint32_t cancelButton;    // the cancel key's bit in them
    uint32_t flags;           // the scripts' first flag bank (FlagOp's and IfFlagAB's): a bit a flag, flag n in the word n >> 5
    uint32_t frameCounter;    // u32: the game's frame counter
};

extern const Layout File1;

void Use(const Layout& layout);
// The ground's height under (x, z) of the room being played, the highest at most `above` over y (centimetres); false when there's
// no ground there (the ground file: tools/bh_collision.py, Layout::ground)
bool GroundHeight(float x, float y, float z, float above, float& height);
// Once a frame, after the game's frame
void Frame(Ps2Cpu* c);
// A character's control step (a0 its record), right after its pad is copied in: the player's buttons taken away while he uses
// an object, then `original`
void ControlStep(Ps2Cpu* c, Ps2Function original);
// An Outbreak zombie's frame (game 0x664290, a0 its record; chained after src/re4_enemies.cpp's, which runs the RE4 enemies'
// own): `original`, then RE4's enemy rule at a closed RE4 door in front of it (em10DoorOpenCk): it's opened away from the zombie
void ZombieFrame(Ps2Cpu* c, Ps2Function original);

// For the enemies (src/re4_enemies.cpp): the RE4 doors and windows of the room being played, as they were last frame, and
// RE4's way of an enemy opening a door. Positions are the room's (Outbreak's centimetres), facings radians (0 facing +z).
namespace Doors
{
struct DoorView
{
    int object;               // its room object number (the handle for KickOpen)
    float hingeX, hingeZ;     // its hinge (the model's origin); the leaf runs from it along the door's -x
    float hingeY;             // ... and its foot's height
    float facing;             // the closed door's +z (RE4's base_dir)
    float width;              // the leaf's (cm)
    int state;                // as RE4's cEmDoor::ckOpen: 0 it can be opened, 1 it's open (or opening)
};
// Up to `most` doors into `out`; how many
int RoomDoors(DoorView* out, int most);
// cEmDoor::setOpen from an enemy at (x, z): kicked or bashed open away from it (emDoor_R1_Open: its sound, a quarter turn by
// pi/6 a frame from its front, pi/7 from its back, a shake, then open and closing again when nobody is near); false when it
// isn't closed
bool KickOpen(int object, float x, float z);
// cEmDoor::setShock from an enemy at (x, z): a blow that doesn't open it (emDoor_R1_Shock: its sound, rattled about its closed
// facing for 7 frames by pi/128 to pi/64 either way); false when it isn't closed
bool Shock(int object, float x, float z);
}

namespace Windows
{
struct WindowView
{
    int object;
    float x, z;               // its origin (the sill's middle; 100 cm over the floor in the Studio)
    float y;                  // ... and its height
    float facing;             // its +z
    float halfWidth;          // its opening's half width (cm: half of RE4's sizeX)
    bool passable;            // RE4's ChkWindow for an enemy: always, as the windows placed are broken (WindowData's field 1)
    float sideX[2], sideZ[2]; // a place on each side (its -z side first): RE4's PlFancePos, 400 mm out from it
};
int RoomWindows(WindowView* out, int most);
// An enemy climbing through the window this frame (RE4 lets an enemy by the window's own collision): its wall is out of the way
// until a frame after the last frame this is called
void EnemyThrough(int object);
}
}
