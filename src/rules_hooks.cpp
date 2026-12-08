// What the scenario rules (rules.h) change in the game's code. Each hook runs the game's own function and then corrects what it made,
// or (for a number the game reads) changes the number around the call, so everything the game does with it stays the game's own:
//   Enemy health        Thing_SetUpFromSet (File 1 0x689980, File 2 0x6976A0): the enemy set's hit points, once for each set
//   Enemy sight         Thing_Notices (File 1 0x603640, File 2 0x611720): the distance in f12
//   Enemy speed         the movement routine (Cheats::Movement asks EnemyMoveFactor): the character's speed factor around it
//   Item randomiser     Item_LoadSpots (File 1 0x561F90, File 2 0x566110): after it every item of the room is in its slot
//   Item amounts        the same hook: the count in each slot
//   Healing strength    the item effect (File 1 0x581CE0, File 2 0x586940): the hit points the character gained
// Each rule acts only while Rules says so (the Custom level, single play); in every other case the hook is the game's function alone.
#include "rules.h"

#include "cheats.h"

#include <algorithm>
#include <bitset>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace Rules
{
namespace
{
const Cheats::Layout* g_layout = nullptr;

// The enemy set's fields (the same in both games): its number, its hit points and its most
constexpr uint32_t SetIndex = 0x00, SetKind = 0x02, SetHp = 0x1C, SetMaxHp = 0x1E;
// The thing's first two bytes (the same in both games): in use, drawn; and the enemy kind of a zombie
constexpr uint32_t ThingActive = 0x00, ThingVisible = 0x01;
constexpr uint8_t ZombieKind = 1;
// The item slot's fields (60 bytes each, 0x100 of them from the layout's `items`) and the type's (0x18 bytes each)
constexpr uint32_t SlotSize = 0x3C, SlotActive = 0x00, SlotPlace = 0x04, SlotItem = 0x06, SlotFlags = 0x18, SlotCount = 0x24, SlotOwner = 0x28, SlotType = 0x2B;
constexpr uint32_t TypeSize = 0x18, TypeFlags = 0x00, TypeMax = 0x08, TypeEffect = 0x0A;
constexpr uint32_t ItemClasses1 = 0x716980, ItemClasses2 = 0x75D100;

std::bitset<256> g_scaled; // the enemy sets whose hit points are already scaled (the game keeps a set's hit points as they were when the room was left)

bool Logging()
{
    static const bool on = std::getenv("BH_RULES_LOG") != nullptr;
    return on;
}

uint32_t Classes() { return g_layout != nullptr && g_layout->items == 0x3967D0 ? ItemClasses1 : ItemClasses2; }

float AsFloat(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t AsBits(float v) { return std::bit_cast<uint32_t>(v); }

int16_t Scaled(int16_t v, float k)
{
    return static_cast<int16_t>(std::clamp(static_cast<int>(static_cast<float>(v) * k + 0.5f), 1, 0x7FFE));
}

// A small deterministic generator (the same seed, the same numbers on every machine)
struct Random
{
    uint64_t state;
    explicit Random(uint64_t seed) : state(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
    uint32_t Next()
    {
        state += 0x9E3779B97F4A7C15ull;
        uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return static_cast<uint32_t>((z ^ (z >> 31)) >> 16);
    }
};
}

void UseLayout(const Cheats::Layout& layout) { g_layout = &layout; }

void NewScenario() { g_scaled.reset(); }

float EnemyMoveFactor()
{
    const float k = EnemySpeed();
    static bool logged = false;
    if (k != 1.0f && Logging() && !logged)
    {
        logged = true;
        std::fprintf(stderr, "[rules] enemy speed factor x%.2f\n", k);
    }
    return k;
}

void EnemySetUp(Ps2Cpu* c, Ps2Function original)
{
    const float k = EnemyHealth();
    if (Logging())
    {
        std::fprintf(stderr, "[rules] enemy set %u kind %u made (health x%.2f, count x%.2f)\n", rd8(c->r[5].uw[0] + SetIndex), rd8(c->r[5].uw[0] + SetKind), k, EnemyCount());
    }
    if (k != 1.0f)
    {
        const uint32_t set = c->r[5].uw[0];
        const uint8_t index = rd8(set + SetIndex);
        if (!g_scaled.test(index))
        {
            g_scaled.set(index);
            const int16_t hp = static_cast<int16_t>(rd16(set + SetHp)), most = static_cast<int16_t>(rd16(set + SetMaxHp));
            if (hp > 0 && hp != 0x7FFF && most != 0x7FFF)
            {
                // (0x7FFF is the game's own for an enemy nothing hurts)
                wr16(set + SetHp, static_cast<uint16_t>(Scaled(hp, k)));
                wr16(set + SetMaxHp, static_cast<uint16_t>(Scaled(most, k)));
                if (Logging())
                {
                    std::fprintf(stderr, "[rules] enemy set %u hit points %d/%d -> %d/%d\n", index, hp, most, Scaled(hp, k), Scaled(most, k));
                }
            }
        }
    }
    const uint32_t thing = c->r[4].uw[0];
    original(c);
    if (const float keep = EnemyCount(); keep < 1.0f && g_layout != nullptr)
    {
        // Fewer zombies: those the seed leaves out are made as the game makes them, then stood down (not updated, not drawn, no hit
        // points), as a room's enemies that are not there. Other kinds (the bosses, the scenario's own) are never left out
        const uint32_t set = c->r[5].uw[0];
        const uint32_t number = rd8(set + SetIndex);
        const uint32_t drawn = static_cast<uint32_t>(Random(static_cast<uint64_t>(Seed()) * 7919ull + number).Next() % 100u);
        if (rd8(set + SetKind) == ZombieKind && static_cast<float>(drawn) >= keep * 100.0f)
        {
            wr8(thing + ThingActive, 0);
            wr8(thing + ThingVisible, 0);
            wr16(thing + g_layout->field.hp, 0);
            if (Logging())
            {
                std::fprintf(stderr, "[rules] zombie of set %u left out\n", number);
            }
        }
    }
}

void EnemyNotices(Ps2Cpu* c, Ps2Function original)
{
    if (const float k = EnemyNoticing(); k != 1.0f)
    {
        static int logged = 0;
        if (Logging() && logged++ < 3)
        {
            std::fprintf(stderr, "[rules] enemy sight distance %.0f -> %.0f\n", c->f[12].f, c->f[12].f * k);
        }
        c->f[12].f *= k;
    }
    original(c);
}

void Heal(Ps2Cpu* c, Ps2Function original)
{
    const float k = HealingStrength();
    const uint32_t user = c->r[5].uw[0];
    if (k == 1.0f || user < 0x100000 || g_layout == nullptr || g_layout->field.hp == 0)
    {
        original(c);
        return;
    }
    const uint32_t hp = user + g_layout->field.hp;
    const int16_t before = static_cast<int16_t>(rd16(hp));
    original(c);
    const int16_t after = static_cast<int16_t>(rd16(hp));
    const int16_t most = static_cast<int16_t>(rd16(user + g_layout->field.hpMax));
    if (after > before && most > 0)
    {
        const int gained = std::max(1, static_cast<int>(static_cast<float>(after - before) * k + 0.5f));
        if (Logging())
        {
            std::fprintf(stderr, "[rules] healing %d -> %d (hit points %d of %d)\n", after - before, gained, before, most);
        }
        wr16(hp, static_cast<uint16_t>(std::min<int>(before + gained, most)));
    }
}

namespace
{
// What an item is by its type's flags, as the game's own ItemSlot_GetClass reads them (flag 4, then 1, then 2): a healing item, a gun (or
// a blade: an item with rounds or none that is used), ammunition, anything else (key items, files, the game's special items)
enum class Kind { Healing, Gun, Ammunition, Other };

Kind KindOf(uint32_t flags) { return (flags & 4) != 0 ? Kind::Healing : (flags & 1) != 0 ? Kind::Gun : (flags & 2) != 0 ? Kind::Ammunition : Kind::Other; }
}

void ItemSpots(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    const int shuffle = ItemShuffle();
    const float amounts = ItemAmounts();
    const bool randomAmmo = RandomAmmo();
    if (g_layout == nullptr || (shuffle == 0 && amounts == 1.0f && !randomAmmo))
    {
        return;
    }
    const uint32_t items = g_layout->items;
    auto slotAt = [&](int i) { return items + SlotSize * static_cast<uint32_t>(i); };
    auto infoOf = [&](uint32_t slot) { return Classes() + TypeSize * rd8(slot + SlotType); };
    // The room's items still lying at their spots (not carried, not a spot the game has no type for)
    std::vector<int> found;
    uint32_t sum = 0;
    for (int i = 1; i < 0x100; i++)
    {
        const uint32_t slot = slotAt(i);
        if (rd8(slot + SlotActive) != 0 && rd16(slot + SlotPlace) != 0 && rd16(slot + SlotOwner) == 0 && rd8(slot + SlotType) != 0xFF)
        {
            found.push_back(i);
            sum = sum * 31u + rd16(slot + SlotItem) + 7u * rd16(slot + SlotPlace);
        }
    }
    if (Logging())
    {
        for (const int i : found)
        {
            const uint32_t slot = slotAt(i);
            std::fprintf(stderr, "[rules] item place %u was item %u count %d kind %d\n", rd16(slot + SlotPlace), rd16(slot + SlotItem),
                         static_cast<int16_t>(rd16(slot + SlotCount)), static_cast<int>(KindOf(rd32(infoOf(slot) + TypeFlags))));
        }
    }
    // The same seed and the same room give the same result on every visit and every machine
    Random random(static_cast<uint64_t>(Seed()) * 1000003ull + sum);
    if (shuffle != 0)
    {
        std::vector<int> pool;
        for (const int i : found)
        {
            const Kind kind = KindOf(rd32(infoOf(slotAt(i)) + TypeFlags));
            if (kind == Kind::Healing || kind == Kind::Ammunition || (shuffle == 2 && kind == Kind::Gun))
            {
                pool.push_back(i);
            }
        }
        for (size_t n = pool.size(); n > 1; n--)
        {
            const uint32_t a = slotAt(pool[n - 1]), b = slotAt(pool[random.Next() % n]);
            // The item's number, its type and its amount go together; the spot's own fields stay
            const uint16_t item = rd16(a + SlotItem), count = rd16(a + SlotCount);
            const uint8_t type = rd8(a + SlotType);
            wr16(a + SlotItem, static_cast<uint16_t>(rd16(b + SlotItem)));
            wr16(a + SlotCount, static_cast<uint16_t>(rd16(b + SlotCount)));
            wr8(a + SlotType, rd8(b + SlotType));
            wr16(b + SlotItem, item);
            wr16(b + SlotCount, count);
            wr8(b + SlotType, type);
        }
    }
    for (const int i : found)
    {
        const uint32_t slot = slotAt(i);
        const uint32_t info = infoOf(slot);
        if (KindOf(rd32(info + TypeFlags)) != Kind::Ammunition)
        {
            continue;
        }
        float k = amounts;
        if (randomAmmo)
        {
            k *= 0.5f + 0.1f * static_cast<float>(random.Next() % 16u); // from half to double
        }
        const int most = static_cast<int16_t>(rd16(info + TypeMax)), count = static_cast<int16_t>(rd16(slot + SlotCount));
        if (k != 1.0f && count > 0 && most > 0)
        {
            wr16(slot + SlotCount, static_cast<uint16_t>(std::clamp(static_cast<int>(static_cast<float>(count) * k + 0.5f), 1, most)));
        }
    }
    if (Logging())
    {
        for (const int i : found)
        {
            const uint32_t slot = slotAt(i);
            std::fprintf(stderr, "[rules] item place %u is now item %u count %d (type %u)\n", rd16(slot + SlotPlace), rd16(slot + SlotItem),
                         static_cast<int16_t>(rd16(slot + SlotCount)), rd8(slot + SlotType));
        }
    }
}
}
