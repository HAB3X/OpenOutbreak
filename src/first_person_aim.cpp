// Free aiming in the first-person view (first_person_aim.h).
#include "first_person_aim.h"

#include "guest_memory.h"
#include "hud.h"
#include "mod_settings.h"
#include "modern_camera_config.h"

#include "ps2/runtime.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace FirstPersonAim
{
namespace
{
const Layout* g_layout = nullptr;
const ModernCamera::Layout* g_game = nullptr;
View g_view;

struct Rows
{
    int freeAim = -1, crosshair = -1, colour = -1, mark = -1, sensitivity = -1;
} g_rows;

const char* const OnOff[] = {"On", "Off", nullptr};
const char* const OffOn[] = {"Off", "On", nullptr};
const char* const CrosshairLabels[] = {"Off", "Dot", "Cross", "Open cross", nullptr};
const char* const ColourLabels[] = {"White", "Green", "Red", "Yellow", "Cyan", nullptr};
const char* const SensitivityLabels[] = {"0.25", "0.40", "0.55", "0.70", "0.85", "1.00", "1.25", "1.50", nullptr};
constexpr float SensitivityValues[] = {0.25f, 0.40f, 0.55f, 0.70f, 0.85f, 1.00f, 1.25f, 1.50f};
constexpr int SensitivityStart = 3;
constexpr int ColourRgb[][3] = {{242, 242, 242}, {64, 240, 64}, {240, 64, 64}, {240, 224, 64}, {64, 224, 240}};
constexpr int HitRgb[3] = {255, 48, 48};
constexpr const char* Group = "First person: aiming";

struct V3
{
    float x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Length(V3 a) { return std::sqrt(Dot(a, a)); }
bool Sane(float v) { return std::isfinite(v) && v > -1e6f && v < 1e6f; }
bool Sane(V3 a) { return Sane(a.x) && Sane(a.y) && Sane(a.z); }
float Rdf(uint32_t a) { return std::bit_cast<float>(rd32(a)); }
void Wrf(uint32_t a, float v) { wr32(a, std::bit_cast<uint32_t>(v)); }
V3 Rdv(uint32_t a) { return {Rdf(a), Rdf(a + 4), Rdf(a + 8)}; }
void Wrv(uint32_t a, V3 v)
{
    Wrf(a, v.x);
    Wrf(a + 4, v.y);
    Wrf(a + 8, v.z);
}
V3 Unit(V3 a, V3 fallback)
{
    float n = Length(a);
    return n > 1e-5f && Sane(n) ? a * (1.0f / n) : fallback;
}

// An enemy's hit shape (hits.c): its table at +0x1D8 (offset, radius at +0xC, bone, 0x14 bytes each, ended by radius -1), the
// spheres' world centres at the pointer in +0x1DC, how many at +0x1E0
constexpr uint32_t ShapeTable = 0x1D8, ShapeCentres = 0x1DC, ShapeCount = 0x1E0, ShapeStride = 0x14, ShapeRadius = 0xC;
constexpr uint32_t ThingActive = 0x00, ThingFlagsHidden = 0;
// A segment's reach when nothing is hit: far past any weapon's
constexpr float FarReach = 6000.0f;
// A shot's bullet may swing at most this far (cosine) from the crosshair's ray: closer than the muzzle's own offset it is the ray
constexpr float MaxSwingCos = 0.8660254f;
// The game's hit packet (hits.c's Hit) and shot (shot.h)
constexpr uint32_t HitNext = 0x00, HitOwner = 0x08, HitDefinition = 0x10;
constexpr uint32_t ShotType = 0x02, ShotOwner = 0x28, ShotPosition = 0x38, ShotMatrix = 0x50;
constexpr uint8_t ShotTypeNumber = 9;
constexpr float DegreesToUnits = 65536.0f / 360.0f;
constexpr int GunMax = 0x2000;

struct Target
{
    enum Kind
    {
        None,
        Enemy,
        Wall
    } kind = None;
    float distance = FarReach;
    V3 at;
    int enemy = -1, sphere = -1; // (which one, for the log)
    V3 centre;
    float radius = 0;
};

bool Active() { return g_game != nullptr && g_view.aiming; }

bool Logging()
{
    static const bool on = std::getenv("BH_AIM_LOG") != nullptr;
    return on;
}

// The nearest of the enemies' hit spheres the ray meets within `reach`
bool RayEnemies(V3 eye, V3 dir, float reach, float* distance, int* which, int* sphere, V3* centreOut, float* radiusOut)
{
    const uint32_t count = (g_game->characters - g_game->enemies) / g_game->enemySize;
    bool hit = false;
    for (uint32_t i = 0; i < count; i++)
    {
        const uint32_t enemy = g_game->enemies + i * g_game->enemySize;
        if (rd8(enemy + ThingActive) == 0)
        {
            continue;
        }
        const uint32_t table = rd32(enemy + ShapeTable), centres = rd32(enemy + ShapeCentres), n = rd8(enemy + ShapeCount);
        if (table == 0 || centres == 0 || n == 0 || n > 16 || !GuestMemory::Holds(table, n * ShapeStride) ||
            !GuestMemory::Holds(centres, n * 12))
        {
            continue;
        }
        for (uint32_t s = 0; s < n; s++)
        {
            const float radius = Rdf(table + s * ShapeStride + ShapeRadius);
            const V3 centre = Rdv(centres + s * 12);
            if (!(radius > 0) || !Sane(centre))
            {
                continue;
            }
            const V3 m = centre - eye;
            const float along = Dot(m, dir);
            const float off2 = Dot(m, m) - along * along;
            if (along <= 0 || off2 > radius * radius)
            {
                continue;
            }
            const float t = along - std::sqrt(radius * radius - off2);
            if (t < reach && t > 0)
            {
                reach = t;
                *distance = t;
                *which = static_cast<int>(i);
                *sphere = static_cast<int>(s);
                *centreOut = centre;
                *radiusOut = radius;
                hit = true;
            }
        }
    }
    return hit;
}

// The scene's first hit on a segment, by the game's own query (the one its shots use); the vectors live below the stack pointer
bool RayScene(Ps2Cpu* c, V3 from, V3 to, float* distance)
{
    if (g_layout == nullptr || g_layout->sceneQuery == nullptr)
    {
        return false;
    }
    const uint64_t keepSp = c->r[29].ud[0];
    const uint32_t sp = static_cast<uint32_t>(keepSp) - 0x100;
    const uint32_t start = sp + 0x40, end = sp + 0x50, point = sp + 0x60, normal = sp + 0x70, type = sp + 0x80;
    Wrv(start, from);
    Wrv(end, to);
    Wrv(point, {});
    Wrv(normal, {});
    wr32(type, 0);
    uint64_t keep[8];
    for (int i = 0; i < 8; i++)
    {
        keep[i] = c->r[4 + i].ud[0];
    }
    const uint64_t keepV0 = c->r[2].ud[0];
    c->r[29].ud[0] = sp;
    c->r[4].ud[0] = start;
    c->r[5].ud[0] = end;
    c->r[6].ud[0] = point;
    c->r[7].ud[0] = normal;
    c->r[8].ud[0] = 0;
    c->r[9].ud[0] = 0;
    c->r[10].ud[0] = type;
    g_layout->sceneQuery(c);
    const bool hit = c->r[2].uw[0] == 1;
    const V3 at = Rdv(point);
    c->r[29].ud[0] = keepSp;
    for (int i = 0; i < 8; i++)
    {
        c->r[4 + i].ud[0] = keep[i];
    }
    c->r[2].ud[0] = keepV0;
    if (!hit || !Sane(at))
    {
        return false;
    }
    *distance = Length(at - from);
    return true;
}

// What the crosshair's ray reaches: an enemy or the scene first, else nothing within `reach`
Target Probe(Ps2Cpu* c, float reach)
{
    Target t;
    const V3 eye{g_view.eye[0], g_view.eye[1], g_view.eye[2]};
    const V3 dir = Unit({g_view.dir[0], g_view.dir[1], g_view.dir[2]}, {0, 0, 1});
    float wall = reach, enemy = reach;
    const bool seesWall = RayScene(c, eye, eye + dir * reach, &wall);
    const bool seesEnemy = RayEnemies(eye, dir, seesWall ? wall : reach, &enemy, &t.enemy, &t.sphere, &t.centre, &t.radius);
    if (seesEnemy)
    {
        t.kind = Target::Enemy;
        t.distance = enemy;
    }
    else if (seesWall)
    {
        t.kind = Target::Wall;
        t.distance = wall;
    }
    else
    {
        t.distance = reach;
    }
    t.at = eye + dir * t.distance;
    return t;
}

// ---- the crosshair
void DrawCrosshair(Ps2Cpu* c)
{
    if (!Active() || g_rows.crosshair < 0)
    {
        return;
    }
    const int style = ModSettings::Choice(g_rows.crosshair);
    if (style == 0)
    {
        return;
    }
    int rgb[3] = {ColourRgb[0][0], ColourRgb[0][1], ColourRgb[0][2]};
    const int colour = std::clamp(ModSettings::Choice(g_rows.colour), 0, static_cast<int>(std::size(ColourRgb)) - 1);
    std::copy(ColourRgb[colour], ColourRgb[colour] + 3, rgb);
    const Target over = Probe(c, FarReach);
    if (Logging())
    {
        static int lastEnemy = -2, lastSphere = -2;
        if (over.enemy != lastEnemy || over.sphere != lastSphere)
        {
            lastEnemy = over.enemy;
            lastSphere = over.sphere;
            std::fprintf(stderr, "aim: crosshair over %s %d sphere %d at %.0f\n",
                         over.kind == Target::Enemy ? "enemy" : over.kind == Target::Wall ? "wall" : "nothing", over.enemy, over.sphere,
                         over.distance);
        }
    }
    if (ModSettings::Choice(g_rows.mark) != 0 && over.kind == Target::Enemy)
    {
        std::copy(HitRgb, HitRgb + 3, rgb);
    }
    const uint32_t ink = Hud::Rgb(rgb[0], rgb[1], rgb[2]), shade = Hud::Rgb(0, 0, 0, 0x60);
    const int x = 320, y = 224;
    // A bar with a dark edge round it, in boxes that never overlap (the game's boxes drawn over each other do not show)
    auto bar = [&](int x0, int y0, int x1, int y1)
    {
        Hud::Box(c, x0, y0, x1, y1, ink);
        Hud::Box(c, x0 - 1, y0 - 1, x1 + 1, y0, shade);
        Hud::Box(c, x0 - 1, y1, x1 + 1, y1 + 1, shade);
        Hud::Box(c, x0 - 1, y0, x0, y1, shade);
        Hud::Box(c, x1, y0, x1 + 1, y1, shade);
    };
    if (style == 1)
    {
        bar(x - 2, y - 2, x + 2, y + 2);
        return;
    }
    const int gap = style == 3 ? 6 : 4, arm = 8;
    if (style == 2)
    {
        bar(x - 1, y - 1, x + 1, y + 1);
    }
    bar(x - gap - arm, y - 1, x - gap, y + 1);
    bar(x + gap, y - 1, x + gap + arm, y + 1);
    bar(x - 1, y - gap - arm, x + 1, y - gap);
    bar(x - 1, y + gap, x + 1, y + gap + arm);
}

// ---- the shot

// The hit packets now in the game's list (up to a limit)
std::array<uint32_t, 128> Packets(int* count)
{
    std::array<uint32_t, 128> list{};
    int n = 0;
    for (uint32_t h = rd32(g_layout->hitList); h != 0 && n < static_cast<int>(list.size()) && GuestMemory::Holds(h, 0x30);
         h = rd32(h + HitNext))
    {
        list[static_cast<size_t>(n++)] = h;
    }
    *count = n;
    return list;
}

// Turns the shot's matrix and place so that its segment starts where the game would start it and runs toward the crosshair's
// point. The hit definition's data (hits.c, the owner-bound queries): the start's offset and the direction in the matrix's axes
// (+0 and +0xC of the shape), a bone (0xFFFF: the shot's own matrix)
void Aim(Ps2Cpu* c, uint32_t shot, uint32_t packet)
{
    const uint32_t definition = rd32(packet + HitDefinition);
    if (!GuestMemory::Holds(definition, 8))
    {
        return;
    }
    const uint32_t kind = rd32(definition), shape = rd32(definition + 4);
    if (!GuestMemory::Holds(shape, 0x20))
    {
        return;
    }
    if (Logging())
    {
        std::fprintf(stderr, "aim: shot %08x kind %u shape %08x bone %04x length %u\n", shot, kind, shape, rd16(shape + 0x1A),
                     rd16(shape + 0x18));
    }
    // The hit definitions with a start and a direction in the matrix's axes: a segment (kind 1, its bone at +0x1A), a segment with a
    // margin round it and the cone (kinds 3 and 4, bone at +0x1C). Bone-bound ones and the point sweep (kind 2) keep the game's line
    const uint32_t boneAt = kind == 1 ? 0x1A : (kind == 3 || kind == 4) ? 0x1C : 0;
    if (boneAt == 0 || rd16(shape + boneAt) != 0xFFFF)
    {
        return;
    }
    const V3 place = Rdv(shot + ShotPosition);
    V3 axis[3];
    for (uint32_t i = 0; i < 3; i++)
    {
        axis[i] = Rdv(shot + ShotMatrix + 0x10 * i);
    }
    const V3 startLocal = Rdv(shape), directionLocal = Rdv(shape + 0xC);
    auto world = [&](const V3 (&m)[3], V3 v) { return m[0] * v.x + m[1] * v.y + m[2] * v.z; };
    const V3 start = place + world(axis, startLocal);
    const V3 straight = Unit(world(axis, directionLocal), {0, 0, 1});
    const V3 eye{g_view.eye[0], g_view.eye[1], g_view.eye[2]};
    const V3 ray = Unit({g_view.dir[0], g_view.dir[1], g_view.dir[2]}, straight);
    const Target target = Probe(c, FarReach);
    V3 wanted = Unit(target.at - start, ray);
    if (Dot(target.at - start, ray) <= 0 || Dot(wanted, ray) < MaxSwingCos)
    {
        wanted = ray; // (a wall nearer than the muzzle's own reach, or a point behind it: along the ray itself)
    }
    (void)eye;
    // The turn from the game's direction to the wanted one (the shortest arc), applied to the matrix's three axes
    const V3 about = Cross(straight, wanted);
    const float s = Length(about), cosine = Dot(straight, wanted);
    if (s < 1e-6f && cosine > 0)
    {
        return;
    }
    const V3 k = s > 1e-6f ? about * (1.0f / s) : V3{0, 1, 0};
    auto rotate = [&](V3 v) { return v * cosine + Cross(k, v) * s + k * (Dot(k, v) * (1.0f - cosine)); };
    V3 turned[3];
    for (int i = 0; i < 3; i++)
    {
        turned[i] = rotate(axis[i]);
        Wrv(shot + ShotMatrix + 0x10 * static_cast<uint32_t>(i), turned[i]);
    }
    Wrv(shot + ShotPosition, start - world(turned, startLocal));
    if (Logging() && target.kind == Target::Enemy)
    {
        // How near each line passes the sphere the crosshair is over: the game's own and the one turned onto it
        auto miss = [&](V3 direction)
        {
            const V3 m = target.centre - start;
            return Length(m - direction * Dot(m, direction));
        };
        std::fprintf(stderr, "aim: the game's line passes %.0f from the sphere's centre, ours %.0f (the sphere is %.0f across)\n",
                     miss(straight), miss(wanted), target.radius);
    }
    if (Logging())
    {
        std::fprintf(stderr, "aim: start %.1f %.1f %.1f toward %.3f %.3f %.3f (%s %d at %.0f), was %.3f %.3f %.3f\n", start.x, start.y,
                     start.z, wanted.x, wanted.y, wanted.z,
                     target.kind == Target::Enemy ? "enemy" : target.kind == Target::Wall ? "wall" : "nothing", target.enemy,
                     target.distance, straight.x, straight.y, straight.z);
    }
}
}

void Use(const Layout& layout) { g_layout = &layout; }

void AddSettings()
{
    // (on the page while the First person view is chosen)
    static const int view = ModSettings::Find(ModernCamera::SettingsTab, "View");
    constexpr bool (*chosen)() = [] { return ModSettings::Choice(view) == 2; };
    g_rows.freeAim = ModSettings::Add({ModernCamera::SettingsTab, Group, "Free aim",
                                       "Her shots go where the crosshair points, up and down too",
                                       OnOff, 0, nullptr, nullptr, chosen});
    g_rows.sensitivity = ModSettings::Add({ModernCamera::SettingsTab, Group, "Aim speed",
                                           "How fast the aim turns while she aims, times the look's speed",
                                           SensitivityLabels, SensitivityStart, nullptr, nullptr, chosen});
    g_rows.crosshair = ModSettings::Add({ModernCamera::SettingsTab, Group, "Aim crosshair", "Shown in the middle while she aims",
                                         CrosshairLabels, 2, nullptr, nullptr, chosen});
    g_rows.colour = ModSettings::Add({ModernCamera::SettingsTab, Group, "Aim cross colour", "The crosshair's colour", ColourLabels, 0, nullptr, nullptr, chosen});
    g_rows.mark = ModSettings::Add({ModernCamera::SettingsTab, Group, "Mark enemies", "The crosshair turns red over an enemy",
                                    OffOn, 1, nullptr, nullptr, chosen});
    Hud::Add(DrawCrosshair);
}

void KeyboardLook(float* stickX, float* stickY)
{
    if (ps2_menus_open() != 0)
    {
        return;
    }
    *stickX += static_cast<float>(ps2_control_held("look_right") - ps2_control_held("look_left"));
    *stickY += static_cast<float>(ps2_control_held("look_up") - ps2_control_held("look_down"));
}

bool FreeAim() { return g_rows.freeAim >= 0 && ModSettings::Choice(g_rows.freeAim) == 0; }

float Sensitivity()
{
    const int n = static_cast<int>(std::size(SensitivityValues));
    return SensitivityValues[std::clamp(g_rows.sensitivity >= 0 ? ModSettings::Choice(g_rows.sensitivity) : SensitivityStart, 0, n - 1)];
}

void Publish(const ModernCamera::Layout& layout, const View& view)
{
    g_game = &layout;
    g_view = view;
}

void Retire() { g_view.aiming = false; }

void GunElevation(Ps2Cpu* c, Ps2Function original)
{
    const bool hold = Active() && FreeAim() && c->r[4].uw[0] == g_view.record;
    original(c);
    if (hold)
    {
        const int units = static_cast<int>(std::floor(g_view.pitchDegrees * DegreesToUnits + 0.5f));
        wr16(g_view.record + g_game->field.GunElevation, static_cast<uint16_t>(std::clamp(units, -GunMax, GunMax)));
    }
}

void Fire(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    if (Logging())
    {
        std::fprintf(stderr, "aim: Shot_Fire for %08x item %u (her record %08x, aiming %d, free aim %d)\n", record, c->r[7].uw[0] & 0xFF,
                     g_view.record, Active() ? 1 : 0, FreeAim() ? 1 : 0);
    }
    if (!(Active() && FreeAim() && record == g_view.record && g_layout != nullptr))
    {
        original(c);
        return;
    }
    int before = 0;
    const std::array<uint32_t, 128> was = Packets(&before);
    original(c);
    int after = 0;
    const std::array<uint32_t, 128> now = Packets(&after);
    for (int i = 0; i < after; i++)
    {
        const uint32_t packet = now[static_cast<size_t>(i)];
        if (std::find(was.begin(), was.begin() + before, packet) != was.begin() + before)
        {
            continue;
        }
        const uint32_t shot = rd32(packet + HitOwner);
        if (GuestMemory::Holds(shot, 0x90) && rd8(shot + ShotType) == ShotTypeNumber && rd32(shot + ShotOwner) == record)
        {
            Aim(c, shot, packet);
        }
    }
}
}
