// An RE4 enemy's brain as the game runs one in an enemy record (src/re4_enemies.h): what every RE4 module's brain is to the
// runtime, whatever its own routines (cEm's work: its place, facing, life, r_no, its motion and the bones it poses). The
// em10 Ganado (re4_ganado.h) is one; each other module ported is another.
//
// Why an abstract class and not a std::variant of the brains: the runtime treats every brain alike (a frame, a hit, its
// pose), and a module ported adds a class and a line to MakeEnemy without the runtime's every use site learning its type.
// The few Ganado-only questions (another Ganado finding the player, bashing a door) are the Ganado's own, asked through
// AsGanado.
#pragma once

#include "re4_motion_player.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace re4
{
class World;
struct Hit;
class Ganado;

class Enemy
{
public:
    virtual ~Enemy() = default;
    // A game frame: its routine of the moment. `travel` is how far it moved in the room (millimetres), `facing` where it faces
    virtual void Step(World& world, Vec3& travel) = 0;
    // A hit this frame (before Step): its hit points are already the hit's (hp), this picks the reaction
    virtual void Hit(World& world, const re4::Hit& hit) = 0;
    // Whether the weapon its model holds (the body's weapon node: tools/guest/re4_as_enemy.py) is drawn
    virtual bool WeaponShown() const { return false; }
    virtual Ganado* AsGanado() { return nullptr; }
    virtual const Ganado* AsGanado() const { return nullptr; }

    Vec3 place{};          // in the room (the game moves it by `travel`, keeping it out of walls, and gives it back)
    float facing = 0;      // em->ang.y
    int type = 0, hp = 0;
    MotionPlayer motion;
    std::vector<Mat4> pose;// its bones' world matrices as last posed (model space, millimetres)
    bool headLost = false; // its head shot off: the game hides it
    int group = 1;                         // r_no_0: 1 its moves, 2 being hit, 3 dying
    int routine = 0, step = 0, sub = 0;    // r_no_1, r_no_2, r_no_3

protected:
    Enemy(int type, int hp) : type(type), hp(hp) {}
};

// The brain of RE4 module `module` ("em10") of type `type` with `hp`, its set number `setNumber` (emset_no); null for a module
// not ported
std::unique_ptr<Enemy> MakeEnemy(const std::string& module, int type, int hp, std::uint32_t setNumber);
}  // namespace re4
