// re4_effects_render FOLDER OWNER SET STEPS OUT_PREFIX [NAME OWNER ...]: an RE4 effect set played offline (re4_effects.h) on a stand-in
// Ganado (its parts where a standing one's are: 0 the hips 1000 mm up, 3 the chest 1450, 4 the neck 1600), seen from 2.4 m in front
// at head height, each step rasterised in software (textured sprites and strips blended as RE4's six blend types, effect models with
// a depth buffer) into OUT_PREFIXnnn.rgba (u32 width, u32 height, RGBA), for checking an effect looks as RE4's does before it's
// drawn in a game. The library is folder/em10 (owner 16) and folder/Core (owner 0) unless NAME OWNER pairs are given.
#include "re4_effects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

using namespace re4::effects;

namespace
{
constexpr int Width = 640, Height = 480;
constexpr float Fov = 0.9f;        // vertical field of view (radians)

struct StandIn final : Host
{
    int marker = 0;
    bool Part(const void*, int part, Mtx& world) const override
    {
        static const float heights[] = {1000, 1100, 1300, 1450, 1600, 1700};
        world = Identity();
        world[1][3] = heights[std::clamp(part, 0, 5)];
        return true;
    }
    int PartCount(const void*) const override { return 34; }
    Vec3 OwnerTurn(const void*) const override { return {0, 0, 0}; }
    float Floor(const Vec3&) const override { return 0.0f; }
    Vec3 CameraEye() const override { return {0, 1500, -2400}; }
    Vec3 CameraUp() const override { return {0, 1, 0}; }
    Vec3 CameraTarget() const override { return {0, 1300, 0}; }
};

struct Canvas
{
    std::vector<float> rgb = std::vector<float>(Width * Height * 3, 0.08f);
    std::vector<float> depth = std::vector<float>(Width * Height, 1e30f);
};

// view space: x right, y up, z forward from the eye
Vec3 ToView(const Vec3& p, const Host& h)
{
    Vec3 eye = h.CameraEye(), t = h.CameraTarget(), up = h.CameraUp();
    Vec3 f = {t[0] - eye[0], t[1] - eye[1], t[2] - eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    f = {f[0] / fl, f[1] / fl, f[2] / fl};
    Vec3 r = {up[1] * f[2] - up[2] * f[1], up[2] * f[0] - up[0] * f[2], up[0] * f[1] - up[1] * f[0]};
    float rl = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    r = {r[0] / rl, r[1] / rl, r[2] / rl};
    Vec3 u = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
    Vec3 d = {p[0] - eye[0], p[1] - eye[1], p[2] - eye[2]};
    return {d[0] * r[0] + d[1] * r[1] + d[2] * r[2], d[0] * u[0] + d[1] * u[1] + d[2] * u[2], d[0] * f[0] + d[1] * f[1] + d[2] * f[2]};
}

bool Project(const Vec3& v, float& sx, float& sy)
{
    if (v[2] < 10.0f)
    {
        return false;
    }
    float k = (Height / 2.0f) / std::tan(Fov / 2.0f);
    sx = Width / 2.0f + v[0] / v[2] * k;
    sy = Height / 2.0f - v[1] / v[2] * k;
    return true;
}

// one pixel blended as esp_sub.cpp's bl table: 0 alpha, 1 alpha added, 2 added, 3 dst x src + dst, 4 dst x src, 5 alpha over 1-src
void Blend(Canvas& c, int x, int y, const float s[4], int blend)
{
    float* d = &c.rgb[(static_cast<std::size_t>(y) * Width + x) * 3];
    for (int k = 0; k < 3; k++)
    {
        float out;
        switch (blend)
        {
        case 0: out = s[k] * s[3] + d[k] * (1 - s[3]); break;
        case 1: out = s[k] * s[3] + d[k]; break;
        case 2: out = s[k] + d[k]; break;
        case 3: out = d[k] * s[k] + d[k]; break;
        case 4: out = d[k] * s[k]; break;
        default: out = s[k] * s[3] + d[k] * (1 - s[k]); break;
        }
        d[k] = std::min(out, 1.0f);
    }
}

// a textured triangle in screen space (u, v per corner), depth tested against `z` when `depthTest`
void Triangle(Canvas& c, const float (&x)[3], const float (&y)[3], const float (&z)[3], const float (&u)[3], const float (&v)[3],
              const Picture& pic, const std::array<float, 4>& modulate, int blend, bool depthWrite)
{
    int x0 = std::max(0, static_cast<int>(std::floor(std::min({x[0], x[1], x[2]}))));
    int x1 = std::min(Width - 1, static_cast<int>(std::ceil(std::max({x[0], x[1], x[2]}))));
    int y0 = std::max(0, static_cast<int>(std::floor(std::min({y[0], y[1], y[2]}))));
    int y1 = std::min(Height - 1, static_cast<int>(std::ceil(std::max({y[0], y[1], y[2]}))));
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::fabs(area) < 1e-6f || pic.rgba.empty())
    {
        return;
    }
    for (int py = y0; py <= y1; py++)
    {
        for (int px = x0; px <= x1; px++)
        {
            float fx = px + 0.5f, fy = py + 0.5f;
            float w0 = ((x[1] - fx) * (y[2] - fy) - (x[2] - fx) * (y[1] - fy)) / area;
            float w1 = ((x[2] - fx) * (y[0] - fy) - (x[0] - fx) * (y[2] - fy)) / area;
            float w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0)
            {
                continue;
            }
            float depth = w0 * z[0] + w1 * z[1] + w2 * z[2];
            std::size_t at = static_cast<std::size_t>(py) * Width + px;
            if (depth > c.depth[at])
            {
                continue;
            }
            float tu = w0 * u[0] + w1 * u[1] + w2 * u[2], tv = w0 * v[0] + w1 * v[1] + w2 * v[2];
            int ix = static_cast<int>(std::floor((tu - std::floor(tu)) * pic.width)) % pic.width;
            int iy = static_cast<int>(std::floor((tv - std::floor(tv)) * pic.height)) % pic.height;
            const std::uint8_t* t = &pic.rgba[(static_cast<std::size_t>(iy) * pic.width + ix) * 4];
            float s[4];
            for (int k = 0; k < 4; k++)
            {
                s[k] = std::min(t[k] / 255.0f * modulate[k], 1.0f);
            }
            if (s[3] <= 4.0f / 255.0f && blend != 2 && blend != 3 && blend != 4)
            {
                continue;     // (CommonStateSet's alpha compare)
            }
            Blend(c, px, py, s, blend);
            if (depthWrite)
            {
                c.depth[at] = depth;
            }
        }
    }
}

void Quad(Canvas& c, const Host& h, const std::array<Vec3, 4>& world, const std::array<float, 4>& us, const std::array<float, 4>& vs,
          const Picture& pic, const std::array<float, 4>& modulate, int blend)
{
    float sx[4], sy[4], sz[4];
    for (int i = 0; i < 4; i++)
    {
        Vec3 v = ToView(world[i], h);
        if (!Project(v, sx[i], sy[i]))
        {
            return;
        }
        sz[i] = v[2];
    }
    const int tris[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (const auto& t : tris)
    {
        float x[3], y[3], z[3], u[3], v[3];
        for (int k = 0; k < 3; k++)
        {
            x[k] = sx[t[k]];
            y[k] = sy[t[k]];
            z[k] = sz[t[k]];
            u[k] = us[t[k]];
            v[k] = vs[t[k]];
        }
        Triangle(c, x, y, z, u, v, pic, modulate, blend, false);
    }
}

void Render(const Library& lib, const Frame& f, const Host& h, Canvas& c)
{
    // the models first, writing depth; then the sprites over them, depth tested, not written (CommonStateSet's GXSetZMode(1, 3, 0))
    for (const auto& m : f.models)
    {
        const Model* model = lib.FindModel(m.model);
        if (model == nullptr)
        {
            continue;
        }
        for (const auto& t : model->triangles)
        {
            if (static_cast<std::size_t>(t.bone) >= m.bones.size() || static_cast<std::size_t>(t.texture) >= model->textures.size())
            {
                continue;
            }
            float x[3], y[3], z[3], u[3], v[3];
            bool ok = true;
            for (int k = 0; k < 3; k++)
            {
                Vec3 view = ToView(Apply(m.bones[t.bone], t.corners[k].place), h);
                ok = ok && Project(view, x[k], y[k]);
                z[k] = view[2];
                u[k] = t.corners[k].u;
                v[k] = t.corners[k].v;
            }
            if (ok)
            {
                // (the model's own colour isn't applied: how its draw uses it isn't established)
                Triangle(c, x, y, z, u, v, model->textures[t.texture], {1, 1, 1, m.fade}, 0, true);
            }
        }
    }
    for (const auto& s : f.sprites)
    {
        const Texture* t = lib.FindTexture(s.texture);
        if (t == nullptr)
        {
            continue;
        }
        std::array<Vec3, 4> world;
        const float corner[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        Vec3 eye = h.CameraEye(), target = h.CameraTarget(), up = h.CameraUp();
        Vec3 fwd = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
        Vec3 right = {up[1] * fwd[2] - up[2] * fwd[1], up[2] * fwd[0] - up[0] * fwd[2], up[0] * fwd[1] - up[1] * fwd[0]};
        float rl = std::sqrt(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
        right = {right[0] / rl, right[1] / rl, right[2] / rl};
        Vec3 vup = {fwd[1] * right[2] - fwd[2] * right[1], fwd[2] * right[0] - fwd[0] * right[2], fwd[0] * right[1] - fwd[1] * right[0]};
        float ul = std::sqrt(vup[0] * vup[0] + vup[1] * vup[1] + vup[2] * vup[2]);
        vup = {vup[0] / ul, vup[1] / ul, vup[2] / ul};
        for (int i = 0; i < 4; i++)
        {
            float lx = (s.anchorX + corner[i][0]) * s.sizeX * (s.flipS ? -1 : 1);
            float ly = (s.anchorY + corner[i][1]) * s.sizeY * (s.flipT ? -1 : 1);
            if (s.facing)
            {
                float c0 = std::cos(s.turnZ), s0 = std::sin(s.turnZ);
                float rx = lx * c0 - ly * s0, ry = lx * s0 + ly * c0;
                for (int k = 0; k < 3; k++)
                {
                    world[i][k] = s.place[k] + right[k] * rx + vup[k] * ry;
                }
            }
            else
            {
                Vec3 o = ApplySR(s.turn, {lx, ly, 0});
                world[i] = {s.place[0] + o[0], s.place[1] + o[1], s.place[2] + o[2]};
            }
        }
        Quad(c, h, world, {0, 1, 1, 0}, {1, 1, 0, 0}, t->patterns[static_cast<std::size_t>(s.pattern)], s.modulate, s.blend);
    }
    for (const auto& st : f.strips)
    {
        const Texture* t = lib.FindTexture(st.texture);
        if (t == nullptr)
        {
            continue;
        }
        for (std::size_t i = 0; i < st.quads.size(); i++)
        {
            const auto& q = st.quads[i];
            const auto& uv = st.uvs[i];
            // EspStrip_draw_poly's order v0 v1 v3 v2, s across, t along
            std::array<Vec3, 4> world = {q[0], q[1], q[3], q[2]};
            Quad(c, h, world, {uv[0], uv[0] + uv[2], uv[0] + uv[2], uv[0]}, {uv[1], uv[1], uv[1] + uv[3], uv[1] + uv[3]},
                 t->patterns[static_cast<std::size_t>(st.pattern)], st.modulate, st.blend);
        }
    }
}
}

int main(int argc, char** argv)
{
    if (argc < 6)
    {
        std::fprintf(stderr, "re4_effects_render FOLDER OWNER SET STEPS OUT_PREFIX [NAME OWNER ...]\n");
        return 1;
    }
    Library lib;
    std::string error;
    std::vector<std::pair<std::string, int>> files = {{"em10", 16}, {"Core", 0}};
    if (argc > 6)
    {
        files.clear();
        for (int i = 6; i + 1 < argc; i += 2)
        {
            files.push_back({argv[i], std::atoi(argv[i + 1])});
        }
    }
    for (const auto& [name, owner] : files)
    {
        if (!lib.Load(argv[1], name, owner, error))
        {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
    }
    StandIn host;
    Player player(lib);
    int dummy = 0;
    if (!player.Spawn(std::atoi(argv[2]), static_cast<int>(std::strtol(argv[3], nullptr, 0)), &dummy, -1, nullptr, nullptr))
    {
        std::fprintf(stderr, "no set %s of owner %s\n", argv[3], argv[2]);
        return 1;
    }
    int steps = std::atoi(argv[4]);
    for (int step = 0; step < steps; step++)
    {
        player.Step(host);
        Canvas c;
        Render(lib, player.Drawn(), host, c);
        char name[512];
        std::snprintf(name, sizeof(name), "%s%03d.rgba", argv[5], step);
        std::ofstream out(name, std::ios::binary);
        std::uint32_t size[2] = {Width, Height};
        out.write(reinterpret_cast<const char*>(size), 8);
        for (std::size_t i = 0; i < c.rgb.size() / 3; i++)
        {
            std::uint8_t px[4] = {static_cast<std::uint8_t>(c.rgb[i * 3] * 255), static_cast<std::uint8_t>(c.rgb[i * 3 + 1] * 255),
                                  static_cast<std::uint8_t>(c.rgb[i * 3 + 2] * 255), 255};
            out.write(reinterpret_cast<const char*>(px), 4);
        }
        std::printf("step %d: %zu sprites, %zu strips, %zu models\n", step, player.Drawn().sprites.size(), player.Drawn().strips.size(),
                    player.Drawn().models.size());
    }
    for (const auto& [id, n] : player.Unplayed())
    {
        std::printf("not played: %#x (%d times)\n", id, n);
    }
    return 0;
}
