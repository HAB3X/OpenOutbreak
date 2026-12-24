// Audio cues (audio_cues.h)
#include "audio_cues.h"

#include "controls.h"
#include "guest_memory.h"
#include "mod_settings.h"
#include "pointer.h"
#include "ps2/iop.h"
#include "ps2/sound.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace AudioCues
{
namespace
{
using Clock = std::chrono::steady_clock;

// The runtime's trigger areas (docs/research/script-ops.md): the list is at gp - 25000, +40 the next area, +48 the tag, +49 the
// subtype, +60 the active byte; the quad's four (x, z) corners from +0
constexpr uint32_t AreaListFromGp = 25000, AreaNext = 40, AreaTag = 48, AreaSubtype = 49, AreaActive = 60;
constexpr uint32_t PlayerPosition = 0x38, PlayerFacing = 0x92;
constexpr int MaxAreas = 512;
constexpr float Pi = 3.14159265f;

enum Kind
{
    Door,
    Pickup,
    KindCount,
};

int g_doorsRow = -1, g_pickupsRow = -1, g_rangeRow = -1, g_volumeRow = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
const char* const Ranges[] = {"Near", "Medium", "Far", nullptr};
constexpr float RangeUnits[] = {400.0f, 800.0f, 1500.0f};
const char* const Volumes[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", nullptr};

// One tone playing: its pitch, how far through it is, and its two sides' gains
struct Tone
{
    float step;         // the phase's step a sample (radians)
    float phase;
    float left, right;  // gains, 1 is a full tone
    uint32_t delay;     // samples before it starts
    uint32_t length;    // samples it lasts (its envelope falls over them)
    uint32_t at;
};
std::vector<Tone> g_tones; // under the sound lock

constexpr float SampleRate = 48000.0f;
constexpr float TonePeak = 7000.0f; // of a 16 bit sample

void Mix(int32_t* stereo, uint32_t frames)
{
    for (auto tone = g_tones.begin(); tone != g_tones.end();)
    {
        uint32_t i = 0;
        for (; i < frames && tone->at < tone->length + tone->delay; i++, tone->at++)
        {
            if (tone->at < tone->delay)
            {
                continue;
            }
            const float t = static_cast<float>(tone->at - tone->delay) / static_cast<float>(tone->length);
            // A short rise, then a fall: no click at either end
            const float envelope = std::min(t * 40.0f, 1.0f) * (1.0f - t) * (1.0f - t);
            const float sample = std::sin(tone->phase) * envelope * TonePeak;
            tone->phase += tone->step;
            if (tone->phase > 2 * Pi)
            {
                tone->phase -= 2 * Pi;
            }
            stereo[2 * i] += static_cast<int32_t>(sample * tone->left);
            stereo[2 * i + 1] += static_cast<int32_t>(sample * tone->right);
        }
        tone = tone->at >= tone->length + tone->delay ? g_tones.erase(tone) : tone + 1;
    }
}

bool g_mixing = false;

// A tone of `hertz` for `milliseconds`, `later` milliseconds from now, at `gain` (0 to 1) from `pan` (-1 left to 1 right)
void Play(float hertz, float milliseconds, float later, float gain, float pan)
{
    auto lock = Ps2::SoundLock();
    if (!g_mixing)
    {
        Ps2::SoundAddMixer(Mix);
        g_mixing = true;
    }
    // Equal power across the sides
    const float angle = (pan + 1.0f) * Pi / 4.0f;
    g_tones.push_back({2 * Pi * hertz / SampleRate, 0.0f, gain * std::cos(angle), gain * std::sin(angle),
                       static_cast<uint32_t>(later * SampleRate / 1000.0f), static_cast<uint32_t>(milliseconds * SampleRate / 1000.0f), 0});
}

int Choice(int row) { return row >= 0 ? ModSettings::Choice(row) : 0; }

struct Nearest
{
    bool found = false;
    float distance = 0;
    float pan = 0;
};

// A coordinate of an area's quad: the runtime records keep them as ints (the room file's way) in File 2's zoo, where read as floats
// they are tiny denormal numbers; a real float is taken as it is
bool Coordinate(uint32_t word, float& out)
{
    float f;
    std::memcpy(&f, &word, 4);
    if (word != 0 && std::fabs(f) < 1e-6f)
    {
        out = static_cast<float>(static_cast<int32_t>(word));
    }
    else if (std::isfinite(f) && std::fabs(f) < 1e6f)
    {
        out = f;
    }
    else
    {
        return false;
    }
    return std::fabs(out) < 1e6f;
}

// The thing's centre: the mean of the quad's four (x, z) corners
bool Centre(uint32_t area, float& x, float& z)
{
    float sx = 0, sz = 0;
    for (int n = 0; n < 4; n++)
    {
        float cx, cz;
        if (!Coordinate(Pointer::Word(area + 8 * n), cx) || !Coordinate(Pointer::Word(area + 8 * n + 4), cz))
        {
            return false;
        }
        sx += cx;
        sz += cz;
    }
    x = sx / 4;
    z = sz / 4;
    return true;
}

Clock::time_point g_next[KindCount];
uint32_t g_lastHead = 0;
}

void Use()
{
    g_doorsRow = ModSettings::Add({"Sound", "Cues", "Door cues", "A low tone from the side a door is on", OffOn, 0});
    g_pickupsRow = ModSettings::Add({"Sound", nullptr, "Pickup cues", "A high double tone toward things to take", OffOn, 0});
    g_rangeRow = ModSettings::Add({"Sound", nullptr, "Cue range", "How far the cues reach: near, medium, far", Ranges, 1});
    g_volumeRow = ModSettings::Add({"Sound", nullptr, "Cue volume", "How loud the cues are, 0 to 10", Volumes, 6});
}

void Frame(Ps2Cpu* c, const PartnerAi::Layout& game, uint32_t areaList)
{
    const bool wanted[KindCount] = {Choice(g_doorsRow) != 0, Choice(g_pickupsRow) != 0};
    if (!wanted[Door] && !wanted[Pickup])
    {
        return;
    }
    if (Pointer::Byte(game.playMode) != 0 || !BiohazardControls::InPlay() || Pointer::Byte(game.characters) == 0)
    {
        static int said = 0;
        if (said++ % 600 == 0)
        {
            Ps2::Log("cues: not now (play mode %u, in play %d, player active %u)", Pointer::Byte(game.playMode), BiohazardControls::InPlay() ? 1 : 0,
                     Pointer::Byte(game.characters));
        }
        return;
    }
    const uint32_t player = game.characters;
    float px, pz;
    const uint32_t xb = Pointer::Word(player + PlayerPosition), zb = Pointer::Word(player + PlayerPosition + 8);
    std::memcpy(&px, &xb, 4);
    std::memcpy(&pz, &zb, 4);
    const float facing = static_cast<float>(Pointer::Half(player + PlayerFacing)) * 2 * Pi / 65536.0f;
    const uint32_t head = Pointer::Word(areaList != 0 ? areaList : c->r[28].uw[0] - AreaListFromGp);
    if (!GuestMemory::Holds(head, 64))
    {
        static int said = 0;
        if (said++ % 600 == 0)
        {
            Ps2::Log("cues: no area list: gp %08x, the word at gp - %u is %08x", c->r[28].uw[0], AreaListFromGp, head);
        }
        return;
    }
    if (head != g_lastHead)
    {
        // A new room: the cues start from its first moment
        g_lastHead = head;
        int tags[16] = {};
        int total = 0;
        for (uint32_t area = head; area != 0 && GuestMemory::Holds(area, 64) && total < MaxAreas; area = Pointer::Word(area + AreaNext), total++)
        {
            tags[Pointer::Byte(area + AreaTag) & 15]++;
        }
        float cx = 0, cz = 0;
        for (uint32_t area = head; area != 0 && GuestMemory::Holds(area, 64); area = Pointer::Word(area + AreaNext))
        {
            if ((Pointer::Byte(area + AreaTag) & 0x7F) <= 1)
            {
                Centre(area, cx, cz);
                Ps2::Log("cues: a door's quad words %08x %08x %08x %08x %08x %08x %08x %08x", Pointer::Word(area), Pointer::Word(area + 4),
                         Pointer::Word(area + 8), Pointer::Word(area + 12), Pointer::Word(area + 16), Pointer::Word(area + 20),
                         Pointer::Word(area + 24), Pointer::Word(area + 28));
                break;
            }
        }
        Ps2::Log("cues: room list at %08x: %d areas (tag 0 %d, 1 %d, 2 %d, 3 %d, 7 %d); the first one's centre %.0f, %.0f; the player at %.0f, %.0f", head, total,
                 tags[0], tags[1], tags[2], tags[3], tags[7], cx, cz, px, pz);
        for (Clock::time_point& next : g_next)
        {
            next = Clock::now();
        }
    }
    const float range = RangeUnits[std::clamp(Choice(g_rangeRow), 0, 2)];
    Nearest nearest[KindCount];
    int guard = 0;
    for (uint32_t area = head; area != 0 && GuestMemory::Holds(area, 64) && guard < MaxAreas; area = Pointer::Word(area + AreaNext), guard++)
    {
        const uint32_t tag = Pointer::Byte(area + AreaTag) & 0x7F, subtype = Pointer::Byte(area + AreaSubtype);
        Kind kind;
        if (tag == 0 || tag == 1 || (tag == 2 && subtype == 4))
        {
            kind = Door;
        }
        else if ((tag == 3 && subtype == 1) || tag == 7)
        {
            kind = Pickup;
        }
        else
        {
            continue;
        }
        float ax, az;
        if (!wanted[kind] || Pointer::Byte(area + AreaActive) == 0 || !Centre(area, ax, az))
        {
            continue;
        }
        const float dx = ax - px, dz = az - pz, distance = std::sqrt(dx * dx + dz * dz);
        if (distance <= range && (!nearest[kind].found || distance < nearest[kind].distance))
        {
            nearest[kind] = {true, distance, distance < 1.0f ? 0.0f : std::sin(std::atan2(dx, dz) - facing)};
        }
    }
    const float volume = static_cast<float>(std::clamp(Choice(g_volumeRow), 0, 10)) / 10.0f;
    const Clock::time_point now = Clock::now();
    for (int kind = 0; kind < KindCount; kind++)
    {
        const Nearest& n = nearest[kind];
        if (!n.found || now < g_next[kind])
        {
            continue;
        }
        const float closeness = 1.0f - n.distance / range;
        const float gain = volume * volume * (0.25f + 0.75f * closeness);
        Ps2::Log("cues: %s %.0f units away, pan %.2f, gain %.2f", kind == Door ? "door" : "pickup", n.distance, n.pan, gain);
        if (kind == Door)
        {
            Play(330.0f, 160.0f, 0.0f, gain, n.pan);
        }
        else
        {
            Play(1175.0f, 70.0f, 0.0f, gain, n.pan);
            Play(1568.0f, 90.0f, 110.0f, gain, n.pan);
        }
        const float seconds = 0.35f + 1.05f * (1.0f - closeness);
        g_next[kind] = now + std::chrono::milliseconds(static_cast<int>(seconds * 1000.0f));
    }
}
}
