// Resident Evil 4's breakable boxes (cEmBox, game/embox.cpp: RE4's enemy 0x43), as RE4 breaks them: the wooden boxes and the
// barrels (EtcModel.cpp's Et01, Et02, Et11 and Et1e make them, box types 0, 1, 3 and 5), read from the decomp (reference only;
// this is our own code) and kept to its numbers. Each is an enemy here as in RE4: its etc model its body, this its brain.
//
// Ported: emBoxDmCk's hits (1000 from a handgun, the knife, a rifle, a far shotgun's; 9999 from the rest; nothing from 0x14,
// the incendiary 0x16, the flash 0x17, 0x2A and the mine 0xE), its 1000 hit points (so any hit breaks it), and emBoxSetBreak:
// the box gone (hidden, no more hits, out of the way), its type's sound (pl00's block 1: 0x1A a box, 0x3C a barrel), the snake
// inside it released (Snake::Release: RE4's room code sets the snake's flag as its box breaks) and the item it holds dropped
// (Enemy::item: the room's scenario item area linked to it in RE4; its class's here).
// Its life is its record's: broken is no life left (the game moves enemies between records, and a brain is made anew for one
// that moved), standing is RE4's 1000 again each frame (the game's own damage undone: emBoxDmCk's is all that counts).
// Not in RE4: a kick (cEmBox's action button only shows the "shoot it" hint, in four village rooms). Not yet: the break's
// effects (et01.eff's and the rest: the boards flying), the fire's break, the item itself (logged until the game can be given
// one: GuestWeapons), the boxes of the other types (the nest, the vases: their rooms' own sound banks).
#pragma once

#include "re4_enemy.h"
#include "re4_math.h"
#include "re4_world.h"

#include <cstdint>

namespace re4
{
class Box : public Enemy
{
public:
    // Its box type (SetBox's: 0 and 1 the wooden boxes, 3 and 5 the barrels), hit points
    Box(int boxType, int hp) : Enemy(boxType, hp) {}
    // A game frame (cEmBox::move): nothing but standing (Set), or broken
    void Step(World& world, Vec3& travel) override;
    // A hit this frame (emBoxDmCk): broken by any hit that takes its life
    void Hit(World& world, const re4::Hit& hit) override;
    bool IgnoresHits() const override { return hp <= 0; }
    // broken, none: its hit box gone (emBox_R1_Break: be_flag 2 off), shots fly on past it
    int HitSpheres() const override { return hp > 0 ? 2 : 0; }
    bool Hidden() const override { return hp <= 0; }
    // EM_STATUS_LOCKOFF: a barrel is neither one the partners go for nor one the player's aim picks: it's shot ready forward
    // (R2), whose shots fly at its height. A wooden box is lower than they fly (measured: seven over a small one), so the aim must
    // be able to pick it, and the aim skips one set aside as the partners do (measured): it's left to both
    bool SetAside() const override { return Barrel(); }
    bool Untargetable() const override { return Barrel(); }

    // Its half size (SetBox's size: x, y, z in millimetres): where a snake inside it stands
    Vec3 Size() const;

private:
    bool Barrel() const { return type == 3 || type == 5; }
    void Break(World& world, int kind);      // emBoxSetBreak
};
}  // namespace re4
