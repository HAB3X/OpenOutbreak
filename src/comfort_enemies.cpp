// A health bar over each enemy and numbers for the damage you do (item 45). Both are drawn with src/hud.h on the picture, after
// the game's 3D, from the enemy records the partners' AI also reads (src/partner_ai.h's Layout): active at +0, hit points at the
// layout's hp (then the most they can be), position at +0x38 (three floats), the room at +0x1E2. A world point is put on the
// picture from the game's camera (its eye, its target and its field of view, which src/sixty_fps.cpp also reads).
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"
#include "partner_ai.h"

#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace Comfort
{
namespace
{
int g_barsRow = -1, g_numbersRow = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

constexpr uint32_t Position = 0x38, Room = 0x1E2;
constexpr int EnemyCount = 50;
// How the world is turned into the picture (checked against the player's own record: docs/research/comfort-projection.md)
constexpr float HeadHeight = 170.0f;     // above an enemy's position, in the world's units
constexpr int BarWidth = 40, BarHeight = 6;

float F32(uint32_t address)
{
    uint32_t bits = rd32(address);
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
}

struct Vec
{
    float x, y, z;
};
Vec Sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec Normal(Vec a)
{
    const float length = std::sqrt(Dot(a, a));
    return length > 1e-6f ? Vec{a.x / length, a.y / length, a.z / length} : Vec{0, 0, 1};
}

struct Camera
{
    Vec eye, forward, right, up;
    float scale; // pixels across the picture's height per unit of tan
};

const PartnerAi::Layout& Enemies() { return Game().characters == &Cheats::File1 ? PartnerAi::File1 : PartnerAi::File2; }

bool ReadCamera(Camera& camera)
{
    const Layout& game = Game();
    if (game.cameraEye == 0)
    {
        return false;
    }
    const Vec eye = {F32(game.cameraEye), F32(game.cameraEye + 4), F32(game.cameraEye + 8)};
    const Vec target = {F32(game.cameraTarget), F32(game.cameraTarget + 4), F32(game.cameraTarget + 8)};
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

// A point of the world on the 640 x 448 picture; false when it is behind the camera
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

struct Popup
{
    Vec at;
    int amount;
    int age; // pictures drawn
};
std::array<Popup, 24> g_popups;
int g_popupCount = 0;
std::array<int, EnemyCount> g_lastHp;
bool g_haveLast = false;

constexpr int PopupFrames = 60;

void Note(Vec at, int amount)
{
    if (g_popupCount == static_cast<int>(g_popups.size()))
    {
        for (int i = 1; i < g_popupCount; i++)
        {
            g_popups[static_cast<size_t>(i - 1)] = g_popups[static_cast<size_t>(i)];
        }
        g_popupCount--;
    }
    g_popups[static_cast<size_t>(g_popupCount++)] = {at, amount, 0};
}

void Draw(Ps2Cpu* c)
{
    const bool bars = g_barsRow >= 0 && ModSettings::Choice(g_barsRow) != 0;
    const bool numbers = g_numbersRow >= 0 && ModSettings::Choice(g_numbersRow) != 0;
    Camera camera;
    if ((!bars && !numbers) || !BiohazardControls::InPlay() || !ReadCamera(camera))
    {
        g_haveLast = false;
        g_popupCount = 0;
        return;
    }
    const PartnerAi::Layout& layout = Enemies();
    const int16_t room = static_cast<int16_t>(rd16(layout.currentRoom));
    for (int n = 0; n < EnemyCount; n++)
    {
        const uint32_t record = layout.enemies + layout.enemySize * static_cast<uint32_t>(n);
        const bool active = rd16(record) != 0 && static_cast<int16_t>(rd16(record + Room)) == room;
        const int hp = active ? static_cast<int16_t>(rd16(record + layout.hp)) : 0;
        const int most = active ? static_cast<int16_t>(rd16(record + layout.hp + 2)) : 0;
        const Vec position = {F32(record + Position), F32(record + Position + 4), F32(record + Position + 8)};
        if (numbers && g_haveLast && active && g_lastHp[static_cast<size_t>(n)] > hp && hp >= 0 && most > 0)
        {
            Note({position.x, position.y + HeadHeight * 0.6f, position.z}, g_lastHp[static_cast<size_t>(n)] - hp);
        }
        g_lastHp[static_cast<size_t>(n)] = active ? hp : 0;
        int x, y;
        if (bars && active && hp > 0 && most > 0 && Project(camera, {position.x, position.y + HeadHeight, position.z}, x, y))
        {
            const int left = x - BarWidth / 2, top = y - BarHeight;
            const int filled = BarWidth * (hp > most ? most : hp) / most;
            const uint32_t colour = hp * 100 / most > 50 ? Hud::Rgb(110, 235, 130) : hp * 100 / most > 25 ? Hud::Rgb(255, 200, 80) : Hud::Rgb(255, 90, 80);
            Hud::Box(c, left - 1, top - 1, left + BarWidth + 1, top + BarHeight + 1, Hud::Rgb(8, 14, 32, 0x60));
            Hud::Box(c, left, top, left + filled, top + BarHeight, colour);
        }
    }
    g_haveLast = true;
    // the numbers rise from where the blow landed and go out
    int kept = 0;
    for (int i = 0; i < g_popupCount; i++)
    {
        Popup p = g_popups[static_cast<size_t>(i)];
        int x, y;
        if (numbers && p.age < PopupFrames && Project(camera, p.at, x, y))
        {
            const std::string text = std::to_string(p.amount);
            const int alpha = p.age < PopupFrames - 20 ? 0x80 : 0x80 * (PopupFrames - p.age) / 20;
            Hud::Text(c, x - static_cast<int>(text.size()) * 5, y - p.age / 2, Hud::Rgb(255, 235, 140, alpha), text);
        }
        if (p.age + 1 < PopupFrames)
        {
            p.age++;
            g_popups[static_cast<size_t>(kept++)] = p;
        }
    }
    g_popupCount = kept;
}
}

void EnemiesAddSettings()
{
    g_barsRow = ModSettings::Add({"Comfort", "Seeing things", "Enemy health bars",
                                  "A small bar over each enemy in the room shows how much life it has left", OffOn, 0});
    g_numbersRow = ModSettings::Add({"Comfort", "Seeing things", "Damage numbers",
                                     "The damage of each hit you land rises from the enemy", OffOn, 0});
    Hud::Add(Draw);
}
}
