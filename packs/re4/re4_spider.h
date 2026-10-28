// Resident Evil 4's small spider (em2e), as RE4 plays it: crawling about, read from the decomp's em2e.cpp (reference only; this is
// our own code) and kept to its numbers. It runs against the shared World (re4_world.h).
//
// Ported: on the floor (set 0) waiting, crawling (10 mm a frame) and turning (pi/64 a frame) at random, its legs (parts 2, 3)
// swinging as it goes (em2eFootMove); on a wall (any other set: stuck to the surface found 2 m ahead of it, em2eSetWallMatrix) the same
// along the wall, its body turned to it; any hit kills it, and on the floor the player's step within 40 cm squashes it
// (em2eDmCk: RE4 asks whether his footstep sounded, STA_PL_SE_FOOT; here whether he moved this frame). Out of the partners' and
// the aim's way (EM_STATUS_LOCKOFF), 1 hit point.
// Not yet: its effects (EFF_EM2E: the squash and the splat on the wall).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Spider : public Enemy
{
public:
    Spider(int type, int hp, std::uint32_t setNumber) : Enemy(type, hp), m_setNumber(setNumber) {}
    void Step(World& world, Vec3& travel) override;
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return hp <= 0; }
    bool Airborne() const override { return (m_flags & 2) != 0; }
    int HitSpheres() const override { return hp > 0 ? 1 : 0; }
    bool SetAside() const override { return true; }
    bool Untargetable() const override { return true; }
    bool Hidden() const override { return hp <= 0; }
    float WallRadius() const override { return (m_flags & 2) ? 0.0f : -1.0f; }
    bool BodyTurn(Mat4& turn) const override;
    // its legs swung (parts 2, 3 turned about their up by footAng)
    void Repose(std::vector<Mat4>& pose) const override;

    enum Routine
    {
        RWait = 0, RWalk = 1, RTurn = 2, RWallWait = 3, RWallWalk = 4, RWallTurn = 5
    };

private:
    void Set(int newRoutine)
    {
        group = 1;
        routine = newRoutine;
        step = 0;
        sub = 0;
    }
    void Legs();                             // em2eFootMove
    void OnWall(World& world);               // em2eSetWallMatrix
    void Squash(World& world);
    Vec3 Ahead(float by) const;

    std::uint32_t m_setNumber = 0;
    bool m_started = false;
    std::uint32_t m_flags = 0;               // 1 the legs' swing going up, 2 on a wall
    int m_timer = 0;
    bool m_left = false;                     // turnDir
    float m_foot = 0;                        // footAng
    Vec3 m_normal{0.0f, 1.0f, 0.0f};         // nrm
    Vec3 m_x{1.0f, 0.0f, 0.0f}, m_y{0.0f, 1.0f, 0.0f}, m_z{0.0f, 0.0f, 1.0f};   // its matrix's axes on a wall
    Vec3 m_playerLast{};
    bool m_playerKnown = false;
};
}  // namespace re4
