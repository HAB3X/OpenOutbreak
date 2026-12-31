// CRI's movie player by the clock alone. In the original's run the library decodes far too slowly, so a scene with a movie lasts longer than on
// a console, and the enemies, who go on moving behind it, end up elsewhere. When ORIGINAL_MOVIES lists the movies' lengths
// ("archive:member=pictures,..."), the library is left alone and these answers take its place: a picture every second refresh, as on a console
// and in platform/movies.c, but no picture to see. Without the list the library does its own work.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "movie_clock.h"
#include "ps2/recomp.h"
#include "ps2/runtime.h"

namespace
{
enum { Stopped = 0, GettingReady = 1, Playing = 2, Finished = 3 };        // the library's numbers
constexpr int RefreshesToGetReady = 4, TimeAPicture = 1000, Rate = 29970, RecordWords = 0x4C / 4;
constexpr uint32_t AnyAddress = 0x00100000;        // where a picture would lie: the game copies from there, and the script hides it

struct
{
    int state = Stopped;
    std::vector<int> lengths;        // of the movies in the row
    bool loops = false, waitsForMore = false, paused = false;
    int started = 0, pausedAt = 0, given = -1;
} player;
int refreshes = 0;

const std::map<std::pair<int, int>, int>& Lengths()
{
    static const std::map<std::pair<int, int>, int> lengths = [] {
        std::map<std::pair<int, int>, int> found;
        const char* text = std::getenv("ORIGINAL_MOVIES");
        for (int archive, member, pictures, read; text && std::sscanf(text, "%d:%d=%d%n", &archive, &member, &pictures, &read) == 3;)
        {
            found[{archive, member}] = pictures;
            text += read + (text[read] == ',');
        }
        return found;
    }();
    return lengths;
}

bool On() { return !Lengths().empty(); }

int Argument(const Ps2Cpu* c, int n) { return static_cast<int>(c->r[4 + n].uw[0]); }
void Answer(Ps2Cpu* c, int value) { c->r[2].sd[0] = value; }
void Write(uint32_t address, int value) { std::memcpy(ps2_mem + (address & 0x01FFFFFF), &value, sizeof value); }

int Due() { return ((player.paused ? player.pausedAt : refreshes) - player.started) / 2; }

int Total()
{
    int sum = 0;
    for (int length : player.lengths)
    {
        sum += length;
    }
    return sum;
}

void Add(int archive, int member)
{
    const auto found = Lengths().find({archive, member});
    if (found == Lengths().end())
    {
        std::fprintf(stderr, "movies: ORIGINAL_MOVIES does not have member %d of archive %d\n", member, archive);
        std::exit(1);
    }
    player.lengths.push_back(found->second);
}

void Stop() { player = {}; }

void Start()
{
    player.state = GettingReady;
    player.started = refreshes + RefreshesToGetReady;
    player.given = -1;
}

int State()
{
    if (player.state == GettingReady && !player.paused && refreshes >= player.started)
    {
        player.state = Playing;
    }
    if (player.state == Playing && !player.loops && !player.waitsForMore && Due() >= Total())
    {
        player.state = Finished;
    }
    return player.state;
}

// The game's record of a picture, as PictureRecord in platform/movies.c
void GivePicture(uint32_t to)
{
    int record[RecordWords] = {};
    if (State() == Playing)
    {
        const int number = player.loops ? Due() : std::min(Due(), Total() - 1);
        if (number > player.given)
        {
            int before = 0, inMovie = number;
            while (inMovie >= player.lengths[before % player.lengths.size()])
            {
                inMovie -= player.lengths[before++ % player.lengths.size()];
            }
            player.given = number;
            const int values[] = {static_cast<int>(AnyAddress), 2, 512, 320, 32, 20, 1, Rate, number, number * TimeAPicture, Rate, before,
                                  inMovie, inMovie * TimeAPicture};
            std::memcpy(record, values, sizeof values);
        }
    }
    std::memcpy(ps2_mem + (to & 0x01FFFFFF), record, sizeof record);
}
}

void MovieClockRefresh() { refreshes++; }

// Each stands in front of the library's function of this name, which original_NAME still reaches; tools/original.py has the same list.
#define ANSWERED(name, answer)                                                                                                   \
    extern "C" void original_##name(Ps2Cpu* c);                                                                                  \
    extern "C" void log_##name(Ps2Cpu* c)                                                                                        \
    {                                                                                                                            \
        if (!On())                                                                                                               \
        {                                                                                                                        \
            original_##name(c);                                                                                                  \
            return;                                                                                                              \
        }                                                                                                                        \
        answer;                                                                                                                  \
    }
ANSWERED(mwPlyEntryAfs, Add(Argument(c, 1), Argument(c, 2)))
ANSWERED(mwPlySetLpFlg, player.loops = Argument(c, 1) != 0)
ANSWERED(mwPlyStartSeamless, (player.waitsForMore = true, Start()))
ANSWERED(mwPlyReleaseSeamless, player.waitsForMore = false)
ANSWERED(mwPlyStartAfs, (Stop(), Add(Argument(c, 1), Argument(c, 2)), Start()))
ANSWERED(mwPlyStartAfsLp, (Stop(), Add(Argument(c, 1), Argument(c, 2)), player.loops = player.waitsForMore = true, Start()))
ANSWERED(mwPlyGetCurFrm, GivePicture(Argument(c, 1)))
ANSWERED(mwPlyRelCurFrm, (void)0)
ANSWERED(mwPlyGetPlyInf, std::memset(ps2_mem + (Argument(c, 1) & 0x01FFFFFF), 0, 0x20))
ANSWERED(mwSfdStop, Stop())
ANSWERED(mwSfdGetStat, Answer(c, State()))
ANSWERED(mwSfdGetTime, (Write(Argument(c, 1), std::max(player.given, 0) * TimeAPicture), Write(Argument(c, 2), Rate)))
extern "C" void original_mwSfdPause(Ps2Cpu* c);
extern "C" void log_mwSfdPause(Ps2Cpu* c)
{
    const bool on = Argument(c, 1) != 0;
    if (!On())
    {
        original_mwSfdPause(c);
    }
    else if (on != player.paused)
    {
        if (on)
        {
            player.pausedAt = refreshes;
        }
        else
        {
            player.started += refreshes - player.pausedAt;
        }
        player.paused = on;
    }
}
