// The room directory's messages (src/online_protocol.h): no disc needed
#include "online_protocol.h"

#include <cstdio>
#include <cstdlib>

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

int main()
{
    // A room carries a seed and a Daily Challenge day; a run's result carries its replay's hash; "verified" is never taken from a message
    {
        Room room;
        room.id = "r1";
        room.seed = 123456789u;
        room.dailyDay = 20700;
        Room back;
        CHECK(ParseRoom(RoomMessage(room), back) && back.seed == 123456789u && back.dailyDay == 20700);
        RunResult run;
        run.player = "Kevin";
        run.scenario = 2;
        run.frames = 54000;
        run.seed = 7;
        run.replayHash = std::string(64, 'a');
        run.replayBytes = 4096;
        run.verified = true;
        RunResult got;
        CHECK(ParseResult(ResultMessage(run), got) && got.frames == 54000 && got.replayHash == run.replayHash && got.replayBytes == 4096 && !got.verified);
        run.replayHash = "zz";
        CHECK(!ParseResult(ResultMessage(run), got));
        run.replayHash.clear();
        run.frames = 0;
        CHECK(!ParseResult(ResultMessage(run), got));
    }

    // Names: the lobbies take 1 to 8 printable characters
    CHECK(CheckName("Kevin").empty());
    CHECK(CheckName("12345678").empty());
    CHECK(!CheckName("").empty());
    CHECK(!CheckName("123456789").empty());
    CHECK(!CheckName(" Kevin").empty());
    CHECK(!CheckName("Kevin ").empty());
    CHECK(!CheckName("Ke\tvin").empty());
    CHECK(!CheckName("Kévin").empty());
    CHECK(CheckName("A B").empty());

    // Rules round trip, and bad ones are refused
    HostRules rules;
    rules.virus = 3;
    rules.bite = 0;
    rules.damage = 5;
    rules.time = 4;
    HostRules back;
    CHECK(ParseRules(EncodeRules(rules), back));
    CHECK(back == rules);
    rules.partner = 2;
    rules.inventory = 8;
    CHECK(ParseRules(EncodeRules(rules), back));
    CHECK(back == rules);
    CHECK(!ParseRules("v2,b2,d2", back));        // a part missing
    CHECK(!ParseRules("v6,b2,d2,t2", back));     // out of range
    CHECK(!ParseRules("v2,b2,d2,t5", back));
    CHECK(!ParseRules("v2,b2,d2,tx", back));
    CHECK(!ParseRules("v2,b2,d2,t2,q1", back));  // an unknown part
    CHECK(!ParseRules("", back));

    // Wire lines: values with spaces, equals signs and percent signs survive
    Message m;
    m.verb = "HOST";
    m.fields = {{"name", "Kevin's room = 100%"}, {"password", ""}};
    const std::string line = Encode(m);
    CHECK(line.find('\n') == line.size() - 1);
    Message decoded;
    CHECK(Decode(line, decoded));
    CHECK(decoded.verb == "HOST");
    CHECK(decoded.Get("name") == "Kevin's room = 100%");
    CHECK(decoded.Find("password") != nullptr && decoded.Get("password").empty());
    CHECK(decoded.Find("missing") == nullptr);
    CHECK(!Decode("", decoded));
    CHECK(!Decode("HOST name", decoded));          // no equals
    CHECK(!Decode("HOST name=%G1", decoded));      // a bad escape
    CHECK(!Decode("HOST name=%4", decoded));       // a cut escape
    CHECK(!Decode("HOST  name=a", decoded));       // an empty token

    // A room round trip, and the checks on its fields
    Room room;
    room.id = "r7";
    room.name = "Zoo run";
    room.host = "Kevin";
    room.game = Game::File2;
    room.scenario = 9;
    room.players = 2;
    room.maxPlayers = 4;
    room.locked = true;
    room.ruleSet = "Hard night";
    room.rules.virus = 3;
    room.members = {"Kevin", "A,B", "50%"};
    Room parsed;
    CHECK(ParseRoom(RoomMessage(room), parsed));
    CHECK(parsed.id == "r7" && parsed.name == "Zoo run" && parsed.scenario == 9 && parsed.locked && parsed.rules.virus == 3);
    CHECK(parsed.ruleSet == "Hard night" && parsed.game == Game::File2);
    CHECK(parsed.members == room.members);
    Message bad = RoomMessage(room);
    for (auto& field : bad.fields)
    {
        if (field.first == "scenario")
        {
            field.second = "11";  // File 2 has 11 scenarios: 0 to 10
        }
    }
    CHECK(!ParseRoom(bad, parsed));
    room.game = Game::File1;
    room.scenario = 5;           // File 1 has 5
    CHECK(!ParseRoom(RoomMessage(room), parsed));
    room.scenario = 4;
    room.players = 5;            // more than the room holds
    CHECK(!ParseRoom(RoomMessage(room), parsed));
    room.players = 3;
    room.ps2Players = 4;         // more PS2 players than players
    CHECK(!ParseRoom(RoomMessage(room), parsed));

    // What the game's lobby lets a room set: carried through, and checked against the game
    Room options;
    options.id = "r9";
    options.name = "Options";
    options.host = "Kevin";
    options.game = Game::File2;
    options.difficulty = 3;
    options.infinity = true;
    options.nightmare = true;
    options.tone = 6;
    CHECK(ParseRoom(RoomMessage(options), parsed));
    CHECK(parsed.difficulty == 3 && parsed.infinity && parsed.nightmare && parsed.tone == 6 && parsed.mode == 0);
    CHECK(std::string(DifficultyName(4)) == "Custom" && std::string(ToneName(6)) == "Looking for SP");
    Room bad2 = options;
    bad2.difficulty = 5;
    CHECK(!ParseRoom(RoomMessage(bad2), parsed));
    bad2 = options;
    bad2.tone = ToneCount();
    CHECK(!ParseRoom(RoomMessage(bad2), parsed));
    bad2 = options;
    bad2.game = Game::File1;          // File 1 has no Nightmare and no room tones
    CHECK(!ParseRoom(RoomMessage(bad2), parsed));
    bad2.nightmare = false;
    bad2.tone = 0;
    bad2.mode = 1;                    // File 1's free mode is File 1's own
    CHECK(ParseRoom(RoomMessage(bad2), parsed) && parsed.mode == 1);
    bad2.game = Game::File2;          // ... and File 2 has none
    CHECK(!ParseRoom(RoomMessage(bad2), parsed));

    // A PS2 player in the room: the original rules
    room.ps2Players = 1;
    room.rules.virus = 4;
    CHECK(EffectiveRules(room) == OriginalRules());
    room.ps2Players = 0;
    CHECK(EffectiveRules(room).virus == 4);

    CHECK(ScenarioCount(Game::File1) == 5 && ScenarioCount(Game::File2) == 11);
    CHECK(std::string(ScenarioName(Game::File2, 8)) == "Showdown 1");
    CHECK(std::string(ScenarioName(Game::File1, 9)) == "?");

    if (g_failures == 0)
    {
        std::printf("online_protocol_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
