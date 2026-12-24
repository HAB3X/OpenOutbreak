// Converted movies (converted_movies.h)
#include "converted_movies.h"

#include "guest_memory.h"
#include "mod_settings.h"

#include "ps2/iop.h"
#include "ps2/movie.h"
#include "ps2/runtime.h"
#include "ps2/sound.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace ConvertedMovies
{
namespace
{
namespace Movie = Ps2::Movie;

// The game's movie record (the decompiled Movie struct): the fields this reads and writes
constexpr uint32_t RecordPlayer = 0x00;     // the Sofdec player (0: none)
constexpr uint32_t RecordFrame = 0x34;      // the last picture shown: Sofdec's frame record, FrameRecordBytes long
constexpr uint32_t RecordState = 0x80;      // the player's state as update_movie last read it
constexpr uint32_t RecordWidth = 0x8C;      // the picture's size (16 bit each)
constexpr uint32_t RecordHeight = 0x8E;
constexpr uint32_t RecordPrepared = 0x96;   // frames spent preparing (16 bit)
// Sofdec's frame record (MwsfdFrmObj): where the picture is, its size and its number
constexpr uint32_t FrameRecordBytes = 0x4C;
constexpr uint32_t FramePicture = 0x00, FrameWidth = 0x08, FrameHeight = 0x0C, FrameNumber = 0x20;
// update_movie gives up on a movie that is still preparing after this many frames
constexpr uint32_t MostPreparingFrames = 300;
constexpr uint32_t FrameMemoryBytes = static_cast<uint32_t>(FrameMemoryMb) << 20;

const char* const Choices[] = {"Disc", "Converted", nullptr};
constexpr int Converted = 1;

Layout g_layout;
int g_row = -1;
Movie::Library g_library;
Movie::Player g_player;
// The archive and file number of each movie the player took for the list being built: if a later movie of the same list has
// no converted twin, these go back to Sofdec so the whole list plays from the disc in its order
struct Queued
{
    uint32_t archive, file;
};
std::vector<Queued> g_taken;
// True from the moment a list went (back) to Sofdec until the game stops or destroys its player: the rest of that list
// follows it
bool g_discList = false;

bool Listed() { return g_library.Count() != 0; }

// Whether converted movies are wanted now: the row (Disc while the Original gate is on) and a list to play from
bool On() { return g_row >= 0 && ModSettings::Choice(g_row) == Converted && Listed(); }

// Says once why a movie plays from the disc after all (the same movie loops and repeats: one line each is enough)
void SayOnce(const std::string& why)
{
    if (Ps2::Once("converted movies: " + why))
    {
        Ps2::Log("converted movies: %s: the disc's movie plays", why.c_str());
    }
}

// The disc file an archive's file number is: its first sector and its length in sectors. CRI's own lookup is called (the
// game's code, as recompiled), with its answers written to scratch space below the game's stack
bool DiscRange(Ps2Cpu* c, uint32_t archive, uint32_t file, uint32_t& lsn, uint32_t& sectors, std::string& why)
{
    // 256 bytes for the archive's file name, then three words: the folder, the sector offset, the sector count
    constexpr uint32_t NameBytes = 256, ScratchBytes = NameBytes + 16 + 16;
    const Ps2Cpu saved = *c;
    const uint32_t scratch = c->r[29].uw[0] - ScratchBytes;
    c->r[29].sd[0] = static_cast<int32_t>(scratch);   // the callee's own stack use stays below the scratch space
    c->r[4].sd[0] = static_cast<int32_t>(archive);
    c->r[5].sd[0] = static_cast<int32_t>(file);
    c->r[6].sd[0] = static_cast<int32_t>(scratch + 16);
    c->r[7].sd[0] = static_cast<int32_t>(scratch + 16 + NameBytes);
    c->r[8].sd[0] = static_cast<int32_t>(scratch + 16 + NameBytes + 4);
    c->r[9].sd[0] = static_cast<int32_t>(scratch + 16 + NameBytes + 8);
    g_layout.fileRange(c);
    const int32_t result = c->r[2].sw[0];
    const int32_t offset = static_cast<int32_t>(rd32(scratch + 16 + NameBytes + 4));
    const int32_t count = static_cast<int32_t>(rd32(scratch + 16 + NameBytes + 8));
    char name[NameBytes];
    std::memcpy(name, Ps2::EeMemory(scratch + 16), NameBytes);
    name[NameBytes - 1] = 0;
    *c = saved;
    if (result < 0 || offset < 0 || count <= 0)
    {
        why = "archive " + std::to_string(archive) + " has no file " + std::to_string(file);
        return false;
    }
    // The archive's name as the game gave it to CRI ("cdrom0:\NETBIO01.DAT;1" in one form or another): the disc's own name
    // is what is between the device and the version
    std::string path = name;
    if (const size_t colon = path.find(':'); colon != std::string::npos)
    {
        path.erase(0, colon + 1);
    }
    if (const size_t version = path.find(';'); version != std::string::npos)
    {
        path.erase(version);
    }
    if (path.empty() || (path[0] != '\\' && path[0] != '/'))
    {
        path.insert(0, "\\");
    }
    uint32_t archiveLsn = 0, archiveBytes = 0;
    if (!Ps2::DiscFind(path, archiveLsn, archiveBytes))
    {
        why = std::string("the archive \"") + name + "\" was not found on the disc";
        return false;
    }
    lsn = archiveLsn + static_cast<uint32_t>(offset);
    sectors = static_cast<uint32_t>(count);
    return true;
}

// The converted twin of an archive's file, or null (said once why)
const Movie::Info* TwinOf(Ps2Cpu* c, uint32_t archive, uint32_t file)
{
    uint32_t lsn = 0, sectors = 0;
    std::string why;
    if (!DiscRange(c, archive, file, lsn, sectors, why))
    {
        SayOnce(why);
        return nullptr;
    }
    const Movie::Info* twin = g_library.Find(lsn, sectors, why);
    if (twin == nullptr)
    {
        SayOnce(why);
    }
    return twin;
}

// The player's list given up: what it held goes to Sofdec in the same order (only before it began to play; a list already
// playing is just stopped, and the disc's movie starts from the file that had no twin)
void BackToDisc(Ps2Cpu* c)
{
    const bool notBegun = g_player.Now() == Movie::State::Stopped;
    const std::vector<Queued> taken = std::move(g_taken);
    g_taken.clear();
    g_player.Stop();
    g_discList = true;
    if (!notBegun)
    {
        return;
    }
    const Ps2Cpu saved = *c;
    for (const Queued& q : taken)
    {
        c->r[4] = saved.r[4];
        c->r[5].sd[0] = static_cast<int32_t>(q.archive);
        c->r[6].sd[0] = static_cast<int32_t>(q.file);
        g_layout.entry(c);
    }
    *c = saved;
}

// The game stopped or destroyed its player: nothing of the last list is left on either side
void Forget()
{
    g_player.Stop();
    g_taken.clear();
    g_discList = false;
}

// The game's movie record, or 0 when it has none or no player
uint32_t Record()
{
    const uint32_t record = rd32(g_layout.movie);
    return record != 0 && rd32(record + RecordPlayer) != 0 ? record : 0;
}

void CallDestroy(Ps2Cpu* c)
{
    // (The override of Movie_Destroy: it stops this player too)
    const Ps2Cpu saved = *c;
    g_layout.destroy(c);
    *c = saved;
}

void CallDraw(Ps2Cpu* c, uint32_t picture, uint32_t width, uint32_t height)
{
    const Ps2Cpu saved = *c;
    c->r[4].sd[0] = static_cast<int32_t>(picture);
    c->r[5].sd[0] = static_cast<int32_t>(width);
    c->r[6].sd[0] = static_cast<int32_t>(height);
    g_layout.drawFrame(c);
    *c = saved;
}
}

void Use(const Layout& layout)
{
    g_layout = layout;
    g_row = ModSettings::Add({"Display", nullptr, "Movie files", "Disc: the game's own. Converted: your smaller copies",
                              Choices, 0, nullptr, nullptr, Listed});
    // The player's clock is the game's vertical blanks, as Sofdec's is for these movies (they carry no sound)
    Ps2::IopOnVblank([] { g_player.Blank(); });
}

void Prepare()
{
    const std::filesystem::path folder =
        std::filesystem::path(ps2_settings_root()) / "Biohazard Outbreak Launcher" / "Movies" / g_layout.game;
    std::string why;
    if (!g_library.Open(folder.string(), why))
    {
        // No folder is the usual case (nothing was converted): one quiet line, and the row stays off its page
        Ps2::Log("converted movies: none (%s)", why.c_str());
        return;
    }
    if (!Movie::Decoder::Available())
    {
        Ps2::Log("converted movies: %zu listed in %s, but this build has no AV1 decoder: the disc's movies play", g_library.Count(),
                 folder.string().c_str());
        g_library = {};
        return;
    }
    if (!GuestMemory::Holds(g_layout.frameMemory, FrameMemoryBytes))
    {
        Ps2::Log("converted movies: the picture's memory at %08x is not there: the disc's movies play", g_layout.frameMemory);
        g_library = {};
        return;
    }
    Ps2::Log("converted movies: %zu listed in %s", g_library.Count(), folder.string().c_str());
}

void EntryAfs(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t archive = c->r[5].uw[0], file = c->r[6].uw[0];
    if (!On() || g_discList)
    {
        // The row went to Disc (or the Original gate came on) with a list half built here: the list goes back whole
        if (g_player.Active())
        {
            BackToDisc(c);
        }
        original(c);
        return;
    }
    const Movie::Info* twin = TwinOf(c, archive, file);
    std::string why;
    if (twin != nullptr && g_player.Entry(twin, why))
    {
        g_taken.push_back({archive, file});
        return;
    }
    if (twin != nullptr)
    {
        SayOnce(why);
    }
    // This one plays from the disc, so the whole list does
    if (g_player.Active())
    {
        BackToDisc(c);
    }
    g_discList = true;
    original(c);
}

// mwPlyStartAfs: one movie, played once, outside the queue
void StartAfs(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t archive = c->r[5].uw[0], file = c->r[6].uw[0];
    Forget();
    const Movie::Info* twin = On() ? TwinOf(c, archive, file) : nullptr;
    std::string why;
    if (twin == nullptr || !g_player.Entry(twin, why))
    {
        if (twin != nullptr)
        {
            SayOnce(why);
        }
        g_discList = true;
        original(c);
        return;
    }
    g_taken.push_back({archive, file});
    g_player.SetLoop(false);
    g_player.Start();
    g_player.Release();
}

// mwPlyStartAfsLp: CRI's code empties the queue, then calls the entry, loop and start functions (the overrides above and
// below), so only the emptying is done here
void StartAfsLoop(Ps2Cpu* c, Ps2Function original)
{
    Forget();
    original(c);
}

void SetLoop(Ps2Cpu* c, Ps2Function original)
{
    g_player.SetLoop(c->r[5].uw[0] == 1);
    original(c);
}

void StartSeamless(Ps2Cpu* c, Ps2Function original)
{
    if (g_player.Active())
    {
        g_player.Start();
        return;
    }
    original(c);
}

void ReleaseSeamless(Ps2Cpu* c, Ps2Function original)
{
    if (g_player.Active())
    {
        g_player.Release();
        return;
    }
    original(c);
}

// update_movie while the converted player has the list: the same steps as the game's own (the decompiled update_movie),
// with the state and the picture taken from this player instead of Sofdec
void Update(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = g_player.Active() ? Record() : 0;
    if (record == 0)
    {
        original(c);
        return;
    }
    wr8(g_layout.preparing, 0);
    const Movie::State state = g_player.Now();
    wr8(record + RecordState, static_cast<uint8_t>(state));
    const uint32_t width = rd16(record + RecordWidth), height = rd16(record + RecordHeight);
    switch (state)
    {
    case Movie::State::Stopped:
        break;
    case Movie::State::Preparing:
    {
        wr8(g_layout.preparing, 1);
        const uint32_t frames = rd16(record + RecordPrepared) + 1u;
        wr16(record + RecordPrepared, static_cast<uint16_t>(frames));
        if (frames >= MostPreparingFrames)
        {
            CallDestroy(c);
        }
        break;
    }
    case Movie::State::Playing:
    {
        Movie::FrameInfo info;
        const bool fresh = g_player.TakeFrame(Ps2::EeMemory(g_layout.frameMemory), FrameMemoryBytes, info);
        // A new picture is uploaded and drawn; with none (0) the game draws the one it has again
        CallDraw(c, fresh ? g_layout.frameMemory : 0, width, height);
        if (fresh)
        {
            // The movie's sound is the game's own streams: they go on the Movie volume, as with the disc's movies
            Ps2::SoundNoteMovie();
            wr16(record + RecordWidth, static_cast<uint16_t>(info.width));
            wr16(record + RecordHeight, static_cast<uint16_t>(info.height));
            wr32(g_layout.frameNumber, info.number);
            const uint32_t frame = record + RecordFrame;
            std::memset(Ps2::EeMemory(frame), 0, FrameRecordBytes);
            wr32(frame + FramePicture, g_layout.frameMemory);
            wr32(frame + FrameWidth, info.width);
            wr32(frame + FrameHeight, info.height);
            wr32(frame + FrameNumber, info.number);
        }
        else if (g_player.Now() == Movie::State::Error)
        {
            // The file failed mid-play: said once here; the next frame takes the Error state below
            Ps2::Log("converted movies: %s: the movie ends here", g_player.LastError().c_str());
        }
        break;
    }
    case Movie::State::Ended:
    case Movie::State::Error:
        CallDestroy(c);
        break;
    }
}

void Destroy(Ps2Cpu* c, Ps2Function original)
{
    Forget();
    original(c);
}

void StopPlayback(Ps2Cpu* c, Ps2Function original)
{
    Forget();
    original(c);
}

// Movie_StopAndSilence pauses the player before it stops the sound and the disc
void StopAndSilence(Ps2Cpu* c, Ps2Function original)
{
    g_player.Pause(true);
    original(c);
}
}
