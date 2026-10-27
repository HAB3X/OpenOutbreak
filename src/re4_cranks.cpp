// Resident Evil 4's cranks in Outbreak (re4_objects.h): turned by the player as r202's crank is by Leon, faster the more the
// action key is pressed, and a flag of the Studio's rules set once it's turned all the way
#include "re4_objects_parts.h"

#include "modern_camera.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Re4Objects::Cranks
{
namespace
{
using namespace Parts;

// A crank's area (tools/bh_studio.py's CRANK_MARK and the fields after it): 13 the object, 14 the player's crank motion, 15 its last
// frame, 16 the frames between the crank's turn samples, 17 their count, 18 the flag set once it's turned all the way (0 none), 19
// how far it raises (mm), 20 and 21 where the player stands (crank-local x and z mm, floats), 22 his turn against the crank's (a
// float), 23 and 24 the eight speeds (frames a game frame, in quarters, a byte each), 25 the point in front of the player the area
// tests (mm), from 26 the crank's turn samples (radians, floats), 37 and 38 the sounds played as the motion crosses the three
// frames in 39 (a byte each), 40 the sound once it's all the way round
constexpr int MaxSamples = 11;
constexpr int Levels = 8;

// r202_operateCrank: `accel` counts up to 8 a game frame, after which `spd` falls by 5; a press of the action key adds `accel` to
// `spd` (at most 159) and starts `accel` again; the speed's level is spd / 20 (at most 7); the wall rises (level + 1) x 3 mm a
// game frame
constexpr int AccelMost = 8, SpeedFall = 5, SpeedMost = 159, SpeedPerLevel = 20;
constexpr float RisePerLevel = 3.0f;
// the characters' RE4 motions are stretched to two of Outbreak's frames a game frame (tools/guest/re4_player_motion.py)
constexpr float OutbreakFrames = 2.0f;
// how far short of a wall the camera's eye is kept when it's pulled in (cm)
constexpr float EyeShortOfWall = 15.0f;

struct Crank
{
    bool known = false;         // its matrix read from the game's table
    bool moved = false;         // turned from it (then written every frame: the game writes it again now and then)
    bool turning = false;
    bool done = false;          // turned all the way (r202: the area is switched off for good)
    float m[16] = {};
    float phase = 0;            // the motions' frame (RE4's)
    int speed = 0, accel = 0;
    float risen = 0;            // mm
    int frames = 0;             // game frames it's been turned for (the camera's time)
    uint32_t camera = 0;        // its camera's area (tools/bh_studio.py's CRANK_CAMERA_MARK), 0 none
    PlayerMotion played;
};

std::array<Crank, MaxObjects> g_cranks;

float FloatField(uint32_t area, int number)
{
    uint32_t w = static_cast<uint32_t>(Field(area, number));
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

float Speed(uint32_t area, int level)
{
    uint32_t word = static_cast<uint32_t>(Field(area, 23 + level / 4));
    return static_cast<float>((word >> (8 * (level % 4))) & 0xFF) / 4.0f;
}

// The crank's turn about its z (radians) at `frame` of its motion
float Turn(uint32_t area, float frame)
{
    int last = Field(area, 15), step = Field(area, 16), count = Field(area, 17);
    int whole = static_cast<int>(frame);
    float a = Sampled(whole, last, step, count, [&](int i) { return FloatField(area, 26 + i); });
    float b = Sampled(whole + 1, last, step, count, [&](int i) { return FloatField(area, 26 + i); });
    return a + (b - a) * (frame - static_cast<float>(whole));
}

// The crank's matrix turned about its own z by `turn`
void Pose(uint32_t object, const Crank& crank, float turn)
{
    float c = std::cos(turn), s = std::sin(turn);
    float out[16];
    std::memcpy(out, crank.m, sizeof(out));
    for (int k = 0; k < 3; k++)
    {
        out[k] = c * crank.m[k] + s * crank.m[4 + k];       // the x row: x cos + y sin
        out[4 + k] = -s * crank.m[k] + c * crank.m[4 + k];  // the y row: -x sin + y cos
    }
    WriteMatrix(object, out);
}

// CamCtrl.CutCall(3): r202's camera 3, crank-local, its keys' eyes and points looked at in straight lines between their frames
void HoldCamera(const Crank& crank)
{
    uint32_t area = crank.camera;
    int keys = std::clamp(Field(area, 14), 1, 3);
    auto key = [&](int k, int i) { return FloatField(area, 15 + 8 * k + i); };
    int k = 0;
    while (k + 1 < keys && Field(area, 15 + 8 * (k + 1)) <= crank.frames)
    {
        k++;
    }
    float t = 0;
    if (k + 1 < keys)
    {
        float from = static_cast<float>(Field(area, 15 + 8 * k)), to = static_cast<float>(Field(area, 15 + 8 * (k + 1)));
        t = std::clamp((static_cast<float>(crank.frames) - from) / std::max(1.0f, to - from), 0.0f, 1.0f);
    }
    int next = std::min(k + 1, keys - 1);
    auto at = [&](int i) { return (key(k, i) + (key(next, i) - key(k, i)) * t) / 10.0f; };      // mm to centimetres
    float ax = std::sqrt(crank.m[0] * crank.m[0] + crank.m[2] * crank.m[2]), az = std::sqrt(crank.m[8] * crank.m[8] + crank.m[10] * crank.m[10]);
    auto room = [&](float x, float y, float z, float (&out)[3]) {
        out[0] = crank.m[12] + x * crank.m[0] / ax + z * crank.m[8] / az;
        out[1] = crank.m[13] + y;
        out[2] = crank.m[14] + x * crank.m[2] / ax + z * crank.m[10] / az;
    };
    float eye[3], look[3];
    room(at(1), at(2), at(3), eye);
    room(at(4), at(5), at(6), look);
    // RE4's cut is r202's: placed in an Outbreak room its eye can land behind a wall, so the eye is brought in along its line to
    // the point looked at, to just inside the first wall from its side (the room's own walls between may still stand in front)
    float crossing = WallCrossing(eye, look);
    if (crossing <= 1.0f)
    {
        float length = std::sqrt((eye[0] - look[0]) * (eye[0] - look[0]) + (eye[1] - look[1]) * (eye[1] - look[1]) + (eye[2] - look[2]) * (eye[2] - look[2]));
        float toward = std::min(1.0f, crossing + EyeShortOfWall / std::max(length, 1.0f));
        for (int a = 0; a < 3; a++)
        {
            eye[a] += (look[a] - eye[a]) * toward;
        }
    }
    ModernCamera::Hold(eye, look, key(k, 7) + (key(next, 7) - key(k, 7)) * t);
}

void End(Ps2Cpu* c, Crank& crank, uint32_t player)
{
    crank.played.Finish(c, player);
    crank.turning = false;
    if (crank.camera != 0)
    {
        ModernCamera::Release();        // CamCtrl.Comeback(0)
    }
}
}

void Camera(uint32_t area)
{
    int object = Field(area, 13);
    if (object >= 0 && object < MaxObjects)
    {
        g_cranks[static_cast<size_t>(object)].camera = area;
    }
}

void Reset()
{
    if (Holding())
    {
        ModernCamera::Release();
    }
    g_cranks.fill(Crank{});
}

bool Holding()
{
    return std::any_of(g_cranks.begin(), g_cranks.end(), [](const Crank& crank) { return crank.turning; });
}

void Area(Ps2Cpu* c, uint32_t area, const Input& input)
{
    int object = Field(area, 13), count = Field(area, 17), last = Field(area, 15);
    if (object < 0 || object >= MaxObjects || count < 2 || count > MaxSamples || Field(area, 16) < 1 || last < 1)
    {
        return;
    }
    Crank& crank = g_cranks[static_cast<size_t>(object)];
    if (!crank.known)
    {
        ReadMatrix(static_cast<uint32_t>(object), crank.m);
        crank.known = true;
    }
    const Layout& game = Game();
    uint32_t player = input.player;
    if (!crank.turning && !crank.done && input.action && !AnyHolding())
    {
        // the area's test: the point in front of the player (sce_at.cpp's front, hit_type bit 0) inside it
        float facing = Facing(player), ahead = static_cast<float>(Field(area, 25)) / 10.0f;
        if (!Inside(area, input.x + ahead * std::sin(facing), input.z + ahead * std::cos(facing)))
        {
            return;
        }
        // r202_operateCrank: the player put at the crank's place for him, turned to its turn less a quarter
        float ax = std::sqrt(crank.m[0] * crank.m[0] + crank.m[2] * crank.m[2]), az = std::sqrt(crank.m[8] * crank.m[8] + crank.m[10] * crank.m[10]);
        float px = FloatField(area, 20) / 10.0f, pz = FloatField(area, 21) / 10.0f;
        WriteFloat(player + game.playerX, crank.m[12] + px * crank.m[0] / ax + pz * crank.m[8] / az);
        WriteFloat(player + game.playerZ, crank.m[14] + px * crank.m[2] / ax + pz * crank.m[10] / az);
        SetFacing(player, std::atan2(crank.m[8], crank.m[10]) + FloatField(area, 22));
        crank.turning = true;
        crank.frames = 0;
        crank.phase = 0;
        crank.speed = 0;
        crank.accel = 0;
        if (HasMotions(Character(player)))
        {
            crank.played.Start(c, player, static_cast<uint16_t>(Field(area, 14)));
        }
        if (Logging())
        {
            fprintf(stderr, "re4 cranks: object %d, the player turning it (%.0f of %d mm)%s\n", object, crank.risen, Field(area, 19),
                    crank.played.playing ? ", playing the crank" : "");
        }
        return;
    }
    if (crank.turning)
    {
        if (crank.camera != 0)
        {
            HoldCamera(crank);
        }
        crank.frames++;
        if (++crank.accel > AccelMost)
        {
            crank.accel = AccelMost;
            crank.speed = std::max(0, crank.speed - SpeedFall);
        }
        int level = std::min(crank.speed / SpeedPerLevel, Levels - 1);
        float before = crank.phase;
        crank.phase = std::fmod(crank.phase + Speed(area, level), static_cast<float>(last));
        // MotionCheckCrossFrame: the turn's two sounds as the motion crosses each of the three frames
        uint32_t frames = static_cast<uint32_t>(Field(area, 39));
        for (int k = 0; k < 3; k++)
        {
            float at = static_cast<float>((frames >> (8 * k)) & 0xFF);
            bool crossed = crank.phase >= before ? (before < at && at <= crank.phase) : (before < at || at <= crank.phase);
            if (crossed)
            {
                PlaySound(Field(area, 37), nullptr);
                PlaySound(Field(area, 38), nullptr);
            }
        }
        crank.risen += static_cast<float>(level + 1) * RisePerLevel;
        crank.moved = true;
        crank.played.playing = crank.played.Still(player);
        if (crank.played.playing)
        {
            crank.played.SetFrame(player, crank.phase * OutbreakFrames);
        }
        if (crank.risen >= static_cast<float>(Field(area, 19)))
        {
            crank.done = true;
            PlaySound(Field(area, 40), nullptr);
            End(c, crank, player);
            if (Field(area, 18) > 0)
            {
                SetFlag(Field(area, 18));
            }
            if (Logging())
            {
                fprintf(stderr, "re4 cranks: object %d turned all the way, flag %d set\n", object, Field(area, 18));
            }
        }
        else if (input.cancel)
        {
            End(c, crank, player);
            if (Logging())
            {
                fprintf(stderr, "re4 cranks: object %d let go at %.0f mm\n", object, crank.risen);
            }
        }
        else if (input.action)
        {
            crank.speed = std::min(SpeedMost, crank.speed + crank.accel);
            crank.accel = 0;
        }
    }
    if (crank.moved)
    {
        Pose(static_cast<uint32_t>(object), crank, Turn(area, crank.phase));
    }
}
}
