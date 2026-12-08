// Fastest-clear rankings and the Daily Challenge, kept by a server. A clear counts only when its replay (the recorded inputs, tools/replay_run.py and the
// runtime's replay.cpp) plays back to the same result: the server never takes a time on a player's word. A run arrives as a RunResult with its replay's text;
// the replay's SHA-256 must be the one the result names, and a verifier (a replay of the run, by a command the server's owner sets) must say the same clear time.
// Without a verifier a run is kept as pending and does not rank.
#pragma once

#include "online_protocol.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Online
{
// The SHA-256 of text as 64 lowercase hex digits
std::string Sha256Hex(const std::string& data);

// What the Daily Challenge is on a day (days since 1970-01-01): one scenario, difficulty and seed for everyone, the same on every server
struct Daily
{
    uint32_t day = 0;
    Game game = Game::File2;
    int scenario = 0;
    int difficulty = 1;       // the game's levels, 4 Custom
    HostRules rules;          // the four numbers, when the difficulty is Custom
    uint32_t seed = 0;
};
Daily DailyFor(uint32_t day, Game game);
uint32_t TodayNumber();       // from the clock, UTC

struct Entry
{
    std::string player;
    uint32_t frames = 0;
    std::string replayHash;
    uint32_t day = 0;
};

enum class Verdict { Verified, Pending, Rejected };
struct Outcome
{
    Verdict verdict = Verdict::Rejected;
    std::string reason;       // in words, for the player
    int rank = 0;             // 1 for the fastest, when ranked
};

class Rankings
{
public:
    // What the verifier says of a replay: whether it plays back, and the clear time it reaches
    struct Replayed
    {
        bool ok = false;
        uint32_t frames = 0;
        std::string reason;
    };
    using Verifier = std::function<Replayed(const RunResult&, const std::string& replay)>;

    explicit Rankings(Verifier verifier = nullptr, std::function<uint32_t()> today = TodayNumber) : m_verifier(std::move(verifier)), m_today(std::move(today)) {}

    Outcome Submit(const RunResult& result, const std::string& replay);
    // The fastest verified clears of a scenario at a difficulty (a player once, best time), at most `count`
    std::vector<Entry> Top(Game game, int scenario, int difficulty, size_t count = 10) const;
    // The same for one day's challenge
    std::vector<Entry> DailyTop(uint32_t day, Game game, size_t count = 10) const;
    size_t Pending() const { return m_pending; }

    // The boards in a text file, and back (one line a clear)
    std::string Save() const;
    bool Load(const std::string& text);

private:
    static std::string Key(Game game, int scenario, int difficulty);
    Verifier m_verifier;
    std::function<uint32_t()> m_today;
    std::map<std::string, std::vector<Entry>> m_boards;   // by Key, fastest first
    std::map<std::string, std::vector<Entry>> m_daily;    // by "day:game"
    size_t m_pending = 0;
};
}
