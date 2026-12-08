// The waiting room's additions (src/online_room.cpp): what the lobby tells the game about a room is kept as the lobby's own messages arrive, and the panel's lines
// say the rule set, the AI partners, the difficulty and the players; a room without our rows has no panel. No game, no disc.
#include "lobby_player.h"
#include "lobby_server.h"
#include "lobby_wire.h"
#include "online_room.h"

#include <cstdio>

using namespace Lobby;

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
void Told(uint16_t cmd, const Bytes& payload)
{
    Frame f;
    f.who = FromServer;
    f.kind = Tell;
    f.cmd = cmd;
    f.id = 1;
    f.payload = payload;
    OnlineRoom::Feed(false, f);
}

Bytes Named(unsigned rule, const std::string& name)
{
    Bytes p;
    Put8(p, rule);
    PutText16(p, name);
    return p;
}

Bytes Choice(unsigned rule, unsigned choice, const std::string& name)
{
    Bytes p;
    Put8(p, rule);
    Put8(p, choice);
    PutText16(p, name);
    return p;
}

// The room as our lobby server describes it with its additions (src/lobby_server.cpp): three of the game's rules, then the rule set and the AI partners
void OurRoom()
{
    OnlineRoom::Reset();
    Told(Cmd::RuleCount, {5});
    const char* names[5] = {"number of players", "wait limit", "difficulty level", "rule set", "ai partners"};
    for (unsigned n = 0; n < 5; n++)
    {
        Told(Cmd::RuleName, Named(n, names[n]));
    }
    Told(Cmd::ChoiceName, Choice(2, 1, "normal"));
    Told(Cmd::ChoiceName, Choice(2, 3, "very hard"));
    Told(Cmd::ChoiceName, Choice(3, 0, "original"));
    Told(Cmd::ChoiceName, Choice(3, 2, "rough"));
    Told(Cmd::ChoiceName, Choice(4, 0, "off"));
    Told(Cmd::ChoiceName, Choice(4, 1, "on"));
    Told(Cmd::RuleValue, {2, 1});
    Told(Cmd::RuleValue, {3, 2});
    Told(Cmd::RuleValue, {4, 1});
    Told(Cmd::SlotPlayers, {0, 1, 0, 2, 0, 0, 0, 4, 0, 2});
}
}

int main()
{
    OnlineRoom::Reset();
    CHECK(OnlineRoom::Describe().ruleSet.empty());   // nothing told: no panel

    OurRoom();
    OnlineRoom::Lines lines = OnlineRoom::Describe();
    CHECK(lines.ruleSet == "Rule set|rough" && lines.partners == "AI partners|on" && lines.difficulty == "Difficulty|normal" && lines.players == "Players|2 of 4");

    // The host changes the rule set and the difficulty: the next answers show it
    Told(Cmd::RuleValue, {3, 0});
    Told(Cmd::RuleValue, {2, 3});
    lines = OnlineRoom::Describe();
    CHECK(lines.ruleSet == "Rule set|original" && lines.difficulty == "Difficulty|very hard");

    // What the game itself sends is not taken for an answer (a query for rule 3's value)
    Frame query;
    query.who = FromClient;
    query.kind = Query;
    query.cmd = Cmd::RuleValue;
    query.payload = {3, 2};
    OnlineRoom::Feed(true, query);
    CHECK(OnlineRoom::Describe().ruleSet == "Rule set|original");

    // A value the game itself chooses in the Rule screen (its SetRule) shows at once: the lobby answers that with nothing but a yes
    query.cmd = Cmd::SetRule;
    query.payload = {3, 2};
    OnlineRoom::Feed(true, query);
    CHECK(OnlineRoom::Describe().ruleSet == "Rule set|rough");

    // Every label and value fits its column at the font's size, for every choice the lobby server offers
    for (const std::string& line : {lines.ruleSet, lines.partners, lines.difficulty, lines.players})
    {
        const size_t split = line.find('|');
        CHECK(split != std::string::npos && static_cast<int>(split) <= OnlineRoom::MostLabelLetters && static_cast<int>(line.size() - split - 1) <= OnlineRoom::MostValueLetters);
    }

    // A room of a PS2 server has none of our rows: no panel
    OnlineRoom::Reset();
    Told(Cmd::RuleCount, {3});
    Told(Cmd::RuleName, Named(0, "number of players"));
    Told(Cmd::RuleName, Named(1, "wait limit"));
    Told(Cmd::RuleName, Named(2, "difficulty level"));
    CHECK(OnlineRoom::Describe().ruleSet.empty());

    // The lobby server's own answers, asked as the game asks them when it makes a room: the lines come out right from what it really sends
    {
        Server server;
        Settings settings;
        settings.extras = true;
        CHECK(server.Start(0, true, settings));
        Test::Player host;
        CHECK(host.Login(server.Port(), "Kevin"));
        Frame f;
        CHECK(host.Ask(HelloCommand, {}, f));   // one of ours: a PS2 player could not change the additions
        CHECK(host.Ask(Cmd::AreaSelect, {0, 1}, f) && host.Ask(Cmd::RoomEnter, {0, 1}, f) && host.Ask(Cmd::SlotCreate, {0, 3}, f));
        OnlineRoom::Reset();
        CHECK(host.Ask(Cmd::RuleCount, {0, 3}, f));
        OnlineRoom::Feed(false, f);
        const unsigned count = f.payload[0];
        for (unsigned rule = 0; rule < count; rule++)
        {
            CHECK(host.Ask(Cmd::RuleName, {0, 3, static_cast<uint8_t>(rule)}, f));
            OnlineRoom::Feed(false, f);
            CHECK(host.Ask(Cmd::RuleChoiceCount, {0, 3, static_cast<uint8_t>(rule)}, f));
            const unsigned choices = f.payload[1];
            for (unsigned choice = 0; choice < choices; choice++)
            {
                CHECK(host.Ask(Cmd::ChoiceName, {0, 3, static_cast<uint8_t>(rule), static_cast<uint8_t>(choice)}, f));
                OnlineRoom::Feed(false, f);
            }
            CHECK(host.Ask(Cmd::RuleValue, {0, 3, static_cast<uint8_t>(rule)}, f));
            OnlineRoom::Feed(false, f);
        }
        CHECK(host.Ask(Cmd::SlotPlayers, {0, 3}, f));
        OnlineRoom::Feed(false, f);
        const OnlineRoom::Lines real = OnlineRoom::Describe();
        CHECK(real.ruleSet == "Rule set|original" && real.partners == "AI partners|off" && real.difficulty == "Difficulty|normal" && real.players == "Players|1 of 4");
        // The host picks the brutal rule set: the lobby's next answer is what the panel shows
        CHECK(host.Ask(Cmd::SetRule, {3, 3}, f));
        CHECK(host.Ask(Cmd::RuleValue, {0, 3, 3}, f));
        OnlineRoom::Feed(false, f);
        CHECK(OnlineRoom::Describe().ruleSet == "Rule set|brutal");
    }
    std::printf(g_failures == 0 ? "online_room_test: ok\n" : "online_room_test: FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
