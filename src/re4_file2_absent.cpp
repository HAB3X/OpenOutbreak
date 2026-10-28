// File 2 has no RE4 pack yet (no RE4 enemies, effects, sounds or room objects: src/re4_*.cpp are File 1's): what the RE4
// weapons (src/guest_weapons.cpp) ask of them answers as File 1's does with no pack, so they work on their own rules alone
#include "re4_effects_game.h"
#include "re4_enemies.h"
#include "re4_objects.h"
#include "re4_sound.h"

namespace Re4Effects
{
bool Spawn(int, int, std::uint32_t, int, const float*, const float*) { return false; }
void EnemyHit(std::uint32_t, int, int, const float*, bool, bool) {}
void HeadKept(std::uint32_t) {}
}

namespace Re4Enemies
{
bool PlaysHitEffects(uint32_t, bool) { return false; }
bool InFire(uint32_t) { return false; }
}

namespace Re4Objects
{
bool GroundHeight(float, float, float, float, float&) { return false; }
}

namespace Re4Sound
{
uint32_t Play(const Bank&, uint16_t, const float*, float) { return 0; }
}
