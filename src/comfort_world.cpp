// The game's world on the picture (comfort_world.h)
#include "comfort_world.h"

#include "comfort.h"
#include "partner_ai.h"

#include <cstring>

namespace Comfort
{
float F32(uint32_t address)
{
    uint32_t bits = rd32(address);
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
}

Vec ReadVec(uint32_t address) { return {F32(address), F32(address + 4), F32(address + 8)}; }

uint32_t EnemyRecord(int n)
{
    const PartnerAi::Layout& layout = Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2;
    return layout.enemies + layout.enemySize * static_cast<uint32_t>(n);
}

bool ReadCamera(Camera& camera)
{
    const Layout& game = Game();
    // (the game's field of view is in degrees: WorldView::MakeCamera converts it, and refuses a number no camera has)
    return WorldView::MakeCamera(ReadVec(game.cameraEye), ReadVec(game.cameraTarget), F32(game.cameraFov), camera);
}
}
