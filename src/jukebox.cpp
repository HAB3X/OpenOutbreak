// The jukebox (jukebox.h)
#include "jukebox.h"

#include "mod_settings.h"
#include "original.h"

#include "ps2/runtime.h"
#include "ps2/sound.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace Jukebox
{
void Load();

namespace
{
const Layout* g_layout = nullptr;

// The disc: NETBIO01.DAT is an AFS (the games' archive: "AFS\0", a count, an offset and size each, a table of 48 byte names at the
// offset the table ends with) whose member "bgm.afs" is one too, its members the ADX files the music streams read by number
constexpr const char* Container = "/NETBIO01.DAT";
constexpr const char* MusicArchive = "bgm.afs";
// A member too small to be music (the archives hold 76 byte stand-ins for tracks the games cut)
constexpr uint32_t SmallestTrack = 0x1000;
// Original, Silence, then the tracks (the choices' capacity, and the longest label the settings screen shows whole)
constexpr size_t MaxChoices = 130;
constexpr int Original = 0, Silence = 1, FirstTrack = 2;
// The key of the every-room choice among the room choices (no game is running at 0)
constexpr uint32_t Everywhere = 0;

struct Track
{
    int file;          // its number in the archive: what the game's request takes
    std::string name;  // its name in the archive's table ("stg_01a", or m0007 when it has none)
};
std::vector<Track> g_tracks;
std::array<std::string, MaxChoices> g_labels;
std::array<const char*, MaxChoices + 1> g_choices = {"Original", "Silence", nullptr};

std::mutex g_lock;
// The room choices: (scenario << 16 | room) -> the archive's track name, or "-" for silence
std::map<uint32_t, std::string> g_roomChoice;
// What each room's script asked for last (the original's choice), to start again when the player sets Original
std::map<uint32_t, int> g_scriptTrack;
std::string g_file;
int g_roomRow = -1, g_everyRow = -1, g_forgetRow = -1;
std::atomic<bool> g_apply = false;
// Set while the script op plays music: only then is the request's track swapped
bool g_fromScript = false;

// ---- the disc ----

struct Reader
{
    uint32_t lsn = 0;
    bool Bytes(uint64_t at, uint32_t count, std::vector<uint8_t>& out) const
    {
        const uint64_t first = at / 2048, last = (at + count + 2047) / 2048;
        std::vector<uint8_t> sectors((last - first) * 2048);
        if (!Ps2::DiscReadSectors(static_cast<uint32_t>(lsn + first), static_cast<uint32_t>(last - first), sectors.data()))
        {
            return false;
        }
        out.assign(sectors.begin() + static_cast<long>(at - first * 2048), sectors.begin() + static_cast<long>(at - first * 2048 + count));
        return true;
    }
};

uint32_t Le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
uint32_t Be32(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

struct Member
{
    uint32_t offset, size;
    std::string name;
};

// An AFS at `at` in the reader's file: its members with their names (m0000... when it has no table)
bool ReadAfs(const Reader& r, uint64_t at, std::vector<Member>& out)
{
    std::vector<uint8_t> head;
    if (!r.Bytes(at, 8, head) || std::memcmp(head.data(), "AFS\0", 4) != 0)
    {
        return false;
    }
    const uint32_t count = Le32(head.data() + 4);
    if (count == 0 || count > 4096)
    {
        return false;
    }
    std::vector<uint8_t> table;
    if (!r.Bytes(at + 8, 8 * count + 8, table))
    {
        return false;
    }
    out.clear();
    for (uint32_t i = 0; i < count; i++)
    {
        char name[16];
        std::snprintf(name, sizeof name, "m%04u", i);
        out.push_back({Le32(&table[8 * i]), Le32(&table[8 * i + 4]), name});
    }
    const uint32_t namesAt = Le32(&table[8 * count]), namesSize = Le32(&table[8 * count + 4]);
    std::vector<uint8_t> names;
    if (namesAt != 0 && namesSize >= 48 * count && r.Bytes(at + namesAt, 48 * count, names))
    {
        for (uint32_t i = 0; i < count; i++)
        {
            const char* n = reinterpret_cast<const char*>(&names[48 * i]);
            out[i].name.assign(n, strnlen(n, 32));
        }
    }
    return true;
}

// The tracks: the archive's members that are ADX files, each with its length
void ReadTracks()
{
    uint32_t lsn = 0, size = 0;
    if (!Ps2::DiscFind(Container, lsn, size))
    {
        std::fprintf(stderr, "jukebox: %s is not on the disc\n", Container);
        return;
    }
    Reader disc{lsn};
    std::vector<Member> outer;
    if (!ReadAfs(disc, 0, outer))
    {
        std::fprintf(stderr, "jukebox: %s is not an AFS archive\n", Container);
        return;
    }
    const auto music = std::find_if(outer.begin(), outer.end(), [](const Member& m) { return m.name == MusicArchive; });
    if (music == outer.end())
    {
        std::fprintf(stderr, "jukebox: no %s in %s\n", MusicArchive, Container);
        return;
    }
    std::vector<Member> files;
    if (!ReadAfs(disc, music->offset, files))
    {
        std::fprintf(stderr, "jukebox: %s is not an AFS archive\n", MusicArchive);
        return;
    }
    for (size_t i = 0; i < files.size() && FirstTrack + g_tracks.size() < MaxChoices; i++)
    {
        std::vector<uint8_t> head;
        if (files[i].size < SmallestTrack || !disc.Bytes(static_cast<uint64_t>(music->offset) + files[i].offset, 16, head) ||
            head[0] != 0x80 || head[1] != 0)
        {
            continue;
        }
        const uint32_t rate = Be32(&head[8]), samples = Be32(&head[12]);
        const uint32_t seconds = rate != 0 ? (samples + rate / 2) / rate : 0;
        std::string name = files[i].name;
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".adx") == 0)
        {
            name.resize(name.size() - 4); // (File 2 names its files with the extension)
        }
        if (std::any_of(g_tracks.begin(), g_tracks.end(), [&](const Track& t) { return t.name == name; }))
        {
            name += "_" + std::to_string(i);
        }
        g_tracks.push_back({static_cast<int>(i), name});
        char label[64];
        std::snprintf(label, sizeof label, "%s %u:%02u", name.c_str(), seconds / 60, seconds % 60);
        g_labels[FirstTrack + g_tracks.size() - 1] = label;
    }
    g_labels[Original] = "Original";
    g_labels[Silence] = "Silence";
    for (size_t i = 0; i < FirstTrack + g_tracks.size(); i++)
    {
        g_choices[i] = g_labels[i].c_str();
    }
    g_choices[FirstTrack + g_tracks.size()] = nullptr;
    std::fprintf(stderr, "jukebox: %zu tracks\n", g_tracks.size());
}

// ---- the choices ----

uint32_t Key()
{
    // (the launcher asks the program for its settings with no game memory at all: --menu-json)
    if (g_layout == nullptr || ps2_mem == nullptr || rd8(g_layout->optionsRecord + 0x3B) == 0)
    {
        return 0; // no game running
    }
    return static_cast<uint32_t>(rd16(g_layout->optionsRecord + 0x1A)) << 16 | rd16(g_layout->optionsRecord + 0x1C);
}

// A choice's track file: -2 the original's, -1 silence, else the archive's number
int FileOf(int choice)
{
    if (choice == Original)
    {
        return -2;
    }
    if (choice == Silence)
    {
        return -1;
    }
    const size_t i = static_cast<size_t>(choice - FirstTrack);
    return i < g_tracks.size() ? g_tracks[i].file : -2;
}

int ChoiceOfName(const std::string& name)
{
    if (name == "-")
    {
        return Silence;
    }
    for (size_t i = 0; i < g_tracks.size(); i++)
    {
        if (g_tracks[i].name == name)
        {
            return FirstTrack + static_cast<int>(i);
        }
    }
    return Original;
}

// What plays in the room now: its own choice, else the every-room one (-2: the game's)
int FileFor(uint32_t key)
{
    if (Mods::Original())
    {
        return -2; // (the untouched game plays what each room's script asks for)
    }
    {
        std::lock_guard<std::mutex> lock(g_lock);
        const auto found = g_roomChoice.find(key);
        if (found != g_roomChoice.end())
        {
            return FileOf(ChoiceOfName(found->second));
        }
    }
    std::lock_guard<std::mutex> lock(g_lock);
    const auto every = g_roomChoice.find(Everywhere);
    return every != g_roomChoice.end() ? FileOf(ChoiceOfName(every->second)) : -2;
}

void Save()
{
    if (g_file.empty())
    {
        return;
    }
    std::ofstream out(g_file);
    out << "# The jukebox's room choices: scenario room track (a name in bgm.afs, or - for silence)\n";
    for (const auto& [key, name] : g_roomChoice)
    {
        out << (key >> 16) << " " << (key & 0xFFFF) << " " << name << "\n";
    }
}

int ReadRoom()
{
    const uint32_t key = Key();
    std::lock_guard<std::mutex> lock(g_lock);
    const auto found = g_roomChoice.find(key);
    return key != 0 && found != g_roomChoice.end() ? ChoiceOfName(found->second) : Original;
}

void WriteRoom(int choice)
{
    const uint32_t key = Key();
    std::fprintf(stderr, "jukebox: choice %d for room key %08x\n", choice, key);
    if (key == 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (choice == Original)
        {
            g_roomChoice.erase(key);
        }
        else
        {
            g_roomChoice[key] = choice == Silence ? "-" : g_tracks[static_cast<size_t>(choice - FirstTrack)].name;
        }
        Save();
    }
    g_apply = true;
}

int ReadEvery()
{
    std::lock_guard<std::mutex> lock(g_lock);
    const auto found = g_roomChoice.find(Everywhere);
    return found != g_roomChoice.end() ? ChoiceOfName(found->second) : Original;
}

void WriteEvery(int choice)
{
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (choice == Original)
        {
            g_roomChoice.erase(Everywhere);
        }
        else
        {
            g_roomChoice[Everywhere] = choice == Silence ? "-" : g_tracks[static_cast<size_t>(choice - FirstTrack)].name;
        }
        Save();
    }
    g_apply = true;
}

int ReadForget() { return 0; }

void WriteForget(int choice)
{
    if (choice != 0)
    {
        std::lock_guard<std::mutex> lock(g_lock);
        for (auto it = g_roomChoice.begin(); it != g_roomChoice.end();)
        {
            it = it->first == Everywhere ? std::next(it) : g_roomChoice.erase(it);
        }
        Save();
        g_apply = true;
    }
}

// Whether the game is in plain play: its play task runs, with no cutscene, movie or status screen over it (the paused music of a
// cutscene must stay paused: nothing is started under one)
bool InPlay()
{
    const uint32_t count = std::min<uint32_t>(rd32(g_layout->taskCount), 8);
    bool play = false;
    for (uint32_t i = 0; i < count; i++)
    {
        const uint32_t task = rd32(g_layout->taskList + 4 * i);
        play = play || task == g_layout->playTask;
        if (task == g_layout->cutsceneTask || task == g_layout->statusTask)
        {
            return false;
        }
    }
    return play;
}

// Starts the music the room should have now (after the settings close): the track chosen, or the one the room's script asked for
void ApplyChoice(Ps2Cpu* c)
{
    Load();
    if (g_layout == nullptr || !g_apply)
    {
        return;
    }
    if (!InPlay())
    {
        static int waited = 0;
        if (waited++ % 150 == 0)
        {
            std::fprintf(stderr, "jukebox: a track is waiting for the game to be in play (%u tasks, first %08x)\n",
                         rd32(g_layout->taskCount), rd32(g_layout->taskList));
        }
        return; // (kept until the game is back in play)
    }
    g_apply = false;
    const uint32_t key = Key();
    if (key == 0)
    {
        std::fprintf(stderr, "jukebox: no room to start music in\n");
        return;
    }
    int file = FileFor(key);
    std::fprintf(stderr, "jukebox: room %u/%u now plays %s\n", key >> 16, key & 0xFFFF,
                 file == -1 ? "silence" : file >= 0 ? std::to_string(file).c_str() : "what its script asked for");
    if (file == -1)
    {
        return; // silence: the stream's music is let be (it stops at the room's change)
    }
    if (file == -2)
    {
        const auto found = g_scriptTrack.find(key);
        if (found == g_scriptTrack.end())
        {
            return;
        }
        file = found->second;
    }
    const Ps2Cpu saved = *c;
    c->r[4].sd[0] = 0;
    c->r[5].sd[0] = file;
    c->r[6].sd[0] = 0;
    ps2_call(c, g_layout->requestStream);
    *c = saved;
}
}

void Use(const Layout& layout) { g_layout = &layout; }

void AddSettings()
{
    g_roomRow = ModSettings::Add({"Sound", "Jukebox", "Music in this room",
                                  "The music of this room, from the disc's tracks",
                                  g_choices.data(), 0, ReadRoom, WriteRoom});
    g_everyRow = ModSettings::Add({"Sound", nullptr, "Music in every room",
                                   "One track for every room without its own choice",
                                   g_choices.data(), 0, ReadEvery, WriteEvery});
    static const char* const Forget[] = {"Keep", "Forget all", nullptr};
    g_forgetRow = ModSettings::Add({"Sound", nullptr, "Room music choices",
                                    "Forget the music chosen for each room", Forget, 0, ReadForget, WriteForget});
}

void Frame(Ps2Cpu* c) { ApplyChoice(c); }

void Prepare(const char* settingsDir) { g_file = std::string(settingsDir) + "/jukebox.txt"; }

// The disc is opened after the settings are known: the tracks and the saved choices are read on the first frame
void Load()
{
    static bool loaded = false;
    if (loaded)
    {
        return;
    }
    loaded = true;
    ReadTracks();
    std::ifstream in(g_file);
    for (std::string line; std::getline(in, line);)
    {
        unsigned scenario = 0, room = 0;
        char name[64] = {};
        if (std::sscanf(line.c_str(), "%u %u %63s", &scenario, &room, name) == 3)
        {
            g_roomChoice[scenario << 16 | (room & 0xFFFF)] = name;
        }
    }
}

void RequestStream(Ps2Cpu* c, Ps2Function original)
{
    if (g_fromScript && c->r[4].sd[0] == 0)
    {
        Load();
        const uint32_t key = Key();
        const int asked = c->r[5].sd[0];
        g_scriptTrack[key] = asked;
        const int file = FileFor(key);
        std::fprintf(stderr, "jukebox: room %u/%u asks for track %d, plays %s\n", key >> 16, key & 0xFFFF, asked,
                     file == -1 ? "silence" : file >= 0 ? std::to_string(file).c_str() : "the same");
        if (file == -1)
        {
            c->r[2].sd[0] = 0; // silence: nothing is started
            return;
        }
        if (file >= 0)
        {
            c->r[5].sd[0] = file;
        }
    }
    original(c);
}

void ScriptMusic(Ps2Cpu* c, Ps2Function original)
{
    g_fromScript = true;
    original(c);
    g_fromScript = false;
}

int TrackCount() { return static_cast<int>(g_tracks.size()); }
int TrackFile(int choice) { return FileOf(choice); }
}
