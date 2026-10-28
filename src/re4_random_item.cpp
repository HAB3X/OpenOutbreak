// RE4's random drop (re4_random_item.h)
#include "re4_random_item.h"

namespace Re4RandomItem
{
namespace
{
// RE4's item ids (item.cpp's)
constexpr int Money = 0x78, HandgunAmmo = 4, ShotgunShells = 0x18, RifleAmmo = 7, TmpAmmo = 0x20, MagnumAmmo = 0, HandcannonAmmo = 0x1A,
              TypewriterAmmo = 0x6A, MineDarts = 0x46, Spray = 5, GreenHerb = 6, RedHerb = 0x19;
// No_drop_cnt, No_drop_cnt2: the drops missed in a row (RE4's globals, kept over the game)
int g_noDrop = 0, g_noDrop2 = 0;

// cItemMgr::get's count 0: itemInfo's defNum (tools/guest/re4_weapons_outbreak.py's AMMO "quantity"; 1 for the rest)
int DefaultCount(int item)
{
    switch (item)
    {
    case HandgunAmmo:
    case ShotgunShells:
    case HandcannonAmmo: return 10;
    case RifleAmmo:
    case MagnumAmmo: return 5;
    case TmpAmmo:
    case TypewriterAmmo: return 50;
    default: return 1;
    }
}

int Rnd(const Player& p) { return static_cast<int>(p.random() & 0xFF); }

bool Has(const Player& p, std::initializer_list<int> items)
{
    for (int item : items)
    {
        if (p.itemNum(item) != 0)
            return true;
    }
    return false;
}

// RandomHandgunAmmo: money, four dice of 0-5 over `base`, times 5, to the 10; one time in 64, `big` (330 fifteen times in 16)
int HandgunMoney(const Player& p, int base, int big)
{
    int n = Rnd(p) % 6 + (Rnd(p) % 6 + base) + Rnd(p) % 6 + Rnd(p) % 6;
    n = n * 5 / 10 * 10;
    if ((Rnd(p) & 0x3F) == 0x1E)
    {
        n = big;
        if (Rnd(p) & 0xF)
            n = 330;
    }
    return n;
}

// GetBulletPoint: the handgun rounds (stage 1: all of them), shells twice, TMP and Typewriter rounds by fives
int BulletPoint(const Player& p)
{
    return p.bulletTotal(HandgunAmmo) + p.bulletTotal(ShotgunShells) * 2 + (p.bulletTotal(TmpAmmo) / 5 + 1) +
           (p.bulletTotal(TypewriterAmmo) / 5 + 1) + 5;
}

// GetRecoveryPoint: the herbs and sprays carried (the first aid spray, 0x16, twice)
int RecoveryPoint(const Player& p)
{
    return p.itemNum(GreenHerb) + p.itemNum(Spray) + p.itemNum(0x12) + p.itemNum(0x13) + p.itemNum(0x15) + p.itemNum(0x14) +
           p.itemNum(0x16) * 2;
}

void Shells(const Player& p, int& item, int& count)
{
    item = ShotgunShells;
    count = 0;
    if ((Rnd(p) & 0xF) != 5)
        count = Rnd(p) % 10 > 4 ? 3 : 5;
}

void Rifle(const Player& p, int& item, int& count)
{
    item = RifleAmmo;
    count = Rnd(p) % 10 > 7 ? 0 : 3;
}

void Tmp(const Player& p, int& item, int& count)
{
    item = TmpAmmo;
    count = Rnd(p) % 10 > 5 ? 0 : 25;
}

void Grenade(const Player& p, int& item, int& count)
{
    switch (Rnd(p) % 3)
    {
    default: item = 1; break;
    case 1: item = 2; break;
    case 2: item = 0xE; break;
    }
    count = 0;
}

// GetDropBullet, Leon's main game: rounds for a gun he carries, a grenade, else handgun rounds
void DropBullet(const Player& p, int& item, int& count)
{
    const bool shotgun = Has(p, {0x2C, 0x2D, 0x94}), rifle = Has(p, {0x2E, 0x2F}),
               tmp = Has(p, {0x30, 0x31, 0x32, 0x33, 0x3E}), magnum = Has(p, {0x29, 0x2A, 0x2B});
    int r = Rnd(p) % 100;
    if (r > 0x28 && p.bulletTotal(HandgunAmmo) <= 0x3B)
    {
        item = HandgunAmmo;
        count = 0;
        return;
    }
    r = Rnd(p) % 100;
    if (r <= 0x13 && shotgun)
        return Shells(p, item, count);
    if (r >= 0x14 && r <= 0x27 && rifle)
        return Rifle(p, item, count);
    if (r >= 0x28 && r <= 0x3B && tmp)
        return Tmp(p, item, count);
    if (r >= 0x3C && r <= 0x4F)
    {
        if (p.itemNum(0x37) && Rnd(p) % 10 > 1)
        {
            item = HandcannonAmmo;
            count = Rnd(p) % 10 <= 7 ? 2 : 0;
            return;
        }
        if (magnum)
        {
            item = MagnumAmmo;
            count = Rnd(p) % 10 <= 7 ? 2 : 0;
            return;
        }
    }
    if (r >= 0x50 && r <= 0x59 && Has(p, {0x36, 0xAB}))
    {
        item = MineDarts;
        count = Rnd(p) % 10 <= 7 ? 2 : 0;
        return;
    }
    if (r >= 0x5A && r <= 0x63)
        return Grenade(p, item, count);
    if (shotgun && Rnd(p) % 10 > 2)
        return Shells(p, item, count);
    if (tmp && Rnd(p) % 10 > 4)
        return Tmp(p, item, count);
    if (rifle && Rnd(p) % 10 > 4)
        return Rifle(p, item, count);
    if (p.itemNum(0x36) && Rnd(p) % 10 > 4)
    {
        item = MineDarts;
        count = Rnd(p) % 10 <= 7 ? 4 : 0;
        return;
    }
    if (magnum || p.itemNum(0x37))
    {
        if (p.itemNum(0x37) && Rnd(p) % 10 > 4)
        {
            item = HandcannonAmmo;
            count = Rnd(p) % 10 <= 7 ? 2 : 0;
            return;
        }
        if (magnum && Rnd(p) % 10 > 4)
        {
            item = MagnumAmmo;
            count = Rnd(p) % 10 <= 7 ? 2 : 0;
            return;
        }
    }
    if (Rnd(p) % 10 > 7)
        return Grenade(p, item, count);
    item = HandgunAmmo;
    count = 0;
}

// RandomItemCk(0x10, flag): the enemy id 0x10's table (a Ganado's): money one time in five; else a drop six times in ten (or
// after a streak of misses, or always with flag 1); rounds when he's short (under 30 points, half the time), a herb or the
// spray when he has (almost) none, rounds under 150 points; else nothing, or money with flag 1
bool RandomItemCk(int flag, const Player& p, int& item, int& count)
{
    int r = Rnd(p) % 100;
    const int bullet = BulletPoint(p), recovery = RecoveryPoint(p);
    if (r <= 0x13)
    {
        item = Money;
        count = HandgunMoney(p, 10, 990);
        return true;
    }
    if (r <= 0x3B || (g_noDrop > 2 && Rnd(p) % 10 > 4) || g_noDrop > 5 || (flag & 1))
        g_noDrop = 0;
    else
    {
        g_noDrop++;
        return false;
    }
    if (bullet < 30 && Rnd(p) % 10 > 4)
    {
        DropBullet(p, item, count);
        return true;
    }
    int most = p.level <= 2 ? 3 : p.level > 7 ? 0 : 1;
    if (recovery <= most)
    {
        if (recovery == 0)
            g_noDrop2++;
        if (Rnd(p) % 10 > 7 || g_noDrop2 > 2)
        {
            if (p.life <= 500)
                item = Rnd(p) % 100 > 0x18 ? GreenHerb : Spray;
            else
                item = p.itemNum(GreenHerb) != 0 && Rnd(p) % 100 > 0x4A ? RedHerb : GreenHerb;
            count = 0;
            g_noDrop2 = 0;
            return true;
        }
    }
    if (bullet < 0x96)
    {
        DropBullet(p, item, count);
        return true;
    }
    if (flag & 1)
    {
        item = Money;
        count = HandgunMoney(p, 20, 990);
        return true;
    }
    return false;
}
}  // namespace

bool Roll(int flag, const Player& player, int& item, int& count)
{
    if (!RandomItemCk(flag, player, item, count))
        return false;
    if (count == 0)
        count = DefaultCount(item);
    return true;
}
}  // namespace Re4RandomItem
