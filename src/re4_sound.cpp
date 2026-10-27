// Resident Evil 4's sound effects in Outbreak (re4_sound.h)
#include "re4_sound.h"

#include "re4_pack.h"

#include "ps2/sound.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Re4Sound
{
namespace
{
// The bank's head (tools/guest/re4_sound.py): eight words 0x20BEB6CA, then 0x20 byte records from 0x20 until 0xFFFFFFFF: kind,
// size, what (0xFFF4 the SIT table, 0xFFF2 the HD, 0xFFF3 the BD), where, the block
constexpr uint32_t Magic = 0x20BEB6CA, Sit = 0xFFF4, Hd = 0xFFF2, Bd = 0xFFF3;
constexpr size_t SitSize = 28;
constexpr int OutputRate = 48000;
// PS-ADPCM's filters (Sony's SPU)
constexpr int Filters[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

uint32_t U32(const std::vector<uint8_t>& d, size_t at)
{
    if (at + 4 > d.size())
    {
        return 0xFFFFFFFF;
    }
    uint32_t v;
    std::memcpy(&v, d.data() + at, 4);
    return v;
}

uint16_t U16(const std::vector<uint8_t>& d, size_t at)
{
    if (at + 2 > d.size())
    {
        return 0xFFFF;
    }
    uint16_t v;
    std::memcpy(&v, d.data() + at, 2);
    return v;
}

struct Block
{
    size_t sit = 0, sitSize = 0, hd = 0, hdSize = 0, bd = 0, bdSize = 0;
};

struct File
{
    std::vector<uint8_t> data;
    std::map<int, Block> blocks;
    std::map<std::pair<int, uint32_t>, std::shared_ptr<std::vector<int16_t>>> decoded;   // (block, VAG place): its samples
};

std::map<std::string, std::unique_ptr<File>> g_files;     // (game thread only: loaded as they're first played)

File* Open(const char* name)
{
    auto found = g_files.find(name);
    if (found != g_files.end())
    {
        return found->second.get();
    }
    auto file = std::make_unique<File>();
    std::filesystem::path folder = Re4Pack::Folder();
    if (!folder.empty())
    {
        std::ifstream in(folder / "sound" / name, std::ios::binary);
        file->data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    bool ok = file->data.size() >= 0x40;
    for (size_t k = 0; ok && k < 8; k++)
    {
        ok = U32(file->data, 4 * k) == Magic;
    }
    for (size_t at = 0x20; ok && U32(file->data, at) != 0xFFFFFFFF; at += 0x20)
    {
        uint32_t size = U32(file->data, at + 4), what = U32(file->data, at + 8) & 0xFFFF, where = U32(file->data, at + 12);
        int block = static_cast<int>(U32(file->data, at + 16));
        ok = static_cast<size_t>(where) + size <= file->data.size();
        Block& b = file->blocks[block];
        (what == Sit ? b.sit : what == Hd ? b.hd : b.bd) = where;
        (what == Sit ? b.sitSize : what == Hd ? b.hdSize : b.bdSize) = size;
        ok = ok && (what == Sit || what == Hd || what == Bd);
    }
    if (!ok)
    {
        std::fprintf(stderr, "re4 sound: %s isn't in the RE4 pack's sound folder, or isn't an RE4 sound bank\n", name);
        file->blocks.clear();
    }
    return g_files.emplace(name, std::move(file)).first->second.get();
}

// A chunk of the block's HD ('Prog', 'Smpl' or 'Vagi', the head's 6th, 7th and 8th words), 0 when it isn't there
size_t Chunk(const File& f, const Block& b, int word, const char* tag)
{
    size_t at = b.hd + U32(f.data, b.hd + 4 * static_cast<size_t>(word));
    return at + 4 <= f.data.size() && std::memcmp(f.data.data() + at, tag, 4) == 0 ? at : 0;
}

struct Sound
{
    std::shared_ptr<std::vector<int16_t>> samples;
    double step = 0;         // samples a 48 kHz frame
    float volume = 0;        // of 1
    int pan = 64;            // 0 left, 64 centre, 127 right
    bool panFromPlace = false;   // the SIT's pan below 0: with a place, from where it is (SndCall)
};

// The SIT entry's sound: its program's tone for its key, the tone's sample and its VAG (re4_sound.py's sit, tone)
bool Find(File& f, int blockNumber, uint16_t number, Sound& out)
{
    auto it = f.blocks.find(blockNumber);
    if (it == f.blocks.end() || it->second.hd == 0 || it->second.bd == 0 || (number + 1u) * SitSize > it->second.sitSize)
    {
        return false;
    }
    const Block& b = it->second;
    size_t entry = b.sit + number * SitSize;
    uint16_t note = U16(f.data, entry);
    int8_t pan = static_cast<int8_t>(f.data[entry + 5]);
    uint8_t sitVolume = f.data[entry + 6];
    if (note == 0 && f.data[entry + 17] == 0x7F)
    {
        return false;
    }
    int program = note >> 8, key = note & 0xFF;
    size_t prog = Chunk(f, b, 5, "Prog"), smpl = Chunk(f, b, 6, "Smpl"), vagi = Chunk(f, b, 7, "Vagi");
    if (prog == 0 || smpl == 0 || vagi == 0 || static_cast<uint32_t>(program) > U32(f.data, prog + 8))
    {
        return false;
    }
    uint32_t offset = U32(f.data, prog + 16 + 4 * static_cast<size_t>(program));
    if (offset == 0xFFFFFFFF)
    {
        return false;
    }
    size_t at = prog + offset;
    int count = f.data[at];
    for (int t = 0; t < count; t++)
    {
        size_t tone = at + 8 + 14 * static_cast<size_t>(t);
        int low = f.data[tone + 2], high = f.data[tone + 3];
        if (key < low || key > high)
        {
            continue;
        }
        uint8_t toneVolume = f.data[tone + 8];
        int tonePan = f.data[tone + 9];
        size_t sample = smpl + 16 + 12 * static_cast<size_t>(U16(f.data, tone + 12));
        int root = f.data[sample + 5];
        uint8_t sampleVolume = f.data[sample + 6];
        size_t vag = vagi + 16 + 16 * static_cast<size_t>(U16(f.data, sample + 10));
        uint32_t where = U32(f.data, vag), size = U32(f.data, vag + 4), rate = U32(f.data, vag + 12);
        if (where + static_cast<size_t>(size) > b.bdSize || rate == 0)
        {
            return false;
        }
        auto& decoded = f.decoded[{blockNumber, where}];
        if (!decoded)
        {
            // PS-ADPCM: 16 byte frames, the shift and filter, the flags (1 the end), 14 bytes of nibbles (low first)
            decoded = std::make_shared<std::vector<int16_t>>();
            int s1 = 0, s2 = 0;
            for (size_t frame = b.bd + where; frame + 16 <= b.bd + where + size; frame += 16)
            {
                int shift = f.data[frame] & 0x0F, filter = std::min(f.data[frame] >> 4, 4);
                for (size_t k = 2; k < 16; k++)
                {
                    for (int nibble : {f.data[frame + k] & 0x0F, f.data[frame + k] >> 4})
                    {
                        int v = ((nibble >= 8 ? nibble - 16 : nibble) << 12) >> shift;
                        v += (s1 * Filters[filter][0] + s2 * Filters[filter][1] + 32) >> 6;
                        v = std::clamp(v, -32768, 32767);
                        s2 = s1;
                        s1 = v;
                        decoded->push_back(static_cast<int16_t>(v));
                    }
                }
                if (f.data[frame + 1] & 1)
                {
                    break;
                }
            }
        }
        out.samples = decoded;
        out.step = static_cast<double>(rate) * std::pow(2.0, (key - root) / 12.0) / OutputRate;
        out.volume = (sitVolume & 0x7F) / 127.0f * (toneVolume & 0x7F) / 127.0f * (sampleVolume & 0x7F) / 127.0f;
        out.pan = pan < 0 ? tonePan : pan;
        out.panFromPlace = pan < 0;
        return true;
    }
    return false;
}

struct Voice
{
    uint32_t id;
    Sound sound;
    double at = 0;
    bool placed = false;
    float x = 0, z = 0;
};

// The voices playing and the listener (under the sound lock: the mixer runs on the sound's thread)
std::vector<Voice> g_voices;
float g_listenerX = 0, g_listenerZ = 0, g_listenerFacing = 0;
uint32_t g_nextId = 1;
bool g_mixing = false;

// A placed sound's pan from where it is against the listener (the side it's on: sin of its angle from his facing)
int PlacedPan(const Voice& v)
{
    float dx = v.x - g_listenerX, dz = v.z - g_listenerZ;
    if (dx * dx + dz * dz < 1.0f)
    {
        return 64;
    }
    float angle = std::atan2(dx, dz) - g_listenerFacing;
    return std::clamp(static_cast<int>(std::lround(64.0f + 63.0f * std::sin(angle))), 0, 127);
}

void Mix(int32_t* stereo, uint32_t frames)
{
    for (auto v = g_voices.begin(); v != g_voices.end();)
    {
        const std::vector<int16_t>& s = *v->sound.samples;
        int pan = v->placed && v->sound.panFromPlace ? PlacedPan(*v) : v->sound.pan;
        float left = v->sound.volume * std::sqrt((127 - pan) / 127.0f), right = v->sound.volume * std::sqrt(pan / 127.0f);
        uint32_t i = 0;
        for (; i < frames; i++)
        {
            size_t k = static_cast<size_t>(v->at);
            if (k + 1 >= s.size())
            {
                break;
            }
            float t = static_cast<float>(v->at - static_cast<double>(k));
            float sample = s[k] + (s[k + 1] - s[k]) * t;
            stereo[2 * i] += static_cast<int32_t>(sample * left);
            stereo[2 * i + 1] += static_cast<int32_t>(sample * right);
            v->at += v->sound.step;
        }
        v = i < frames ? g_voices.erase(v) : v + 1;
    }
}
}

uint32_t Play(const Bank& bank, uint16_t number, const float* position, float volume)
{
    File* file = Open(bank.file);
    Sound sound;
    if (!Find(*file, bank.block, number, sound) || sound.samples->size() < 2)
    {
        return 0;
    }
    sound.volume *= volume;
    auto lock = Ps2::SoundLock();
    if (!g_mixing)
    {
        Ps2::SoundAddMixer(Mix);
        g_mixing = true;
    }
    Voice v{.id = g_nextId++, .sound = sound};
    if (position != nullptr)
    {
        v.placed = true;
        v.x = position[0];
        v.z = position[2];
    }
    g_voices.push_back(v);
    return v.id;
}

void Stop(uint32_t id)
{
    auto lock = Ps2::SoundLock();
    std::erase_if(g_voices, [id](const Voice& v) { return v.id == id; });
}

bool Playing(uint32_t id)
{
    auto lock = Ps2::SoundLock();
    return std::any_of(g_voices.begin(), g_voices.end(), [id](const Voice& v) { return v.id == id; });
}

void Listener(float x, float, float z, float facing)
{
    auto lock = Ps2::SoundLock();
    g_listenerX = x;
    g_listenerZ = z;
    g_listenerFacing = facing;
}
}
