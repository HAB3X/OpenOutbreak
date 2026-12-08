// Rankings and the Daily Challenge (src/online_rankings.h): a time counts only when its replay plays back to it. No disc needed.
#include "online_rankings.h"

#include <cstdio>

using namespace Online;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

namespace
{
RunResult Make(const std::string& player, uint32_t frames, const std::string& replay, int scenario = 1, int difficulty = 1)
{
    RunResult r;
    r.player = player;
    r.game = Game::File2;
    r.scenario = scenario;
    r.difficulty = difficulty;
    r.frames = frames;
    r.replayHash = Sha256Hex(replay);
    r.replayBytes = static_cast<uint32_t>(replay.size());
    return r;
}

// A replay whose text says its own time: "TIME 5400" (a stand-in for playing a script back)
Rankings::Replayed Play(const RunResult&, const std::string& replay)
{
    unsigned frames = 0;
    if (std::sscanf(replay.c_str(), "TIME %u", &frames) != 1)
    {
        return {false, 0, "The replay does not play back"};
    }
    return {true, frames, ""};
}
}

int main()
{
    CHECK(Sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Sha256Hex(std::string(1000, 'a')) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

    // The Daily Challenge: the same for a day and a game, valid, and the days differ
    for (Game game : {Game::File1, Game::File2})
    {
        const Daily a = DailyFor(20800, game), b = DailyFor(20800, game);
        CHECK(a.scenario == b.scenario && a.seed == b.seed && a.difficulty == b.difficulty && a.rules == b.rules && a.seed != 0);
        CHECK(a.scenario >= 0 && a.scenario < ScenarioCount(game) && a.difficulty >= 0 && a.difficulty <= 4);
        int changes = 0;
        for (uint32_t day = 20800; day < 20830; day++)
        {
            const Daily d = DailyFor(day, game), e = DailyFor(day + 1, game);
            changes += d.seed != e.seed;
            HostRules rules;
            CHECK(ParseRules(EncodeRules(d.rules), rules));
        }
        CHECK(changes == 30);
    }

    // Without a verifier a run is kept and does not rank
    {
        Rankings none;
        const std::string replay = "TIME 5400";
        const Outcome o = none.Submit(Make("Kevin", 5400, replay), replay);
        CHECK(o.verdict == Verdict::Pending && none.Pending() == 1 && none.Top(Game::File2, 1, 1).empty());
    }

    Rankings board(Play, [] { return 20800u; });
    const std::string fast = "TIME 5000", slow = "TIME 6000", cheat = "TIME 100";
    CHECK(board.Submit(Make("Kevin", 6000, slow), slow).verdict == Verdict::Verified);
    CHECK(board.Submit(Make("Mark", 5000, fast), fast).rank == 1);
    CHECK(board.Top(Game::File2, 1, 1).size() == 2 && board.Top(Game::File2, 1, 1)[0].player == "Mark");
    // A time the replay does not reach, a replay that is not the one named, one that does not play: refused
    CHECK(board.Submit(Make("Cheat", 100, slow), slow).verdict == Verdict::Rejected);          // the replay reaches 6000
    RunResult wrongHash = Make("Cheat", 5000, fast);
    wrongHash.replayHash = Sha256Hex(slow);
    CHECK(board.Submit(wrongHash, fast).verdict == Verdict::Rejected);
    RunResult wrongSize = Make("Cheat", 5000, fast);
    wrongSize.replayBytes++;
    CHECK(board.Submit(wrongSize, fast).verdict == Verdict::Rejected);
    CHECK(board.Submit(Make("Cheat", 5000, "junk"), "junk").verdict == Verdict::Rejected);
    CHECK(board.Submit(Make("Cheat", 5000, ""), "").verdict == Verdict::Rejected);
    CHECK(board.Submit(Make("", 5000, fast), fast).verdict == Verdict::Rejected);
    (void)cheat;
    CHECK(board.Top(Game::File2, 1, 1).size() == 2);
    // A player's best only: a slower run of Mark's does not replace his time; a faster one does
    CHECK(board.Submit(Make("Mark", 6000, slow), slow).rank == 0);
    CHECK(board.Top(Game::File2, 1, 1)[0].frames == 5000);
    const std::string faster = "TIME 4000";
    CHECK(board.Submit(Make("Mark", 4000, faster), faster).rank == 1 && board.Top(Game::File2, 1, 1).size() == 2);
    // Another scenario or difficulty is another board
    CHECK(board.Top(Game::File2, 2, 1).empty() && board.Top(Game::File2, 1, 2).empty() && board.Top(Game::File1, 1, 1).empty());

    // The Daily Challenge: only today's, with its scenario, level and seed; ranked on the day's board and the plain board
    const Daily today = DailyFor(20800, Game::File2);
    RunResult run = Make("Kevin", 4500, "TIME 4500", today.scenario, today.difficulty);
    run.dailyDay = 20800;
    run.seed = today.seed;
    run.rules = today.rules;
    CHECK(board.Submit(run, "TIME 4500").verdict == Verdict::Verified);
    CHECK(board.DailyTop(20800, Game::File2).size() == 1 && board.DailyTop(20800, Game::File2)[0].player == "Kevin");
    RunResult stale = run;
    stale.dailyDay = 20799;
    CHECK(board.Submit(stale, "TIME 4500").verdict == Verdict::Rejected);
    RunResult wrongSeed = run;
    wrongSeed.seed++;
    CHECK(board.Submit(wrongSeed, "TIME 4500").verdict == Verdict::Rejected);
    RunResult wrongMap = run;
    wrongMap.scenario = (today.scenario + 1) % ScenarioCount(Game::File2);
    CHECK(board.Submit(wrongMap, "TIME 4500").verdict == Verdict::Rejected);

    // The boards survive a restart
    Rankings again(Play, [] { return 20800u; });
    CHECK(again.Load(board.Save()) && again.Top(Game::File2, 1, 1).size() == 2 && again.Top(Game::File2, 1, 1)[0].frames == 4000 && again.DailyTop(20800, Game::File2).size() == 1);
    CHECK(!again.Load("nonsense line here\n"));

    std::printf(g_failures == 0 ? "online_rankings_test: ok\n" : "online_rankings_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
