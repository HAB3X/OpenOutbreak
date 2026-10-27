// Resident Evil 4's breakable boxes (re4_box.h)
#include "re4_box.h"

#include "re4_snake.h"

#include <cmath>

namespace re4
{
namespace
{
// emBoxSetBreak's sounds (block 1, pl00.snd): a box's, a barrel's
constexpr int SoundBox = 0x1A, SoundBarrel = 0x3C;
// emBoxDmCk's near shotgun: within 6 m (squared)
constexpr float Near6m2 = 36000000.0f;
constexpr int MostNear = 16;
constexpr float PushApart = 300.0f;
}  // namespace

Vec3 Box::Size() const
{
    // SetBox's sizes by type (millimetres: x, y, z), halved
    switch (type)
    {
    case 1: return {225.0f, 300.0f, 500.0f};
    case 3: return {330.0f, 625.0f, 330.0f};
    case 5: return {315.0f, 625.0f, 315.0f};
    default: return {100.0f, 175.0f, 275.0f};
    }
}

void Box::Step(World& world, Vec3& travel)
{
    // standing, SetBox's 1000 hit points (the game's damage undone); broken, none
    (void)world;
    if (hp > 0)
        hp = 1000;
    travel = {};
}

void Box::Hit(World& world, const re4::Hit& hit)
{
    // emBoxDmCk: 0x14, the incendiary (0x16), the flash (0x17), 0x2A and the mine (0xE) do nothing; a handgun's, the knife's
    // (0x10), a rifle's, the TMP's, a shotgun's from over 6 m take 1000, the rest 9999. Its life gone (any hit but those), it
    // breaks: by a near shotgun as by a blast (kind 1), by the heavy ones as by a blow (2), else as by a shot (0)
    if (hp <= 0)
        return;
    hp = 1000;
    int w = hit.weapon;
    if (w == 0x14 || w == 0x16 || w == 0x17 || w == 0x2A || w == 0xE)
        return;
    bool shotgun = w == 7 || w == 8 || w == 0x21;
    bool heavy = w == 5 || w == 6 || w == 0xD || w == 0xF || w == 0x12 || w == 0x13 || w == 0x29 || w == 0x2C || w == 0x2D;
    int damage = heavy || (shotgun && hit.distance2 <= Near6m2) ? 9999 : 1000;
    hp -= damage;
    if (hp <= 0)
        Break(world, heavy ? 2 : shotgun && hit.distance2 <= Near6m2 ? 1 : 0);
}

void Box::Break(World& world, int kind)
{
    // emBoxSetBreak: gone, its type's sound, the snake inside it let out (RE4's room code: the box's etc flag), its item
    (void)kind;
    hp = 0;
    Vec3 at = place;
    world.Sound(1, Barrel() ? SoundBarrel : SoundBox, &at);
    Enemy* near[MostNear];
    // (inside it: within its half diagonal and the push the game's collision gives two records standing in each other, 300 mm,
    // measured: a snake put in a small box stood 390 mm from it)
    Vec3 half = Size();
    float reach = std::hypot(half[0], half[2]) + PushApart;
    int count = world.Near(*this, reach, near, MostNear);
    for (int i = 0; i < count; i++)
        if (Snake* snake = dynamic_cast<Snake*>(near[i]))
            snake->Release();
    if (item >= 0)
        world.DropItem(item, itemCount, place);
}
}  // namespace re4
