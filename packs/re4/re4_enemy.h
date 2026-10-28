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
#include "re4_world.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace re4
{
class Ganado;

class Enemy
{
public:
    virtual ~Enemy() = default;
    // A game frame: its routine of the moment. `travel` is how far it moved in the room (millimetres), `facing` where it faces
    virtual void Step(World& world, Vec3& travel) = 0;
    // A hit this frame (before Step): its hit points are already the hit's (hp), this picks the reaction
    virtual void Hit(World& world, const re4::Hit& hit) = 0;
    // Whether a hit now is no hit at all (RE4's dmg.m_Timer running: dying, or a move that holds damage off): the game takes no
    // life for it either
    virtual bool IgnoresHits() const { return false; }
    // Whether the weapon its model holds (the body's weapon node: tools/guest/re4_as_enemy.py) is drawn
    virtual bool WeaponShown() const { return false; }
    // Whether it is off the floor this frame (flying, leaping, falling): the game then leaves its height as its brain has it,
    // instead of putting it on the floor under it (Outbreak's own flag for a character in the air, +0xBA5)
    virtual bool Airborne() const { return false; }
    // How many of the zombie's hit spheres it has (in order: the head on node 21, the body on node 10, the legs 70 cm under
    // node 3): a small creature leaves the legs' out, which would hang in the air beside it
    virtual int HitSpheres() const { return 3; }
    // Whether its body's model of set `set` is drawn (a set's copies of bones: tools/guest/outbreak_enemy.py's SetBone), as
    // em23SetWing shows the folded or the spread wings
    virtual bool SetShown(int set) const { (void)set; return true; }
    // Not one the partners go for (RE4's EM_STATUS_LOCKOFF): the enemy record's set-aside flag (+0xC94's 0x100)
    virtual bool SetAside() const { return false; }
    // Not one the player's aim picks either (+0xC94's 1): a ready-forward shot (R2) still hits it (a box)
    virtual bool Untargetable() const { return false; }
    // Whether it is drawn at all (RE4's invisible_factor faded to nothing: a bat between its death and its coming back), and
    // its model's size (cEm::scale: em29's 1.5)
    virtual bool Hidden() const { return false; }
    // Its posed bones (model space, millimetres) changed as its routines have them beyond its motion (em3c's armour falling apart)
    virtual void Repose(std::vector<Mat4>& pose) const { (void)pose; }
    // Models it hangs on its body for the runtime to draw (RE4's cObj16 heads): each an object of its pack (World::ObjectBones),
    // its bones' matrices in the room (millimetres) and its fade (0 to 1)
    struct DrawnObject
    {
        int entry = 0;
        std::vector<Mat4> bones;
        float fade = 1.0f;
    };
    virtual void Objects(std::vector<DrawnObject>& out) const { (void)out; }
    // Its body's radius against the room's walls (millimetres; RE4's atari size and scenario check by mode: a Novistador walking
    // a wall none, falling or hanging 210), or -1 for the game's own
    virtual float WallRadius() const { return -1.0f; }
    // Its body turned beyond its facing (RE4's em->mat when a routine keeps the model's matrix itself: a Novistador on a wall or
    // a ceiling): the turn applied to its posed bones about its feet, in its model space (x across, y up, z ahead); false for none
    virtual bool BodyTurn(Mat4& turn) const
    {
        (void)turn;
        return false;
    }
    virtual float Scale() const { return 1.0f; }
    // A bone's own size along its axes (cParts::scale: the Iron Maiden's spines grown out; its children, if it had any, would
    // grow with it)
    virtual Vec3 BoneScale(int bone) const { (void)bone; return {1.0f, 1.0f, 1.0f}; }
    virtual Ganado* AsGanado() { return nullptr; }
    virtual const Ganado* AsGanado() const { return nullptr; }

    Vec3 place{};          // in the room (the game moves it by `travel`, keeping it out of walls, and gives it back)
    float facing = 0;      // em->ang.y
    int type = 0, hp = 0;
    MotionPlayer motion;
    std::vector<Mat4> pose;// its bones' world matrices as last posed (model space, millimetres)
    bool headLost = false; // its head shot off: the game hides it
    int set = 0;                           // its placement's set and flag (cEm::set: which start; cEm::flag), its class's
    std::uint32_t flag = 0;                // (brains.txt), set before its first Step
    int item = -1, itemCount = 0;          // the item it drops (cEm::Item_id, Item_num: RE4's ITEM_ID, -1 none), its class's
    int group = 1;                         // r_no_0: 1 its moves, 2 being hit, 3 dying
    int routine = 0, step = 0, sub = 0;    // r_no_1, r_no_2, r_no_3

protected:
    Enemy(int type, int hp) : type(type), hp(hp) {}
    // MotionSetCore: motion `number` of its module with sequence `sequence` (NoSequence none)
    void SetMotion(World& world, int number, int sequence, int blend, std::uint32_t flags, int frame = 0);
    std::uint16_t Move();                  // MotionMove: the motion's travel added (Ended / EndedBack; m_looped for a loop)
    std::uint16_t CatchMove(World& world); // EmCatchMotionMove: the travel, following the held player, closing in
    // EmCatchPLSet (mode 2): the player held in motion `held`, the two turned to face, it to stand at (x, z) in his frame turned
    // by `ang`
    void HoldPlayer(World& world, float ang, float x, float z, World::HeldMotion held);
    float Muku(const Vec3& to, float from, float limit) const;     // how far to turn from `from` toward `to`, at most `limit`

    Vec3 m_travel{};                       // this frame's travel (Step's `travel`)
    float m_travelScale = 1.0f;            // the motion's travel scaled (em10's Dm_Blow)
    bool m_looped = false;                 // the looping motion went round this frame (MotionMove's end for a loop)
    Vec3 m_catchAdjust{}, m_playerAdjust{};// Catch_pos_adj of it and of the player: how far each still closes in
    float m_catchTurn = 0, m_playerTurn = 0;   // Catch_dir of each
    Vec3 m_targetLast{};                   // the player's place last frame (Catch_at_adj)
};

// The brain of RE4 module `module` ("em10") of type `type` with `hp`, its set number `setNumber` (emset_no); null for a module
// not ported
std::unique_ptr<Enemy> MakeEnemy(const std::string& module, int type, int hp, std::uint32_t setNumber);
// The motion (the decomp's number) a module's body plays while a scene, not its brain, has it: its idle; -1 for em10, whose
// bodies play the RE4 motion for what Outbreak has them doing
int SceneIdle(const std::string& module);
// SceneIdle's answer for a module whose bodies have no motions (RE4's boxes): a scene leaves them as they are
constexpr int NoSceneMotion = -2;
}  // namespace re4
