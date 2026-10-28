// The game an RE4 enemy's brain runs in (re4_enemy.h), as its routines see it: the player, the room and what is done to them.
// Places in millimetres, turns in radians (0 facing +z, a quarter turn facing +x). The runtime's OutbreakWorld (src/re4_enemies.cpp)
// is Outbreak's
#pragma once

#include "re4_motion_player.h"

#include <cstdint>
#include <vector>

namespace re4
{
class Enemy;
class Ganado;
class Plaga;
struct Thrown;

// An RE4 door as em10 sees one (cEmDoor): its hinge (pos; the leaf runs from it along the closed door's -x), the closed door's
// facing (base_dir), and whether it can be opened (ckOpen 0) or stands open (opening, or open)
struct GanadoDoor
{
    int object = 0;        // the World's handle
    Vec3 hinge{};
    float facing = 0;
    bool closed = true;
};

// An RE4 window (cEmWindow): its place (the sill's middle), its facing (+z), and whether an enemy can go through it (ChkWindow's
// status bit 0: broken)
struct GanadoWindow
{
    int object = 0;
    Vec3 middle{};
    float facing = 0;
    bool passable = true;
};

// The player as an RE4 attack meets him: Outbreak's characters have no RE4 hit parts, so his body is taken as an upright capsule
// from 200 to 1700 mm over his feet, 250 mm round
constexpr float PlayerBodyLow = 200.0f, PlayerBodyHigh = 1700.0f, PlayerBodyRadius = 250.0f;
// EmAtkHitCk2's emSphereAtCk: whether a sphere of `radius` swept from `from` to `to` meets the player standing at `player`
bool PlayerInSweep(const Vec3& from, const Vec3& to, float radius, const Vec3& player);

// The game the Ganado is in. Places in millimetres, turns in radians (0 facing +z, a quarter turn facing +x)
class World
{
public:
    virtual ~World() = default;
    virtual Vec3 PlayerPlace() = 0;
    virtual float PlayerFacing() = 0;
    virtual int PlayerLife() = 0;              // in RE4's points (Leon's 1200)
    virtual bool PlayerHurtNow() = 0;          // in a damage reaction (RE4's pPL->dmg.isDamage)
    virtual bool PlayerRunning() = 0;
    virtual bool PlayerFired() = 0;            // he shot this frame (RE4's STA_PL_FIRE: a shot, a grenade, a mine)
    virtual bool LineClear(const Vec3& from, const Vec3& to) = 0;   // nothing of the room between
    virtual std::uint32_t Random() = 0;
    virtual int GameLevel() = 0;               // RE4's difficulty rank, 1..10
    virtual bool OtherGanadoNear(const Ganado& self, float distance) = 0;
    virtual bool OtherGanadoFinding(const Ganado& self) = 0;
    // how many other Ganados, alive, stand within `distance` of the player (em10DashCk's count)
    virtual int OtherGanadosNearPlayer(const Ganado& self, float distance) = 0;
    // A motion of the Ganado's pack and its sequence (by the decomp's number in em10's archive), null when missing
    virtual const Motion* MotionOf(int number) = 0;
    virtual const Sequence* SequenceOf(int number) = 0;
    // The skeleton of an object model of its module's pack (an RE4 cObj16 head hung on its body: the PS2 entry `entry`), null for
    // none
    virtual const std::vector<Bone>* ObjectBones(int entry) = 0;
    // The player held by this Ganado: his motion (one of HeldMotion), his place moved by `by`, his facing; let go
    enum class HeldMotion
    {
        Strangled,
        Thrown,
        KickOff,
        HeldBehind,
        BreakFree,
        SawStruggle,       // the chainsaw in the neck (plem10_C_SawHit)
        SawBreakFree,
        SawDecapitated,    // the overhead critical (plem10_C_SawCriHit)
        SawDeath,          // the struggle lost (the player's own death, his head lost)
        DogPinned,         // em22's leap on him: knocked down under the Colmillo (plem22_JumpAtkHit, em22.dat 0x35)
        DogBitten,         // its bite, him struggling (0x36)
        DogKickOff,        // it thrown off, him getting up (0x37)
        DogDeath,          // the bite that kills (0x38)
        DogLashed,         // its parasites' lash (plem22_ParaAtkHit, 0x4D)
        NoviGrabbed,       // em2d's leap onto his face (plem2d_JumpAtkHit case 0, em2d.dat 0x5F)
        NoviThrownOff,     // him tearing it off (case 2, 0x63)
        NoviBitten,        // the tearing failed: its bite (case 6, 0x61)
        NoviBittenOff,     // torn off after the bite (case 8, 0x62)
        NoviDeath,         // the bite that kills (case 10, 0x64)
        NoviKnocked,       // its leap knocking him down (plem2d_JumpKickHit, 0x66)
        ArmaduraKnocked    // the Armadura's kick or its parasite's bite knocking him down (plemDmMStar, em3c.dat 0x61)
    };
    virtual void HoldPlayer(HeldMotion motion) = 0;
    virtual void MovePlayer(const Vec3& by, float facing) = 0;
    virtual void ReleasePlayer() = 0;
    virtual void BreakHold() = 0;              // let go at once, his side of the hold ended too (the Ganado was hit)
    virtual bool PlayerHeld() = 0;             // by anyone (RE4's STA_PL_CATCHED)
    virtual bool PlayerIsAda() = 0;            // the player held as RE4 holds Ada (pl_type 2), not Leon
    virtual int MashCount() = 0;               // the button presses since the hold began (PlGacha)
    virtual void HurtPlayer(int points) = 0;
    virtual void SetPlayerLife(int points) = 0;    // pG->pl_life set (the chainsaw leaves him 1, its kill 0)
    virtual void PlayerHeadLost() = 0;             // em10PlHeadLost: his head off
    // SndCall: an RE4 sound of a block (8 the Ganado's own, 6 the room's, where the chainsaw's are) at the Ganado (or anywhere
    // with `at` null); its ID for StopSound, 0 when none
    virtual std::uint32_t Sound(int block, int number, const Vec3* at) = 0;
    virtual void StopSound(std::uint32_t id) = 0;
    // Ctrl11SetSe: its module's sound `number` (block 8) at `at`, unless the room's slot `slot` (0-15) is still waiting from the
    // last one played through it; that slot then waits `wait` frames. Its ID, 0 when not played
    virtual std::uint32_t RoomSound(int slot, int wait, int number, const Vec3* at) = 0;
    // The room's RE4 doors and windows: up to `most` into `out`, how many
    virtual int Doors(GanadoDoor* out, int most) = 0;
    virtual int Windows(GanadoWindow* out, int most) = 0;
    // cEmDoor::setOpen from the Ganado at `from` (kicked or bashed open away from it, with its sound) and setShock (rattled
    // shut, with its sound); nothing for a door that isn't closed
    virtual void OpenDoor(int object, const Vec3& from) = 0;
    virtual void ShockDoor(int object, const Vec3& from) = 0;
    // SatMgr.getFloor: the floor's height under `at`, the highest at most 600 mm over it; false for none
    virtual bool FloorHeight(const Vec3& at, float& height) = 0;
    // SatMgr.hitCheck: the nearest of the room's walls, floors and ceilings the segment from -> to crosses: where, and that surface's
    // normal facing `from`; false for none
    virtual bool SceneryHit(const Vec3& from, const Vec3& to, Vec3& at, Vec3& normal) = 0;
    // em10DootAtkCk: another Ganado is bashing a door or a window (one at a time)
    virtual bool OtherGanadoBashing(const Ganado& self) = 0;
    // The Ganado is climbing through (or jumping down from) the window this frame: RE4 lets it by the window's own collision
    virtual void ThroughWindow(int object) = 0;
    // The room's Ganados' shared waits (em10's ctrl12 timers, counted down a frame each): while one runs, none of them starts
    // that kind of attack. Ctrl12Set sets one (over what is left), Ctrl12Ck reads it
    enum class GroupWait
    {
        Attack,    // CTRL12_ID_EM10_ATK
        Throw,     // CTRL12_ID_EM10_THROW
        NotNear,   // CTRL12_ID_EM10_NOT_NEAR
        Count
    };
    virtual int GroupWaitLeft(GroupWait wait) = 0;
    virtual void SetGroupWait(GroupWait wait, int frames) = 0;
    // EstSet of the Ganado's effects (EFF_EM10): set `set` at a place, or on the Ganado's or the player's own parts
    virtual void Effect(int set, const Vec3& at) = 0;
    // EstSet of another module's effects: owner `owner` (RE4's EFF_*: em10's 16, em25's 29), set `set` at a place
    virtual void EffectOf(int owner, int set, const Vec3& at) = 0;
    virtual void EffectOn(int set, bool onPlayer) = 0;
    // A weapon out of the Ganado's hand (thrown, dropped: re4_thrown.h), for the game to move and draw from now on
    virtual void Release(const Thrown& thrown) = 0;
    // A blast at `at` (PlWepHitCheck2 of the grenade's 0x13, 2000 mm against enemies) on the room's Ganados; the player's side is
    // BombHitsPlayer's
    virtual void Blast(const Vec3& at) = 0;
    // em10SearchParasite: an em25 Plaga come out of `host`'s neck (its part 3), the game moving and drawing it from now on: its
    // key (0 when there's none to give: no em25 pack); ParasiteOf the Plaga of a key while the game has it (null once it's gone)
    virtual int GrowParasite(const Enemy& host) = 0;
    virtual Plaga* ParasiteOf(int key) = 0;
    // The room's counts RE4 keeps in its ctrl12 (Ctrl12CntAdd, Ctrl12CntCk), from nothing on coming into the room
    enum class RoomCount
    {
        BatsDead,      // CTRL12_ID_CNT_EM29_DIE: the bats killed (at ten the rest fly off)
        Parasites,     // CTRL12_ID_CNT_PARASITE: the parasites come out (GrowParasite's; at two no more)
        Count
    };
    virtual int RoomCountOf(RoomCount which) = 0;
    virtual void AddRoomCount(RoomCount which, int by) = 0;
    // The room's other enemies run by the brain of `self`'s module (RE4's EmMgr loops over its id): up to `most` into `out`;
    // how many
    virtual int Kin(const Enemy& self, const Enemy** out, int most) = 0;
    // The room's other living RE4 enemies of any module within `distance` (flat) of `self`: up to `most` into `out`; how many
    // (a box's snake: RE4's room code links them)
    virtual int Near(const Enemy& self, float distance, Enemy** out, int most) = 0;
    // SceAtCreateItemAt: RE4's item `item` (its ITEM_ID; 0x1001 and up the scenario's random ones), `count` of it, dropped in the
    // room at `at`
    virtual void DropItem(int item, int count, const Vec3& at) = 0;
    // The player looks through the thermal scope (RE4's STA_THERMO_GRAPH: the Infrared Scope on a rifle): em36's weak points are
    // seen and can be hit only then
    virtual bool ThermalScope() = 0;
};

// LifeDownSet2 on the player: `power` by RE4's rank (x0.1 a rank over 0.5) off his life; left 1 when it would kill him if
// `spare` (its flag 1), as also for one blow in four while he has more than 300 (every one at rank 2 and under)
void LifeDown(World& world, int power, bool spare);

// A hit the Ganado took this frame (cEm::dmg: what RE4's hit code leaves for em10DmCk)
struct Hit
{
    int weapon = 2;        // RE4's dmWep (Em10DmSetWep_tbl's index): 0 a bare-hand blow, 1-4 handguns, 7/8/0x21 shotguns...
    int part = 0;          // the YARARE part hit (parts_no: 5 the head, 0x13 / 0x17 the thighs, 0x14 / 0x18 the knees...)
    Vec3 from{};           // where the shot came from (m_PosFrom)
    float distance2 = 0;   // the square of the distance to it (part->len)
    Vec3 direction{};      // the shot's way from `from` (a unit vector along the shooter's aim; zero when not known)
    int taken = 0;         // the life the game's weapon damage took (an enemy that has its own value for the hit puts it back)
};
}  // namespace re4
