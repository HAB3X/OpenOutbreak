// The game's world on the picture (comfort_world.h)
#include "comfort_world.h"

#include "comfort.h"
#include "partner_ai.h"

#include <cmath>
#include <cstring>

namespace Comfort
{
namespace
{
Vec Sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec Normal(Vec a)
{
    const float length = std::sqrt(Dot(a, a));
    return length > 1e-6f ? Vec{a.x / length, a.y / length, a.z / length} : Vec{0, 0, 1};
}
}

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
    const Vec eye = ReadVec(game.cameraEye), target = ReadVec(game.cameraTarget);
    const float fov = F32(game.cameraFov);
    if (!(fov > 0.01f && fov < 3.0f))
    {
        return false;
    }
    camera.eye = eye;
    camera.forward = Normal(Sub(target, eye));
    camera.right = Normal(Cross(camera.forward, {0, 1, 0}));
    camera.up = Cross(camera.right, camera.forward);
    camera.scale = 224.0f / std::tan(fov * 0.5f);
    return true;
}

bool Project(const Camera& camera, Vec point, int& x, int& y)
{
    const Vec d = Sub(point, camera.eye);
    const float depth = Dot(d, camera.forward);
    if (depth < 10.0f)
    {
        return false;
    }
    x = 320 + static_cast<int>(Dot(d, camera.right) / depth * camera.scale);
    y = 224 - static_cast<int>(Dot(d, camera.up) / depth * camera.scale);
    return true;
}
}
