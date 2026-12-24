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
    Message reply;
    CHECK(kevin.SubmitResult(run, replay, reply));
    CHECK(reply.verb == "OK" && reply.Get("verdict") == "verified" && reply.Get("rank") == "1");
    // Without the replay, or with a time the replay does not reach: refused
    CHECK(mark.SubmitResult(run, "", reply) && reply.Get("reason") == "rejected");
    RunResult quick = run;
    quick.frames = 1000;
    CHECK(mark.SubmitResult(quick, replay, reply) && reply.Get("reason") == "rejected");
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
    CHECK(mark.SubmitResult(dailyRun, replay, reply) && reply.Get("verdict") == "verified");
    CHECK(Ask(kevin, daily).Get("top") == "Mark=5400");
    // A server that keeps no rankings says so
    Server plain;
    CHECK(plain.Start(0, true, ServerOptions{}));
    Connection c;
    CHECK(c.Open("127.0.0.1", plain.Port(), Game::File2, "Kevin", name, motd, error));
    CHECK(Ask(c, top).Get("reason") == "norankings");
    // A result handed to it is refused in words, and its replay's bytes are passed over: the connection goes on as before
    CHECK(c.SubmitResult(run, replay, reply) && reply.Get("reason") == "norankings");
    Message ping;
    ping.verb = "PING";
    CHECK(Ask(c, ping).verb == "PONG");

    // The replay is framed, not put in a line: one far longer than a line (300,000 bytes, with newlines and every byte value in it) arrives whole, and one over the
    // limit is refused with the connection closed
    std::string big = "TIME 7000\n";
    for (int i = 0; big.size() < 300000; i++)
    {
        big += static_cast<char>(i * 31);
    }
    RunResult longRun = run;
    longRun.frames = 7000;
    longRun.scenario = 2;
    longRun.replayHash = Sha256Hex(big);
    CHECK(mark.SubmitResult(longRun, big, reply) && reply.Get("verdict") == "verified");
    CHECK(Ask(mark, ping).verb == "PONG");
    CHECK(!mark.SubmitResult(longRun, std::string(MaxReplayBytes + 1, 'x'), reply));   // (the client does not send it)
    Message tooBig = ResultMessage(longRun);
    for (auto& field : tooBig.fields)
    {
        if (field.first == "replaybytes")
        {
            field.second = std::to_string(MaxReplayBytes + 1);
        }
    }
    CHECK(Ask(mark, tooBig).Get("reason") == "replaysize");
    bool closed = false;
    Message none;
    for (int n = 0; n < 30 && !closed; n++)
    {
        mark.Receive(none, 100, &closed);
    }
    CHECK(closed);
    std::printf(g_failures == 0 ? "online_rankings_server_test: ok\n" : "online_rankings_server_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
