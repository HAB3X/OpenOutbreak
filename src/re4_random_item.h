// RE4's random drop (em_sub.cpp's RandomItemCk with GetBulletPoint, GetRecoveryPoint and GetDropBullet; reference only, this is our
// own code), for the item a scenario item area gives as 0x1001 or 0x1002 (SceAtCheckSystemItemSet: RandomItemCk(0x10, flag 0 or
// 1)), which RE4's breakable boxes drop: by what the player is short of, his rounds and his herbs, an RE4 item and its count.
// Leon's game only (pl_type 0, not Ada's or the extra games), its first stage's numbers (stage_no 1), the main game (game_mode 0).
#pragma once

#include <cstdint>
#include <functional>

namespace Re4RandomItem
{
// What it asks of the player, by RE4's item ids (src/guest_weapons.h's Re4ItemNum, Re4BulletNumTotal, Re4PlayerLife), and RE4's
// difficulty rank (Game_level) and its random byte (Rnd)
struct Player
{
    std::function<int(int)> itemNum;       // cItemMgr::num
    std::function<int(int)> bulletTotal;   // cItemMgr::bulletNumTotal
    int life = 1200;                       // pl_life
    int level = 5;
    std::function<std::uint32_t()> random; // Rnd(): 0-255
};

// SceAtCheckSystemItemSet's 0x1001 (`flag` 0) or 0x1002 (1): the item and its count (cItemMgr::get's: a count of 0 its item's
// defNum, which this gives), false for nothing
bool Roll(int flag, const Player& player, int& item, int& count);
}  // namespace Re4RandomItem
