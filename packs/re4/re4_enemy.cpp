// The RE4 modules' brains (re4_enemy.h)
#include "re4_enemy.h"

#include "re4_ganado.h"

namespace re4
{
std::unique_ptr<Enemy> MakeEnemy(const std::string& module, int type, int hp, std::uint32_t setNumber)
{
    if (module == "em10")
        return std::make_unique<Ganado>(type, hp, setNumber);
    return nullptr;
}
}  // namespace re4
