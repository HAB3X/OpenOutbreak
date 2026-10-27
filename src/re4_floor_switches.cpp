// Resident Evil 4's floor switches in Outbreak (re4_objects.h): r212's plates, pressed while a character or a pushed rack stands on
// one, and a flag of the Studio's rules set for good once every plate of the room with that flag is pressed at once
#include "re4_objects_parts.h"

#include "ps2/recomp.h"

#include <array>
#include <cstdio>
#include <cstring>

namespace Re4Objects::FloorSwitches
{
namespace
{
using namespace Parts;

// A floor switch's area (tools/bh_studio.py's FLOOR_SWITCH_MARK and the fields after it): 13 the plate's object, 14 the flag set
// once every plate with it is pressed at once (0 none), 15 how far a pressed plate sinks (mm), 16 the area's height over its
// floor (mm), 17 its floor (the room's y, a float), 37 and 38 its step's triangle count and where they start in the ground file
// (counted from its end: the plate's top and the ramps up to it, its top sunk with the plate), 39 and 40 the sounds pressed and
// let go (sound words)
constexpr int MostRacksOn = 8;

struct Plate
{
    bool known = false;         // its matrix read from the game's table
    bool moved = false;         // sunk once (then written every frame: the game writes it again now and then)
    float m[16] = {};           // its matrix as placed (up)
    int flag = 0;
    bool pressed = false;       // r212_work's hitOld bit
    int racksOn[MostRacksOn] = {};     // the racks on it (sunk with it), objects
    int rackCount = 0;
};

std::array<Plate, MaxObjects> g_plates;

float FloatField(uint32_t area, int number)
{
    uint32_t w = static_cast<uint32_t>(Field(area, number));
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// areaHitCheck_xz4: a place in the area's quad, from 100 mm under its floor (a rack sunk with its plate stays on it) to below its
// height over it
constexpr float UnderFloor = 10.0f;

bool OnIt(uint32_t area, float x, float y, float z)
{
    float floor = FloatField(area, 17), height = static_cast<float>(Field(area, 16)) / 10.0f;
    return y + UnderFloor >= floor && y < floor + height && Inside(area, x, z);
}

struct RacksOn
{
    uint32_t area;
    int objects[MostRacksOn];
    int count;
};

bool Holds(const int* objects, int count, int object)
{
    for (int k = 0; k < count; k++)
    {
        if (objects[k] == object)
        {
            return true;
        }
    }
    return false;
}

// r212_Puzzle: every plate of the room with the flag pressed at once (the ones run this frame and the others as they were last)
bool AllPressed(int flag)
{
    for (const Plate& plate : g_plates)
    {
        if (plate.known && plate.flag == flag && !plate.pressed)
        {
            return false;
        }
    }
    return true;
}
}

void Reset() { g_plates.fill(Plate{}); }

void Area(Ps2Cpu*, uint32_t area, const Input&)
{
    int object = Field(area, 13);
    if (object < 0 || object >= MaxObjects)
    {
        return;
    }
    Plate& plate = g_plates[static_cast<size_t>(object)];
    if (!plate.known)
    {
        ReadMatrix(static_cast<uint32_t>(object), plate.m);
        plate.flag = Field(area, 14);
        plate.known = true;
    }
    // r212_SetSwitchInfo: pressed by the player or Ashley (here the player and the partners) or a rack in its area
    const Layout& game = Game();
    int slot = -1;        // the first character on it (its slot: 0 the player)
    EachBody([&](uint32_t record, bool isCharacter) {
        if (isCharacter && slot < 0 && OnIt(area, ReadFloat(record + game.playerX), ReadFloat(record + game.playerY), ReadFloat(record + game.playerZ)))
        {
            slot = rd8(record + game.id);
        }
    });
    RacksOn on = {.area = area, .objects = {}, .count = 0};
    Racks::EachRack(
        [](int rack, float x, float y, float z, void* context) {
            auto& racks = *static_cast<RacksOn*>(context);
            if (racks.count < MostRacksOn && OnIt(racks.area, x, y, z))
            {
                racks.objects[racks.count++] = rack;
            }
        },
        &on);
    bool pressed = slot >= 0 || on.count > 0;
    // a plate pressed sinks at once with its sound, and rises again with the other when let go; a rack sinks and rises with the
    // plate it comes onto or leaves (r212 lowers its statues by the plate's 60 mm)
    float sink = static_cast<float>(Field(area, 15)) / 10.0f;
    float place[2] = {plate.m[12], plate.m[14]};
    if (pressed != plate.pressed)
    {
        plate.pressed = pressed;
        plate.moved = true;
        if (Field(area, 38) > 0)
        {
            MoveGroundTop(Field(area, 38), Field(area, 37), pressed ? -sink : sink);
        }
        PlaySound(Field(area, pressed ? 39 : 40), place);
        if (Logging())
        {
            if (pressed)
            {
                fprintf(stderr, "re4 floor switches: object %d pressed (%s %d)\n", object, slot >= 0 ? "the character in slot" : "rack",
                        slot >= 0 ? slot : on.objects[0]);
            }
            else
            {
                fprintf(stderr, "re4 floor switches: object %d let go\n", object);
            }
        }
    }
    for (int k = 0; k < on.count; k++)
    {
        if (!Holds(plate.racksOn, plate.rackCount, on.objects[k]))
        {
            Racks::Sink(on.objects[k], sink);
        }
    }
    for (int k = 0; k < plate.rackCount; k++)
    {
        if (!Holds(on.objects, on.count, plate.racksOn[k]))
        {
            Racks::Sink(plate.racksOn[k], -sink);
        }
    }
    std::memcpy(plate.racksOn, on.objects, sizeof(plate.racksOn));
    plate.rackCount = on.count;
    if (plate.flag > 0 && plate.pressed && AllPressed(plate.flag))
    {
        // RsfSet: for good (the flag isn't cleared when they're let go)
        SetFlag(plate.flag);
    }
    if (plate.moved)
    {
        float m[16];
        std::memcpy(m, plate.m, sizeof(m));
        m[13] -= plate.pressed ? sink : 0.0f;
        WriteMatrix(static_cast<uint32_t>(object), m);
    }
}
}
