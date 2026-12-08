// Rankings and the Daily Challenge over the directory's wire (RESULT, TOP, DAILY): a time counts only with a replay that plays back to it, the player is the one
// logged in, and a server without rankings says so. No disc needed.
#include "online_client.h"
#include "online_server.h"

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
Message Ask(Connection& c, const Message& request)
{
    Message reply;
    std::vector<Message> pushes;
    c.Ask(request, reply, pushes);
    return reply;
}
}

int main()
{
    auto rankings = std::make_shared<Rankings>(
        [](const RunResult&, const std::string& replay) {
            unsigned frames = 0;
            return std::sscanf(replay.c_str(), "TIME %u", &frames) == 1 ? Rankings::Replayed{true, frames, ""} : Rankings::Replayed{false, 0, "does not play back"};
        },
        [] { return 20800u; });
    ServerOptions options;
    options.rankings = rankings;
    options.today = [] { return 20800u; };
    Server server;
    CHECK(server.Start(0, true, options));
    Connection kevin, mark;
    std::string name, motd, error;
    CHECK(kevin.Open("127.0.0.1", server.Port(), Game::File2, "Kevin", name, motd, error));
    CHECK(mark.Open("127.0.0.1", server.Port(), Game::File2, "Mark", name, motd, error));

    const std::string replay = "TIME 5400";
    RunResult run;
    run.player = "SomeoneElse";   // (the server uses the name logged in)
    run.game = Game::File2;
    run.scenario = 1;
    run.difficulty = 1;
    run.frames = 5400;
    run.replayHash = Sha256Hex(replay);
    run.replayBytes = static_cast<uint32_t>(replay.size());
    Message submit = ResultMessage(run);
    submit.fields.emplace_back("replaydata", replay);
    Message reply = Ask(kevin, submit);
    CHECK(reply.verb == "OK" && reply.Get("verdict") == "verified" && reply.Get("rank") == "1");
    // Without the replay, or with a time the replay does not reach: refused
    Message noReplay = ResultMessage(run);
    CHECK(Ask(mark, noReplay).Get("reason") == "rejected");
    RunResult quick = run;
    quick.frames = 1000;
    Message lie = ResultMessage(quick);
    lie.fields.emplace_back("replaydata", replay);
    CHECK(Ask(mark, lie).Get("reason") == "rejected");
    // The board, under the name logged in (not the one in the message)
    Message top;
    top.verb = "TOP";
    top.fields = {{"game", "file2"}, {"scenario", "1"}, {"diff", "1"}};
    reply = Ask(mark, top);
    CHECK(reply.verb == "OK" && reply.Get("top") == "Kevin=5400");
    // The Daily Challenge: today's scenario and seed, and a run for it counts on the day's board
    Message daily;
    daily.verb = "DAILY";
    daily.fields = {{"game", "file2"}};
    reply = Ask(mark, daily);
    const Daily today = DailyFor(20800, Game::File2);
    CHECK(reply.verb == "OK" && reply.GetInt("day") == 20800 && reply.GetInt("scenario") == today.scenario && reply.Get("seed") == std::to_string(today.seed));
    RunResult dailyRun = run;
    dailyRun.scenario = today.scenario;
    dailyRun.difficulty = today.difficulty;
    dailyRun.rules = today.rules;
    dailyRun.seed = today.seed;
    dailyRun.dailyDay = 20800;
    Message dailySubmit = ResultMessage(dailyRun);
    dailySubmit.fields.emplace_back("replaydata", replay);
    CHECK(Ask(mark, dailySubmit).Get("verdict") == "verified");
    CHECK(Ask(kevin, daily).Get("top") == "Mark=5400");
    // A server that keeps no rankings says so
    Server plain;
    CHECK(plain.Start(0, true, ServerOptions{}));
    Connection c;
    CHECK(c.Open("127.0.0.1", plain.Port(), Game::File2, "Kevin", name, motd, error));
    CHECK(Ask(c, top).Get("reason") == "norankings");
    std::printf(g_failures == 0 ? "online_rankings_server_test: ok\n" : "online_rankings_server_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
