// Resident Evil 4's weapons' own rules in Outbreak (guest_weapons.h)
#include "guest_weapons.h"

#include "ps2/iop.h"

#include <array>
#include <cstdlib>

namespace GuestWeapons
{
// File 1 (SLPM-65428), each found in the running game (docs/research/re4-weapons.md, "Outbreak's weapons"): the frame
// counter (+62 in 2.07 s), the in-hand item (+0xC7C, set by Equip) and weapon number (+0xCA8: 7 with Kevin's .45, 8 with the
// Red9), the motion byte (+0x54F, 0x1C while reloading), the pad's new presses (+0xF78; the aim step 0x555210 starts an
// attack on 0x20 there), the items (0x3967D0) and their classes (0x716980, from the scenario's item0NN.dat)
const Layout File1 = {.playMode = 0x3065C2,
                      .frame = 0x23BA98,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .characterCount = 4,
                      .items = 0x3967D0,
                      .classes = 0x716980,
                      .field = {.inHand = 0xC7C, .number = 0xCA8, .motion = 0x54F, .pressed = 0xF78},
                      .attackButton = 0x20,
                      .reloadMotion = 0x1C};

namespace
{
// An RE4 weapon's rules, by the Outbreak weapon number tools/guest/re4_weapons_outbreak.py gives it (its WEAPON_NUMBER), in
// frames at 30 a second: the fire motion's shot frame and the reload's frames at the weapon's first level, the PS2's own
// tables (tools/guest/re4_weapons.json: PlShotFrameTbl at 0x3BF7D8, PlReloadSpeedTbl at 0x3BF338 of SLUS_211.34)
struct Rules
{
    uint16_t number;
    uint16_t shotFrames;
    uint16_t reloadFrames;
};
constexpr std::array<Rules, 5> Weapons = {{
    {8, 16, 71},     // the Red9 (RE4 item 0x25, weapon 3)
    {0x13, 46, 91},  // the Shotgun (0x2C, weapon 7)
    {0xE, 21, 110},  // the Broken Butterfly (0x29, weapon 5)
    {0x11, 14, 52},  // the Matilda (0x03, weapon 0x11)
    {0x15, 3, 71},   // the TMP (0x30, weapon 0xB)
}};

const Layout* g_layout = nullptr;

struct State
{
    uint32_t gateUntil = 0;     // no attack let through before this frame
    uint8_t lastMotion = 0;
};
std::array<State, 8> g_state;

bool Logging()
{
    static const bool on = std::getenv("BH_WEAPONS_LOG") != nullptr;
    return on;
}

bool Single() { return g_layout != nullptr && rd8(g_layout->playMode) == 0; }

uint32_t Record(uint32_t n) { return g_layout->characters + n * g_layout->characterSize; }

const Rules* RulesFor(uint16_t number)
{
    for (const Rules& r : Weapons)
    {
        if (r.number == number)
        {
            return &r;
        }
    }
    return nullptr;
}

// The rules of the weapon a character holds, or none
const Rules* Held(uint32_t record)
{
    if (rd8(record + g_layout->field.inHand) == 0)
    {
        return nullptr;
    }
    return RulesFor(rd16(record + g_layout->field.number));
}

// The character's number of a record (its slot), or -1
int Slot(uint32_t record)
{
    if (record < g_layout->characters)
    {
        return -1;
    }
    uint32_t n = (record - g_layout->characters) / g_layout->characterSize;
    if (n >= g_layout->characterCount || (record - g_layout->characters) % g_layout->characterSize != 0)
    {
        return -1;
    }
    return static_cast<int>(n);
}

// Signed frames from a to b, the counter allowed to wrap
int32_t Since(uint32_t from, uint32_t now) { return static_cast<int32_t>(now - from); }
}

void Use(const Layout& layout) { g_layout = &layout; }

void CharactersUpdate(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    if (!Single())
    {
        return;
    }
    uint32_t now = rd32(g_layout->frame);
    for (uint32_t n = 0; n < g_layout->characterCount; n++)
    {
        uint32_t record = Record(n);
        State& s = g_state[n];
        uint8_t motion = rd8(record + g_layout->field.motion);
        const Rules* rules = Held(record);
        if (rules != nullptr && motion == g_layout->reloadMotion && s.lastMotion != g_layout->reloadMotion)
        {
            // RE4's reload: nothing fired until its frames from the reload's start
            s.gateUntil = now + rules->reloadFrames;
            if (Logging())
            {
                Ps2::Log("guest weapons: character %u, weapon %u: reload from frame %u, fire from %u", n, rules->number, now,
                         s.gateUntil);
            }
        }
        s.lastMotion = motion;
    }
}

void AimStep(Ps2Cpu* c, Ps2Function original)
{
    uint32_t record = c->r[4].uw[0];
    int slot = Single() ? Slot(record) : -1;
    const Rules* rules = slot >= 0 ? Held(record) : nullptr;
    uint32_t pressed = rules != nullptr ? rd32(record + g_layout->field.pressed) : 0;
    if (rules == nullptr || (pressed & g_layout->attackButton) == 0)
    {
        original(c);
        return;
    }
    State& s = g_state[static_cast<size_t>(slot)];
    uint32_t now = rd32(g_layout->frame);
    if (Since(s.gateUntil, now) < 0)
    {
        // RE4's shot frames (or its reload) not over: the press isn't seen
        if (Logging())
        {
            Ps2::Log("guest weapons: character %d, weapon %u: attack at frame %u held back", slot, rules->number, now);
        }
        wr32(record + g_layout->field.pressed, pressed & ~g_layout->attackButton);
        original(c);
        wr32(record + g_layout->field.pressed, pressed);
        return;
    }
    s.gateUntil = now + rules->shotFrames;
    if (Logging())
    {
        Ps2::Log("guest weapons: character %d, weapon %u: attack at frame %u, the next from %u", slot, rules->number, now,
                 s.gateUntil);
    }
    original(c);
}

void LoadRounds(Ps2Cpu* c, Ps2Function original)
{
    uint32_t weapon = c->r[4].uw[0];
    uint8_t cls = rd8(weapon + 0x2B);
    const Rules* rules = Single() ? RulesFor(rd8(g_layout->classes + 0x18u * cls + 0xE)) : nullptr;
    if (rules != nullptr)
    {
        // RE4 loads a magazine, not a round: as many as there's room for (the game's own code takes the least of this, the
        // room and the ammunition)
        c->r[6].sd[0] = 0x7FFF;
    }
    original(c);
}
}
