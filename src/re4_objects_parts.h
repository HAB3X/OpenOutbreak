// Resident Evil 4's room objects in Outbreak (re4_objects.h): what the doors and windows share, and each one's part of the frame
#pragma once

#include "collision_ray.h"
#include "re4_objects.h"

#include <cstdint>

namespace Re4Objects::Parts
{
const Layout& Game();
bool Logging();
// Whether the player is using an object of any kind (held still)
bool AnyHolding();
// Whether an area of a kind with one area a body (WomanMark's) is the one for the player's body
bool ForPlayersBody(uint32_t area, uint32_t womanMark, uint32_t player);
// Sets or clears the scripts' flag `flag` (the Studio's rules test it)
void SetFlag(int flag);
void ClearFlag(int flag);
// Plays an RE4 sound named by an area's word (tools/guest/re4_sound.py's sound_word: its bank's code, the block << 12 and 0xFFF
// for pl00.snd or a room's number for its rNNN.snd, its number << 16; the frame it's played at, << 24, is the caller's), at the
// room's (x, z) or none (null)
void PlaySound(int32_t word, const float* place);
// The frame an area's sound word is played at
inline int SoundFrame(int32_t word) { return static_cast<int>(static_cast<uint32_t>(word) >> 24); }

constexpr float TwoPi = 6.28318531f;
constexpr int MaxObjects = 256;
// The characters, a character's record +0xB98 (Layout's character): 0 Kevin, 1 Mark, 2 Jim, 3 George, 4 David, 5 Alyssa, 6 Yoko, 7 Cindy.
// The men play Leon's RE4 motions and the women Ada's, put by the build in each one's own banks under the same ids
// (tools/guest/re4_player_motion.py's CHARACTERS), in the bank of their action table's motions (bank 2)
constexpr uint8_t Kevin = 0;      // (as a slot, Layout's id: 0 is the player's, whoever it is)
constexpr uint32_t Characters = 8;
constexpr uint32_t MotionBank = 2;
uint32_t Character(uint32_t record);
// Whether the character has RE4's motions in its banks (one of the eight)
inline bool HasMotions(uint32_t character) { return character < Characters; }
// Whether the character plays Ada's motions (Alyssa, Yoko, Cindy) rather than Leon's
inline bool IsWoman(uint32_t character) { return character >= 5 && character < Characters; }
// The character's motion id of its side of a Ganado's hold (re4_player_motion.py's GRAB_MOTIONS, in GRAB_ORDER): `which` 0
// strangled, 1 thrown, 2 kicking it off, 3 held from behind, 4 breaking free; 0 for none (no such hold, or no RE4 motions).
// Every character has them under the same ids: RE4 plays the same em10 motions for Leon and Ada (plem10_NeckHang, Backhold)
uint16_t HeldMotionId(uint32_t character, int which);
// The character's motion id of its side of a chainsaw Ganado's kills (re4_player_motion.py's CHAINSAW_MOTIONS, CHAINSAW_ORDER):
// `which` 0 struggling with the saw at the neck (em10's 0x101), 1 breaking free (0x102), 2 the overhead critical's decapitation
// (0x103), 3 the death when the mash fails (the body's own pack's 0x4C: Leon's or Ada's); 0 for none
uint16_t ChainsawMotionId(uint32_t character, int which);
// The character's side of a Colmillo's attack `which` (re4_player_motion.py's DOG_ORDER: pinned, bitten, throwing it off, killed,
// lashed); 0 for one without RE4 motions
uint16_t DogMotionId(uint32_t character, int which);
// The character's side of a Novistador's attack `which` (re4_player_motion.py's NOVISTADOR_ORDER: grabbed, tearing it off,
// bitten, tearing it off after the bite, killed, knocked down); 0 for one without RE4 motions
uint16_t NovistadorMotionId(uint32_t character, int which);
// The character's side of an Armadura's kick and its parasite's bite (re4_player_motion.py's ARMADURA_MOTION); 0 for one without
// RE4 motions
uint16_t ArmaduraMotionId(uint32_t character);
// where a wall that isn't there stands (its y, tools/bh_studio.py's DOOR_PARKED), out of everyone's way
constexpr float Parked = -10000.0f;

float ReadFloat(uint32_t at);
void WriteFloat(uint32_t at, float f);

// A trigger area's field (12 the first the runtime list keeps)
int32_t Field(uint32_t area, int number);
// The 16-bit value `i` of those packed two to a field from field `first`, the low half first
int16_t Half(uint32_t area, int first, int i);
// A value sampled every `step` frames from 0 and at `last` (`count` samples, `sample(i)` the ith), at `frame`: straight lines
// between the samples, the last held past `last`
template <typename Sample> float Sampled(int frame, int last, int step, int count, Sample sample)
{
    if (frame >= last)
    {
        return sample(count - 1);
    }
    int i = frame / step;
    int next = i + 1 < count - 1 ? (i + 1) * step : last;
    float t = static_cast<float>(frame - i * step) / static_cast<float>(next - i * step);
    return sample(i) + (sample(i + 1) - sample(i)) * t;
}
// Whether (x, z) is inside the area's quad
bool Inside(uint32_t area, float x, float z);
// The object's matrix in the game's table, read and written
void ReadMatrix(uint32_t object, float (&m)[16]);
void WriteMatrix(uint32_t object, const float (&m)[16]);
// Set `set` of 4 of an object's wall triangles (`first` counted from the end of the walls file: field 41) moved up or down by `by`
void MoveWalls(int32_t first, int set, float by);
// `count` of an object's wall triangles from `first` (as MoveWalls') moved across the room by (dx, dz), their planes with them
void ShiftWalls(int32_t first, int count, float dx, float dz);
// The top of `count` of an object's ground triangles from `first` (counted from the end of the ground file): their corners at
// the highest of them raised by `by` (centimetres; less than 0 lowers them), the others kept, the planes laid again (a raised
// step's top moving while its ramps keep their feet on the floor)
void MoveGroundTop(int32_t first, int count, float by);
// Whether the segment from (ax, az) to (bx, bz) at height y crosses a wall triangle of the room, other than the `skipCount` from
// `skipFirst` (an object's own)
bool WallBetween(float ax, float az, float bx, float bz, float y, int32_t skipFirst, int skipCount);
// The nearest crossing of a wall triangle by the segment from a to b (x, y, z), as the part of the way along it (0 to 1), or 2
// for none (the triangles other than the `skipCount` from `skipFirst`)
float WallCrossing(const float (&a)[3], const float (&b)[3], int32_t skipFirst = 0, int skipCount = 0);
// The same with where it crosses and the wall's normal facing a (CollisionRay::Cast on the walls file); false for none
bool WallHit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit, int32_t skipFirst = 0, int skipCount = 0);
// The same on the ground file's triangles (the floors, the stairs' slopes)
bool GroundHit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit);
// The room's walls file in the game's memory (its 40 byte header first), 0 when there's none
uint32_t WallsFile();
// The characters' and enemies' records in the room being played, `visit(record, isCharacter)` each
template <typename Visit> void EachBody(Visit visit)
{
    const Layout& game = Game();
    auto here = [&](uint32_t record) {
        return rd8(record + game.active) != 0 && static_cast<int16_t>(rd16(record + game.room)) == static_cast<int16_t>(rd16(game.currentRoom));
    };
    for (uint32_t n = 0; n < game.characterCount; n++)
    {
        uint32_t record = game.characters + game.characterSize * n;
        if (here(record))
        {
            visit(record, true);
        }
    }
    for (uint32_t n = 0; n < game.enemyCount; n++)
    {
        uint32_t record = game.enemies + game.enemySize * n;
        if (here(record))
        {
            visit(record, false);
        }
    }
}
// A character's facing (radians, 0 facing +z), read and set
float Facing(uint32_t record);
void SetFacing(uint32_t record, float radians);

// One of the RE4 motions in a character's banks played by the character: its own motions saved before and started again after
// (the game doesn't start them again itself)
struct PlayerMotion
{
    bool playing = false;
    uint16_t id = 0;
    uint16_t saved[2] = {};
    void Start(Ps2Cpu* c, uint32_t record, uint16_t motion);
    // Whether it's still his motion (he can be made to move, or be hit)
    bool Still(uint32_t record) const;
    // Its frame set (Outbreak's frames), both halves of his body: played at a speed of one's own
    void SetFrame(uint32_t record, float frame) const;
    void Finish(Ps2Cpu* c, uint32_t record);
};

// The player and his presses this frame: the action key newly pressed, and held (as his pad had it before ControlStep took it
// away from him while he uses an object)
struct Input
{
    uint32_t player;
    float x, z;
    bool action;
    bool actionHeld;
    bool cancel;
};
}

// Each kind's part: forget the objects (a new room), run one of its trigger areas, and whether the player is using one
namespace Re4Objects::Doors
{
constexpr uint32_t Mark = 0x52453444;     // tools/bh_studio.py's DOOR_MARK
// An enemy (its record) at the doors: RE4's em10DoorOpenCk, a closed door in front of it opened away from it
void EnemyAt(uint32_t record);
void Reset();
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
bool Holding();
}

namespace Re4Objects::Racks
{
constexpr uint32_t Mark = 0x52453452;     // tools/bh_studio.py's RACK_MARKS: the men's area (Leon's push)
constexpr uint32_t WomanMark = 0x52453472; // and the women's (Ada's): each rack has both, the player's body's is run
void Reset();
// The racks of the room met so far (their areas run): `visit(object, x, y, z)` each, where it stands (the room's centimetres)
void EachRack(void (*visit)(int object, float x, float y, float z, void* context), void* context);
// The rack lowered by `by` (centimetres; less than 0 raises it): r212's statues sink with the floor switch they stand on
void Sink(int object, float by);
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
bool Holding();
}

namespace Re4Objects::Cranks
{
constexpr uint32_t Mark = 0x5245344B;     // tools/bh_studio.py's CRANK_MARK
constexpr uint32_t CameraMark = 0x52453456;   // and CRANK_CAMERA_MARK: a crank's camera (its area found each frame)
void Camera(uint32_t area);
void Reset();
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
bool Holding();
}

namespace Re4Objects::Levers
{
constexpr uint32_t Mark = 0x5245344C;     // tools/bh_studio.py's LEVER_MARK
void Reset();
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
}

namespace Re4Objects::FloorSwitches
{
constexpr uint32_t Mark = 0x52453450;     // tools/bh_studio.py's FLOOR_SWITCH_MARK
void Reset();
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
}

namespace Re4Objects::Windows
{
constexpr uint32_t Mark = 0x52453457;     // tools/bh_studio.py's WINDOW_MARKS: the men's area (Leon's jump)
constexpr uint32_t WomanMark = 0x52453477; // and the women's (Ada's): each window has both, the player's body's is run
void Reset();
void Area(Ps2Cpu* c, uint32_t area, const Parts::Input& input);
bool Holding();
}
