// A scripted run that repeats exactly: the pad driven by vertical blank, not by seconds, and chosen regions of memory hashed at
// each blank, so two runs can be compared down to the first blank where they differ (runtime.h's Options::replayFile and the
// hash options)
#include "runtime.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace Ps2
{
namespace
{
struct Step
{
    u64 at = 0;
    u64 hold = 0;
    u32 buttons = 0;
    bool stick = false;
    float axes[4] = {};   // right x, right y, left x, left y, -1 to 1
};

std::vector<Step> g_steps;
std::vector<std::string> g_lines;
u64 g_blank = 0;
bool g_active = false;
std::atomic<u64> g_forced{0};
// A lockstep replay's date for the game's clock: 2004-01-01 00:00:00 UTC (the console's clock keeps Japan's time: the cdvd adds it)
constexpr time_t LockstepEpoch = 1072915200;

// The PS2 pad's button bits, by name (iop/padman.cpp's order)
u32 ButtonBits(const std::string& names)
{
    static const char* const Names[16] = {"select", "l3", "r3", "start", "up", "right", "down", "left",
                                          "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square"};
    u32 bits = 0;
    std::stringstream stream(names);
    for (std::string name; std::getline(stream, name, '+');)
    {
        bool found = false;
        for (int i = 0; i < 16; i++)
        {
            if (name == Names[i])
            {
                bits |= 1u << i;
                found = true;
            }
        }
        if (!found)
        {
            Fatal("--replay: no button called \"%s\"", name.c_str());
        }
    }
    return bits;
}

// A fast hash of a stretch of memory (8 bytes at a time)
u64 Hash(const u8* data, u32 length)
{
    u64 h = 0x9E3779B97F4A7C15ull ^ length;
    u32 i = 0;
    for (; i + 8 <= length; i += 8)
    {
        u64 w;
        std::memcpy(&w, data + i, 8);
        h = (h ^ w) * 0x100000001B3ull;
        h ^= h >> 29;
    }
    for (; i < length; i++)
    {
        h = (h ^ data[i]) * 0x100000001B3ull;
    }
    return h ^ (h >> 32);
}
}

void ReplayInit()
{
    g_active = !g_options.replayFile.empty() || !g_options.hashRegions.empty() || g_options.hashAllEvery != 0 ||
               g_options.runVblanks != 0;
    if (g_options.replayFile.empty())
    {
        return;
    }
    std::ifstream file(g_options.replayFile);
    if (!file)
    {
        Fatal("--replay: %s can't be read", g_options.replayFile.c_str());
    }
    for (std::string line; std::getline(file, line);)
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::stringstream in(line);
        Step step;
        std::string kind;
        in >> step.at >> kind;
        if (kind == "press")
        {
            std::string names;
            in >> names >> step.hold;
            step.buttons = ButtonBits(names);
        }
        else if (kind == "stick")
        {
            in >> step.axes[0] >> step.axes[1] >> step.axes[2] >> step.axes[3] >> step.hold;
            step.stick = true;
        }
        else
        {
            Fatal("--replay: \"%s\": press or stick expected", line.c_str());
        }
        g_steps.push_back(step);
    }
    Log("replay: %zu steps from %s", g_steps.size(), g_options.replayFile.c_str());
}

bool ReplayActive() { return !g_options.replayFile.empty(); }

namespace
{
// PS2_REPLAY_PEEK="EVERY,ADDR:WORDS,ADDR:WORDS...": the words of main memory at those addresses, logged every EVERY blanks (to find
// where in the game a script stands: its task list, menu cursor and so on)
void PeekWords(u64 blank)
{
    static const std::string spec = [] {
        const char* v = std::getenv("PS2_REPLAY_PEEK");
        return v != nullptr ? std::string(v) : std::string();
    }();
    static const u64 every = spec.empty() ? 0 : std::strtoull(spec.c_str(), nullptr, 0);
    if (every == 0 || blank % every != 0)
    {
        return;
    }
    std::string line;
    std::stringstream items(spec.substr(spec.find(',') == std::string::npos ? spec.size() : spec.find(',') + 1));
    for (std::string item; std::getline(items, item, ',');)
    {
        const u32 address = static_cast<u32>(std::strtoul(item.c_str(), nullptr, 16));
        const size_t colon = item.find(':');
        const u32 words = colon == std::string::npos ? 1 : static_cast<u32>(std::strtoul(item.c_str() + colon + 1, nullptr, 0));
        char text[32];
        std::snprintf(text, sizeof(text), " %06x:", address);
        line += text;
        for (u32 k = 0; k < words; k++)
        {
            u32 word;
            std::memcpy(&word, Host((address + k * 4) & 0x1FFFFFFF), 4);
            std::snprintf(text, sizeof(text), " %08x", word);
            line += text;
        }
    }
    Log("peek %llu:%s", static_cast<unsigned long long>(blank), line.c_str());
}
}

bool ReplayLockstep() { return ReplayActive() && g_options.headless; }

time_t ReplayTime()
{
    return ReplayLockstep() ? LockstepEpoch + static_cast<time_t>(g_blank * 100 / 5994) : time(nullptr);
}

void ReplayForcedBlank() { g_forced++; }

u64 ReplayBlankCount() { return g_blank; }

void ReplayVblank()
{
    if (!g_active)
    {
        return;
    }
    const u64 blank = ++g_blank;
    if (ReplayLockstep())
    {
        SoundReplayStep(blank);
    }
    if (ReplayActive())
    {
        u32 pressed = 0;
        float axes[4] = {};
        for (const Step& s : g_steps)
        {
            if (blank >= s.at && blank < s.at + s.hold)
            {
                pressed |= s.buttons;
                if (s.stick)
                {
                    for (int i = 0; i < 4; i++)
                    {
                        axes[i] += s.axes[i];
                    }
                }
            }
        }
        u8 sticks[4];
        for (int i = 0; i < 4; i++)
        {
            const float v = axes[i] < -1 ? -1 : axes[i] > 1 ? 1 : axes[i];
            sticks[i] = static_cast<u8>(128.0f + v * 127.5f);
        }
        PadSetInput(0, pressed, sticks);
    }
    PeekWords(blank);
    // PS2_REPLAY_DUMP="BLANK:FILE": main memory written whole to FILE at that blank (two runs' files compared byte by byte show
    // where they first differ)
    if (const char* dump = std::getenv("PS2_REPLAY_DUMP"))
    {
        if (blank == std::strtoull(dump, nullptr, 0) && std::strchr(dump, ':') != nullptr)
        {
            if (FILE* f = std::fopen(std::strchr(dump, ':') + 1, "wb"))
            {
                std::fwrite(Host(0), 1, 0x2000000, f);
                std::fclose(f);
            }
        }
    }
    char line[96];
    for (const Options::HashRegion& r : g_options.hashRegions)
    {
        snprintf(line, sizeof(line), "%llu %s %016llx", static_cast<unsigned long long>(blank), r.name.c_str(),
                 static_cast<unsigned long long>(Hash(Host(r.address & 0x1FFFFFFF), r.length)));
        g_lines.push_back(line);
    }
    if (g_options.hashAllEvery != 0 && blank % g_options.hashAllEvery == 0)
    {
        // All of main memory, a line for each megabyte (ram00-ram31), so a difference says where it is
        for (u32 mb = 0; mb < 32; mb++)
        {
            snprintf(line, sizeof(line), "%llu ram%02u %016llx", static_cast<unsigned long long>(blank), mb,
                     static_cast<unsigned long long>(Hash(Host(mb << 20), 1u << 20)));
            g_lines.push_back(line);
        }
    }
    if (g_options.runVblanks != 0 && blank >= g_options.runVblanks)
    {
        GsLiveStop();
    }
}

void ReplayFinish()
{
    if (const char* report = std::getenv("PS2_PORTED_REPORT"))
    {
        PortedReport(report);
    }
    if (g_options.hashFile.empty())
    {
        return;
    }
    std::ofstream out(g_options.hashFile);
    for (const std::string& line : g_lines)
    {
        out << line << "\n";
    }
    Log("replay: %llu blanks, %zu hash lines written to %s", static_cast<unsigned long long>(g_blank), g_lines.size(),
        g_options.hashFile.c_str());
    if (ReplayLockstep())
    {
        Log("replay: lockstep, %llu blanks made without every thread waiting", static_cast<unsigned long long>(g_forced.load()));
    }
}
}
