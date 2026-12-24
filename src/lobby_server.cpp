// The lobby server (lobby_server.h)
#include "lobby_server.h"

#include "online_pump.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <set>

namespace Lobby
{
namespace
{
constexpr int SlotsPerRoom = 20;
constexpr int AfterGameArea = 51; // where the games keep a player between a match and the next lobby

// The status numbers the screens know
constexpr int AreaOpen = 3, AreaClosed = 0;
constexpr int SlotFree = 1, SlotBeingMade = 2, SlotOpen = 3, SlotFull = 4;

int64_t NowMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// The longest of each text a client may set: what is longer is cut before it is kept or told to another player's game (the games' own screens type far less)
constexpr size_t MaxNickname = 32, MaxTitle = 64, MaxPassword = 32, MaxChat = 512, MaxEventData = 1024, MaxCustomRules = 255;
// The scenario numbers a slot may be given: none above the count of the game's online scenarios (File 2 eleven, File 1 five). Whether the games count them from 0 or
// from 1 has not been read off a game, so both ends are let through. The type byte (the original server's note: the disc or hard-disk kind of host and joiner) has only
// been seen as 0x11 from our games; each half is let be 1 or 2. UNVERIFIED beyond that: a PS2 host with another type keeps the slot's last value
constexpr int MaxScenarioFile2 = 11, MaxScenarioFile1 = 5;
bool KnownType(int type) { return (type >> 4) >= 1 && (type >> 4) <= 2 && (type & 15) >= 1 && (type & 15) <= 2; }

std::string Cut(std::string text, size_t most)
{
    if (text.size() > most)
    {
        text.resize(most);
    }
    return text;
}

Bytes TextPayload(unsigned number, const std::string& text)
{
    Bytes out;
    Put16(out, number);
    PutText16(out, text);
    return out;
}
}

Bytes HelloPayload(const std::string& session, uint8_t marks, const Bytes& token)
{
    Bytes out(session.begin(), session.end());
    out.push_back(marks);
    Bytes secret = token;
    secret.resize(TokenBytes);
    PutBytes(out, secret);
    return out;
}

// The rule sets of the Rule screen's "rule set" row (choice 0 keeps the original rules): the choices of the four Difficulty rows (src/rules.cpp) each sets
struct RuleSetNumbers
{
    const char* name;
    int numbers[4];   // virus gauge rise, virus gauge per bite, damage taken, scenario timer speed
};
constexpr RuleSetNumbers RuleSets[5] = {{"original", {2, 2, 2, 2}}, {"gentle", {1, 1, 1, 2}}, {"rough", {3, 3, 3, 2}}, {"brutal", {4, 4, 4, 3}}, {"custom", {2, 2, 2, 2}}};
// The last choice of the row: the host's own settings (what his game published on its control connection), not numbers of ours
constexpr int CustomRuleSet = 4;

struct Server::State
{
    struct Client
    {
        int id = 0;             // the pump's number for its connection
        std::string address;    // where it connected from
        Bytes pending;          // what it sent that is not a whole frame yet
        bool loggedIn = false;
        std::string handle = "      ";
        Bytes nickname;
        Bytes stats;            // the character's record the game sends (0xD0 bytes)
        int area = 0, room = 0, slot = 0;
        bool host = false;
        int player = 0;         // the player number in the slot, from 1
        int game = 0;
        bool alive = true;
        std::string session;    // from its login, as DecodeSession
        bool ours = false;      // said hello (on this connection or its game's control connection): an OpenOutbreak game, not a PS2 one
        bool control = false;   // a game's control connection (it is no player: it never logs in)
        std::unique_ptr<Frame> heldLeave;   // his 0x6002 (the game lets go of its slot to dial the game server), which is not answered until every game of his match has asked
        int64_t heldSince = 0;
    };
    struct Rule
    {
        std::string name;
        bool changeable = false;
        int value = 0;
        std::vector<std::string> choices;
    };
    struct Slot
    {
        std::string title = "(free)";
        int status = SlotFree;
        int scenario = 0;
        int type = 0;
        std::string password;
        bool hasPassword = false;
        std::vector<Rule> rules;
        int64_t deadline = 0;
        int game = 0;
    };
    struct Area
    {
        std::string name, description;
        bool active = true;
        int kind = 0; // 0 plain, 1 nightmare, 2 friendly fire, 3 both, 4 infinity
        // The scenarios the area plays (bit n is scenario n + 1 of the games' list of eleven online ones). A player gets those his records say he has played to,
        // or all of them when `open`: Elimination and Showdown are for everybody
        uint32_t scenarios = 0x7FF;
        bool open = false;
    };

    // What is kept of a session: the address it logged in from (the lobby login, or the control connection's hello, whichever came first), the secret given to its
    // control connection, and the game it was started in: the game server (src/game_relay.h) is dialled after the lobby connection is closed, so it asks this
    struct Known
    {
        std::string address;
        Bytes token;
        bool proof = false;     // its game shows the secret to the relay
        int game = 0;
        int64_t gameAt = 0;
        bool dialled = false;   // the relay has asked for it: the relay says when its game is over
    };
    struct Failures
    {
        int count = 0;
        int64_t since = 0;
    };

    Settings settings;
    Online::Pump pump;
    std::mutex lock;   // everything below; the pump's handlers take it, and nothing is sent while it is held (Pump::Send only queues)
    std::vector<std::shared_ptr<Client>> clients;   // the connections that stand: one that ends is taken out
    std::vector<Area> areas;
    std::map<int, Slot> slots; // by (area * 100 + room) * 100 + slot
    int nextId = 0, nextGame = 1, nextHandle = 1;
    std::map<std::string, Known> known;
    std::map<std::string, Failures> failures;   // refused logins and hellos, by address
    int64_t lastBeat = 0, lastPrune = 0;
    Slot blank;   // what a question about a slot that does not exist is answered from
    // The custom settings each host's game published (his session's), one byte a row
    std::map<std::string, Bytes> customRulesOf;
    // The sessions whose player has marked himself ready in his slot (cleared when he leaves it or the game starts)
    std::set<std::string> readySessions;
    int roomsPerArea = 6;

    State() { ConfigureAreas(false); }

    void ConfigureAreas(bool file1)
    {
        roomsPerArea = file1 ? 10 : 6;
        if (file1)
        {
            areas = {{"East Town", "<BODY><SIZE=3>standard rules<END>", true, 0}, {"West Town", "<BODY><SIZE=3>individual games<END>", true, 0}};
            return;
        }
        areas = {{"Free Area", "<BODY><SIZE=3>Join games or make your own<END>", true, 0},
                 {"Nightmare", "<BODY><SIZE=3>Nightmare mode is on<END>", true, 1},
                 {"Survival", "<BODY><SIZE=3>Friendly fire is on<END>", true, 2},
                 {"Panic", "<BODY><SIZE=3>Nightmare mode and friendly fire<END>", true, 3},
                 {"Infinity", "<BODY><SIZE=3>Infinite ammunition<END>", true, 4},
                 {"Elimination", "<BODY><SIZE=3>Elimination 1 to 3<END>", true, 0, 0xE0, true},
                 {"Showdown", "<BODY><SIZE=3>Showdown 1 to 3<END>", true, 0, 0x700, true}};
    }

    // ---- state helpers (the lock is held) ----

    static int Key(int area, int room, int slot) { return (area * 100 + room) * 100 + slot; }

    std::vector<Rule> MakeRules(int area) const
    {
        std::vector<Rule> rules;
        rules.push_back({"number of players", true, 2, {"two players", "three players", "four players"}});
        rules.push_back({"wait limit", true, 2, {"three minutes", "five minutes", "ten minutes", "fifteen minutes", "thirty minutes"}});
        rules.push_back({"difficulty level", true, 1, {"easy", "normal", "hard", "very hard"}});
        const int kind = area >= 1 && area <= static_cast<int>(areas.size()) ? areas[static_cast<size_t>(area - 1)].kind : 0;
        const std::vector<std::string> offOn = {"off", "on"};
        if (kind == 2 || kind == 3)
        {
            rules.push_back({"friendly fire", false, 1, offOn});
        }
        if (kind == 1 || kind == 3)
        {
            rules.push_back({"nightmare", false, 1, offOn});
        }
        if (kind == 4)
        {
            rules.push_back({"infinity", false, 1, offOn});
        }
        if (settings.extras)
        {
            // OpenOutbreak's additions, drawn by the game's own Rule screen: its list has room for two more rows, so the four Difficulty numbers come as one
            // named set (RuleSets below) and the AI partners as a switch
            rules.push_back({"rule set", true, 0, {RuleSets[0].name, RuleSets[1].name, RuleSets[2].name, RuleSets[3].name, RuleSets[CustomRuleSet].name}});
            rules.push_back({"ai partners", true, 0, offOn});
        }
        return rules;
    }

    bool ValidRoom(int area, int room) const { return area >= 1 && area <= static_cast<int>(areas.size()) && room >= 1 && room <= roomsPerArea; }
    bool ValidPlace(int area, int room, int slot) const { return ValidRoom(area, room) && slot >= 1 && slot <= SlotsPerRoom; }

    // The slot at a place. A place that does not exist (a number no screen offers) is answered as a free slot would be and nothing is kept for it: what is written
    // to it is lost, so no number a client sends makes a slot or reaches another room's
    Slot& SlotAt(int area, int room, int slot)
    {
        if (!ValidPlace(area, room, slot))
        {
            blank = Slot();
            blank.rules = MakeRules(area);
            return blank;
        }
        auto it = slots.find(Key(area, room, slot));
        if (it == slots.end())
        {
            Slot s;
            s.rules = MakeRules(area);
            it = slots.emplace(Key(area, room, slot), s).first;
        }
        return it->second;
    }

    void Reset(int area, int room, int slot)
    {
        Slot& s = SlotAt(area, room, slot);
        s = Slot();
        s.rules = MakeRules(area);
    }

    static int MaxPlayers(const Slot& s) { return s.rules[0].value + 2; }

    static int WaitMinutes(const Slot& s)
    {
        static const int minutes[] = {3, 5, 10, 15, 30};
        return minutes[std::clamp(s.rules[1].value, 0, 4)];
    }

    // How long a game waits for players before it starts by itself (the limit its rule says, or the test's shorter one)
    int64_t WaitMs(const Slot& s) const { return settings.waitSeconds > 0 ? settings.waitSeconds * 1000LL : WaitMinutes(s) * 60 * 1000LL; }

    // The value of a rule by its name (the games' screens only know the rule's number)
    static int RuleByName(const Slot& s, const char* name)
    {
        for (const Rule& r : s.rules)
        {
            if (r.name == name)
            {
                return r.value;
            }
        }
        return 0;
    }

    // A player in the slot who is not one of ours (a PS2 player): the additions are fixed and the original rules apply
    bool LegacyIn(int area, int room, int slot) const
    {
        for (const auto& c : clients)
        {
            if (c->loggedIn && c->area == area && c->room == room && c->slot == slot && slot != 0 && !c->ours)
            {
                return true;
            }
        }
        return false;
    }

    // Whether a rule may be changed now: the area's own rules as the original server set them; the additions only while no PS2 player is in, and the
    // four numbers only while custom difficulty is on
    bool Changeable(int area, int room, int slot, size_t rule)
    {
        const Slot& s = SlotAt(area, room, slot);
        if (rule >= s.rules.size())
        {
            return false;
        }
        const std::string& name = s.rules[rule].name;
        const bool addition = name == "rule set" || name == "ai partners";
        return addition ? !LegacyIn(area, room, slot) : s.rules[rule].changeable;
    }

    int CountInSlot(int area, int room, int slot) const
    {
        int n = 0;
        for (const auto& c : clients)
        {
            n += c->loggedIn && c->area == area && c->room == room && c->slot == slot && slot != 0;
        }
        return n;
    }

    int CountInRoom(int area, int room) const
    {
        int n = 0;
        for (const auto& c : clients)
        {
            n += c->loggedIn && c->area == area && c->room == room && room != 0;
        }
        return n;
    }

    static Bytes HandlePair(const Client& c)
    {
        Bytes out;
        Put16(out, 6);
        out.insert(out.end(), c.handle.begin(), c.handle.end());
        Put16(out, static_cast<unsigned>(c.nickname.size()));
        PutBytes(out, c.nickname);
        return out;
    }

    // ---- sending ----

    void Send(Client& c, const Frame& f)
    {
        if (!c.alive)
        {
            return;
        }
        const Bytes data = Encode(f);
        pump.Send(c.id, std::string(data.begin(), data.end()));   // (queued: a client too slow to keep is closed by the pump, and Gone follows)
    }

    // A request answered "no", in words the games' own screens show (one line of their markup)
    void Refuse(Client& c, const Frame& query, const char* words)
    {
        Bytes p;
        PutText16(p, std::string("<LF=6><BODY><CENTER>") + words + "<END>");
        Reply(c, query, p, true);
    }

    void Reply(Client& c, const Frame& query, const Bytes& payload, bool error = false)
    {
        Frame f;
        f.who = FromServer;
        f.kind = Tell;
        f.cmd = query.cmd;
        f.id = query.id;
        f.error = error;
        f.payload = payload;
        Send(c, f);
    }

    void Push(Client& c, uint16_t cmd, const Bytes& payload, uint8_t kind = Broadcast)
    {
        Frame f;
        f.who = FromServer;
        f.kind = kind;
        f.cmd = cmd;
        f.id = static_cast<uint16_t>(++nextId);
        f.payload = payload;
        Send(c, f);
    }

    void PushIf(const std::function<bool(const Client&)>& pick, uint16_t cmd, const Bytes& payload)
    {
        for (const auto& c : clients)
        {
            if (c->loggedIn && pick(*c))
            {
                Push(*c, cmd, payload);
            }
        }
    }

    void ToSlot(int area, int room, int slot, uint16_t cmd, const Bytes& payload)
    {
        PushIf([=](const Client& c) { return c.area == area && c.room == room && c.slot == slot && slot != 0; }, cmd, payload);
    }

    // The slot's players and everyone in the room who is not in another slot: those looking at the slot list
    void ToSlotAndRoom(int area, int room, int slot, uint16_t cmd, const Bytes& payload)
    {
        PushIf([=](const Client& c) { return c.area == area && c.room == room && (c.slot == slot || c.slot == 0); }, cmd, payload);
    }

    void ToRoom(int area, int room, uint16_t cmd, const Bytes& payload)
    {
        PushIf([=](const Client& c) { return c.area == area && c.room == room && c.slot == 0; }, cmd, payload);
    }

    void ToArea(int area, uint16_t cmd, const Bytes& payload)
    {
        PushIf([=](const Client& c) { return c.area == area && c.room == 0; }, cmd, payload);
    }

    void ToAreaAndSelect(int area, uint16_t cmd, const Bytes& payload)
    {
        PushIf([=](const Client& c) { return (c.area == area || c.area == 0) && c.room == 0; }, cmd, payload);
    }

    // ---- telling others what changed ----

    Bytes SlotPlayersPayload(int area, int room, int slot)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put16(p, static_cast<unsigned>(CountInSlot(area, room, slot)));
        Put16(p, 0);
        Put16(p, static_cast<unsigned>(MaxPlayers(SlotAt(area, room, slot))));
        Put16(p, static_cast<unsigned>(CountInSlot(area, room, slot)));
        return p;
    }

    Bytes SlotStatusPayload(int area, int room, int slot)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put8(p, static_cast<unsigned>(SlotAt(area, room, slot).status));
        return p;
    }

    Bytes SlotAttributesPayload(int area, int room, int slot)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put16(p, static_cast<unsigned>(MaxPlayers(SlotAt(area, room, slot))));
        Put16(p, 4);
        Put16(p, 1);
        Put16(p, 4);
        Put16(p, 1);
        return p;
    }

    Bytes SlotPasswordPayload(int area, int room, int slot)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put8(p, SlotAt(area, room, slot).hasPassword ? 1u : 0u);
        return p;
    }

    Bytes SlotScenarioPayload(int area, int room, int slot)
    {
        const Slot& s = SlotAt(area, room, slot);
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put16(p, static_cast<unsigned>(s.type));
        Put16(p, static_cast<unsigned>(s.scenario));
        return p;
    }

    Bytes SlotTitlePayload(int area, int room, int slot) { return TextPayload(static_cast<unsigned>(slot), SlotAt(area, room, slot).title); }

    void TellSlot(int area, int room, int slot)
    {
        ToSlotAndRoom(area, room, slot, Cmd::SlotPlayers, SlotPlayersPayload(area, room, slot));
        ToSlotAndRoom(area, room, slot, Cmd::SlotStatus, SlotStatusPayload(area, room, slot));
        ToSlotAndRoom(area, room, slot, Cmd::SlotAttributes, SlotAttributesPayload(area, room, slot));
        PushMarks(area, room, slot);
    }

    Bytes RoomPlayersPayload(int area, int room)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(room));
        Put16(p, static_cast<unsigned>(CountInRoom(area, room)));
        Put16(p, 3);
        Put16(p, 0xFFFF);
        Put16(p, 0);
        return p;
    }

    void TellRoomCount(int area, int room) { ToArea(area, Cmd::RoomPlayers, RoomPlayersPayload(area, room)); }

    Bytes AreaPlayersPayload(int area)
    {
        int lobby = 0, rooms = 0, game = 0;
        for (const auto& c : clients)
        {
            if (!c->loggedIn)
            {
                continue;
            }
            if (c->area == area)
            {
                (c->room == 0 ? lobby : rooms)++;
            }
            else if (c->area == AfterGameArea)
            {
                game++;
            }
        }
        Bytes p;
        Put16(p, static_cast<unsigned>(area));
        Put16(p, static_cast<unsigned>(lobby));
        Put16(p, static_cast<unsigned>(rooms));
        Put16(p, 0xFFFF);
        Put16(p, static_cast<unsigned>(game));
        return p;
    }

    void TellAreaCounts(int area) { ToAreaAndSelect(area, Cmd::AreaPlayers, AreaPlayersPayload(area)); }

    // What the screens show when a slot is empty again
    void TellSlotFree(int area, int room, int slot)
    {
        TellSlot(area, room, slot);
        ToRoom(area, room, Cmd::SlotPassword, SlotPasswordPayload(area, room, slot));
        ToSlotAndRoom(area, room, slot, Cmd::SlotScenario, SlotScenarioPayload(area, room, slot));
        ToSlotAndRoom(area, room, slot, Cmd::SlotTitle, SlotTitlePayload(area, room, slot));
    }

    void Say(const std::string& text) const
    {
        if (settings.log)
        {
            settings.log(text);
        }
    }

    // A client leaves its slot (or the whole server): the host's leaving cancels the game. `why` is for the log
    void LeaveSlot(Client& c, const char* why)
    {
        const int area = c.area, room = c.room, slot = c.slot;
        if (slot == 0)
        {
            return;
        }
        Say(std::string("player ") + c.handle + (c.host ? " (the host)" : "") + " leaves slot " + std::to_string(slot) + ": " + why);
        if (c.host)
        {
            const std::string text = "<LF=6><BODY><CENTER>host cancelled game<END>";
            Bytes p;
            PutText16(p, text);
            ToSlot(area, room, slot, Cmd::SlotCancelled, p);
        }
        else
        {
            Bytes p;
            Put16(p, 6);
            p.insert(p.end(), c.handle.begin(), c.handle.end());
            ToSlot(area, room, slot, Cmd::SlotLeave, p);
        }
        const bool wasHost = c.host;
        readySessions.erase(c.session);
        c.slot = 0;
        c.host = false;
        c.player = 0;
        const int left = CountInSlot(area, room, slot);
        Slot& s = SlotAt(area, room, slot);
        if (wasHost || left == 0)
        {
            Reset(area, room, slot);
            TellSlotFree(area, room, slot);
        }
        else if (s.status == SlotFull && left < MaxPlayers(s))
        {
            s.status = SlotOpen;
        }
        TellSlot(area, room, slot);
    }

    // The player's slot is let go of without a word to the others (the original server's 0x6002, which the games send as they go to the game server): the
    // others stay in their game, and the slot is freed only when nobody is left in it
    void DetachFromSlot(Client& c)
    {
        const int area = c.area, room = c.room, slot = c.slot;
        Say(std::string("player ") + c.handle + " lets go of slot " + std::to_string(slot) + " (0x6002)");
        readySessions.erase(c.session);
        c.area = c.room = c.slot = 0;
        c.host = false;
        c.player = 0;
        if (slot != 0 && CountInSlot(area, room, slot) == 0)
        {
            Reset(area, room, slot);
            TellSlotFree(area, room, slot);
        }
    }

    void Remove(Client& c)
    {
        if (!c.loggedIn)
        {
            c.alive = false;
            return;
        }
        const int area = c.area, room = c.room, game = c.game;
        LeaveSlot(c, "his connection ended");
        c.loggedIn = false;
        c.alive = false;
        c.heldLeave.reset();
        if (game != 0)
        {
            AnswerHeldLeaves(game);   // (the others need not wait for a player who is gone)
        }
        if (room != 0)
        {
            TellRoomCount(area, room);
        }
        if (area != 0)
        {
            TellAreaCounts(area);
        }
    }

    // ---- sessions ----

    bool Connected(const std::string& session, const Client* besides = nullptr) const
    {
        for (const auto& other : clients)
        {
            if (other.get() != besides && other->alive && (other->loggedIn || other->control) && other->session == session)
            {
                return true;
            }
        }
        return false;
    }

    // Everything kept for a session goes when no connection of it stands and it is in no game
    void ForgetIfIdle(const std::string& session)
    {
        const auto found = known.find(session);
        if (session.empty() || Connected(session) || (found != known.end() && found->second.game != 0))
        {
            return;
        }
        known.erase(session);
        customRulesOf.erase(session);
        readySessions.erase(session);
    }

    // A login or hello that is refused: counted against the address, and an address that keeps failing is not listened to for a while (a session is two numbers of
    // four digits: nobody is given the tries to guess one)
    void Fail(Client& c, const std::string& why)
    {
        Say("a connection from " + c.address + " is refused: " + why);
        Failures& f = failures[c.address];
        const int64_t now = NowMs();
        if (now - f.since > settings.refuseMs)
        {
            f = {0, now};
        }
        if (++f.count >= settings.failuresAllowed)
        {
            pump.Refuse(c.address, settings.refuseMs);
            failures.erase(c.address);
            Say("the address " + c.address + " was refused too often: its connections are closed for a while");
        }
        c.alive = false;
        pump.Close(c.id);
    }

    static Bytes NewToken()
    {
        std::random_device random;   // (the system's own source: /dev/urandom, BCryptGenRandom)
        Bytes token(TokenBytes);
        for (size_t i = 0; i < token.size(); i += 4)
        {
            const uint32_t word = random();
            for (size_t b = 0; b < 4; b++)
            {
                token[i + b] = static_cast<uint8_t>(word >> (8 * b));
            }
        }
        return token;
    }

    // The game's own login. A session another address holds is refused. The same session from the same address again is its player come back after a drop: the
    // connection he had (dead, though nothing has said so yet) is closed in his favour
    void Login(Client& c, const Frame& f)
    {
        if (c.loggedIn || c.control)
        {
            return;
        }
        std::string session;
        if (f.payload.size() >= 12)
        {
            session = DecodeSession(f.payload.data() + 2, f.id);
            const auto found = known.find(session);
            const bool held = found != known.end() && (Connected(session, &c) || found->second.game != 0);
            if (held && found->second.address != c.address)
            {
                Fail(c, "its session belongs to a player at another address");
                return;
            }
            std::vector<std::shared_ptr<Client>> before;
            for (const auto& other : clients)
            {
                if (other.get() != &c && other->alive && other->loggedIn && other->session == session)
                {
                    before.push_back(other);
                }
            }
            for (const auto& old : before)
            {
                Say("player " + old->handle + " logs in again: the connection he had is closed");
                Remove(*old);
                pump.Close(old->id);
            }
            if (found != known.end() && !held)
            {
                known.erase(found);   // (left from a player who has gone)
                customRulesOf.erase(session);
            }
            known[session].address = c.address;
        }
        c.session = session;
        c.loggedIn = true;
        c.ours = !session.empty() && HasControl(session);
        pump.Admit(c.id);
        failures.erase(c.address);
        Frame q;
        q.who = FromServer;
        q.kind = Query;
        q.cmd = Cmd::CheckVersion;
        q.id = static_cast<uint16_t>(++nextId);
        Send(c, q);
    }

    // A control connection's hello (lobby_server.h's HelloPayload): it speaks for its session from now on
    void Hello(Client& c, const Frame& f)
    {
        // (a hello that is refused is answered as an error first, so a game of ours knows not to ask again)
        const auto Fail = [&](Client& who, const char* why) {
            Reply(who, f, {0}, true);
            this->Fail(who, why);
        };
        const bool withToken = f.payload.size() == SessionDigits + 1 + TokenBytes;
        if (f.payload.size() != SessionDigits && !withToken)
        {
            Fail(c, "its hello is no hello");
            return;
        }
        const std::string session(f.payload.begin(), f.payload.begin() + SessionDigits);
        if (session.find_first_not_of("0123456789") != std::string::npos)
        {
            Fail(c, "its hello names no session");
            return;
        }
        const Bytes shown = withToken ? Bytes(f.payload.begin() + SessionDigits + 1, f.payload.end()) : Bytes();
        auto found = known.find(session);
        const bool held = found != known.end() && (Connected(session, &c) || found->second.game != 0);
        if (held && found->second.address != c.address)
        {
            Fail(c, "its session belongs to a player at another address");
            return;
        }
        if (held && !found->second.token.empty() && shown != found->second.token)
        {
            Fail(c, "it does not have its session's secret");
            return;
        }
        if (found != known.end() && !held)
        {
            known.erase(found);   // (left from a player who has gone: nothing of his is passed on)
            customRulesOf.erase(session);
        }
        Known& k = known[session];
        k.address = c.address;
        if (k.token.empty())
        {
            k.token = NewToken();
        }
        k.proof = withToken && (f.payload[SessionDigits] & HelloWillProve) != 0;
        for (const auto& other : clients)
        {
            if (other.get() == &c || !other->alive || other->session != session)
            {
                continue;
            }
            if (other->control)
            {
                other->alive = false;   // the control connection it had before (a drop): this one takes its place
                pump.Close(other->id);
            }
            else if (other->loggedIn)
            {
                other->ours = true;
            }
        }
        c.control = true;
        c.session = session;
        pump.Admit(c.id);
        failures.erase(c.address);
        Say("a control connection says hello for session " + session);
        Bytes answer = {1};
        PutBytes(answer, k.token);
        Reply(c, f, answer);
    }

    // ---- the games' queries ----

    Bytes Rankings(const Frame& f)
    {
        Bytes p;
        Put16(p, f.payload.size() >= 2 ? Get16(f.payload, 0) : 0);
        Put32(p, 0);
        Put32(p, 0);
        Put8(p, 0);
        for (int n = 0; n < 7; n++)
        {
            Put32(p, 0);
        }
        for (int row = 0; row < 6; row++)
        {
            Put8(p, 0);
            Put8(p, 0);
            Put16(p, 6);
            p.insert(p.end(), 6, ' ');
            Put16(p, 16);
            p.insert(p.end(), 16, ' ');
        }
        return p;
    }

    // The start-up data the games ask for in pieces (0x6881 says how many pieces and how long each is, 0x6882 hands out a part of one). File 2 gets three: the
    // area records twice (the same, as the original server sent them) and a short empty one. File 1 gets one, whose contents are NOT known (see below).
    //
    // An area record is 0x3C bytes, ten of them and five bytes after them (the game reads the table a record to a class: its area number, from 1). What the game's own
    // code was seen to read (netwk's list of characters, build_character_choices, and of scenarios, 0x5AC450): byte 3 is the mask of characters the area allows (every one),
    // the word at 0x14 the scenarios the area allows a player whose records say he can play them, the word at 0x18 those it allows every player. The other bytes of a
    // record (4 to 0x13 all ones, the rest zero) and the five at the end (00 06 1F 01 00) are what the original server's table has and nothing seen here reads them:
    // UNVERIFIED, left as they were.
    Bytes AreaRecords() const
    {
        constexpr size_t Records = 10, RecordBytes = 0x3C;
        Bytes table(Records * RecordBytes, 0);
        for (size_t i = 0; i < Records; i++)
        {
            const size_t at = i * RecordBytes;
            std::fill(table.begin() + static_cast<long>(at) + 3, table.begin() + static_cast<long>(at) + 0x14, 0xFF);
            const uint32_t scenarios = i < areas.size() ? areas[i].scenarios : 0x7FF;
            const uint32_t everybody = i < areas.size() && areas[i].open ? scenarios : 0;
            for (int byte = 0; byte < 4; byte++)
            {
                table[at + 0x14 + static_cast<size_t>(byte)] = static_cast<uint8_t>(scenarios >> (8 * byte));
                table[at + 0x18 + static_cast<size_t>(byte)] = static_cast<uint8_t>(everybody >> (8 * byte));
            }
        }
        const Bytes tail = {0x00, 0x06, 0x1F, 0x01, 0x00};
        table.insert(table.end(), tail.begin(), tail.end());
        return table;
    }

    // The start-up pieces: File 2's three, or File 1's one. File 1's is 0x125D bytes of the scenarios' table: from the shape of the original server's table (read, not
    // copied), five records of 0x48 bytes (a number, two flags, the scenario's name in 0x20 bytes of Shift-JIS and ASCII, small numbers), then the disc product codes the
    // lobby accepts ("SLPM-65428"...), the disc titles, and the scenarios' descriptions as the games' markup. What is sent here is NOT that: it is filled with ones, a record of
    // three zeros every 0x40, and the five bytes AreaRecords ends with. NOTHING of it has been seen read by the game: which of the table's fields File 1's Scenario and
    // Rooms screens use, and so what these ones do to them, is not known (to be read off File 1's screens, which need a character with main data to reach)
    std::vector<Bytes> StartUpPieces() const
    {
        if (!settings.file1)
        {
            return {AreaRecords(), Bytes(4, 0), AreaRecords()};
        }
        Bytes piece(0x125D, 0xFF);
        for (size_t at = 0; at + 3 < piece.size(); at += 0x40)
        {
            piece[at] = piece[at + 1] = piece[at + 2] = 0;
        }
        const Bytes tail = {0x00, 0x06, 0x1F, 0x01, 0x00};
        std::copy(tail.begin(), tail.end(), piece.end() - 5);
        return {piece};
    }

    Bytes StartUpSizes() const
    {
        const std::vector<Bytes> pieces = StartUpPieces();
        Bytes p;
        Put8(p, static_cast<unsigned>(pieces.size()));
        for (const Bytes& piece : pieces)
        {
            Put32(p, static_cast<unsigned>(piece.size()));
        }
        return p;
    }

    Bytes StartUpPart(const Frame& f) const
    {
        const std::vector<Bytes> pieces = StartUpPieces();
        const unsigned index = f.payload.empty() ? 0 : std::min<unsigned>(f.payload[0], static_cast<unsigned>(pieces.size()) - 1);
        const Bytes& piece = pieces[index];
        unsigned offset = 0, want = 0;
        if (f.payload.size() >= 9)
        {
            offset = (f.payload[1] << 24) | (f.payload[2] << 16) | (f.payload[3] << 8) | f.payload[4];
            want = (f.payload[5] << 24) | (f.payload[6] << 16) | (f.payload[7] << 8) | f.payload[8];
        }
        Bytes out;
        Put8(out, index);
        Put32(out, offset);
        offset = std::min<unsigned>(offset, static_cast<unsigned>(piece.size()));
        want = std::min<unsigned>(want, static_cast<unsigned>(piece.size()) - offset);
        Put32(out, want);
        // The bytes are a blob of the games' messages: a 16-bit length, then the bytes (the game copies what the length says; without it a game reads the first two
        // bytes as an empty blob and keeps none of the table)
        Put16(out, want);
        out.insert(out.end(), piece.begin() + offset, piece.begin() + offset + want);
        return out;
    }

    Bytes MemberStats(int area, int room, int slot)
    {
        Bytes p;
        Put16(p, static_cast<unsigned>(slot));
        Put8(p, 3);
        Put8(p, static_cast<unsigned>(CountInSlot(area, room, slot)));
        for (const auto& c : clients)
        {
            if (c->loggedIn && c->area == area && c->room == room && c->slot == slot)
            {
                PutBytes(p, HandlePair(*c));
                Put16(p, static_cast<unsigned>(c->stats.size()));
                PutBytes(p, c->stats);
            }
        }
        return p;
    }

    Bytes GameDifficultyPayload(const Slot& s)
    {
        Bytes p(settings.file1 ? 18 : 34, 0);
        p[1] = settings.file1 ? 0x10 : 0x20;
        p[2] = 0x01;
        p[3] = static_cast<uint8_t>(RuleByName(s, "difficulty level"));
        if (settings.file1)
        {
            return p;
        }
        p[4] = static_cast<uint8_t>(RuleByName(s, "friendly fire"));
        p[7] = static_cast<uint8_t>(RuleByName(s, "nightmare"));
        p[8] = static_cast<uint8_t>(RuleByName(s, "infinity"));
        return p;
    }

    // The 0x6002 queries that wait (see Settings::startHoldMs) are answered when every game of the match still in its slot has asked, or the first has waited long enough: each game
    // dials the game server as soon as it is answered, so they dial within moments of each other whatever their own countdowns did
    void AnswerHeldLeaves(int game)
    {
        bool everyone = true, tooLong = false;
        for (const auto& c : clients)
        {
            if (c->loggedIn && c->game == game && c->slot != 0)
            {
                everyone = everyone && c->heldLeave != nullptr;
                tooLong = tooLong || (c->heldLeave != nullptr && NowMs() - c->heldSince >= settings.startHoldMs);
            }
        }
        if (!everyone && !tooLong)
        {
            return;
        }
        for (const auto& c : clients)
        {
            if (c->loggedIn && c->game == game && c->heldLeave != nullptr)
            {
                Say("player " + c->handle + " lets go of slot " + std::to_string(c->slot) + " (0x6002)" + (everyone ? "" : ", the others of his game were too slow"));
                DetachFromSlot(*c);
                Reply(*c, *c->heldLeave, {});
                c->heldLeave.reset();
            }
        }
    }

    void StartGame(Client& c)
    {
        if (c.slot == 0)
        {
            return;
        }
        Slot& s = SlotAt(c.area, c.room, c.slot);
        if (s.game == 0)
        {
            s.game = nextGame++;
            for (const auto& other : clients)
            {
                if (other->loggedIn && other->area == c.area && other->room == c.room && other->slot == c.slot)
                {
                    other->game = s.game;
                    Known& k = known[other->session];
                    k.game = s.game;
                    k.gameAt = NowMs();
                    k.dialled = false;
                    readySessions.erase(other->session);
                }
            }
        }
        s.status = SlotFull;
        ToSlotAndRoom(c.area, c.room, c.slot, Cmd::SlotStatus, SlotStatusPayload(c.area, c.room, c.slot));
        ToSlot(c.area, c.room, c.slot, Cmd::GetReady, {});
        PushPlayRules(c.area, c.room, c.slot);
        PushMarks(c.area, c.room, c.slot);
    }

    void Chat(Client& c, const Frame& f)
    {
        int used = 0;
        const std::string text = Cut(Unpack(f.payload, 0, f.id, used), MaxChat);
        if (used < 0 || !c.loggedIn)
        {
            return;
        }
        Bytes p = HandlePair(c);
        PutText16(p, text);
        Put8(p, 0);
        Put32(p, 0x000000FF);
        if (c.slot > 0)
        {
            ToSlot(c.area, c.room, c.slot, Cmd::ChatOut, p);
        }
        else if (c.area != 0 && c.area != AfterGameArea)
        {
            ToArea(c.area, Cmd::ChatOut, p);
        }
    }

    // A game's control connection: it says hello with its session (which makes the game's own connection one of ours) and, for a host, publishes his custom settings
    void ControlFrame(Client& c, const Frame& f)
    {
        if (f.cmd == Cmd::Hello)
        {
            Hello(c, f);
            return;
        }
        if (f.cmd == Cmd::PublishRules)
        {
            if (f.payload.size() <= MaxCustomRules)
            {
                customRulesOf[c.session] = f.payload;
            }
        }
        else
        {
            if (!f.payload.empty() && f.payload[0] != 0)
            {
                readySessions.insert(c.session);
            }
            else
            {
                readySessions.erase(c.session);
            }
            for (const auto& member : clients)
            {
                if (member->loggedIn && member->session == c.session && member->slot != 0)
                {
                    PushMarks(member->area, member->room, member->slot);
                }
            }
        }
        Reply(c, f, {1});
    }

    // Who is in a slot and who has marked himself ready, told to the control connection of each of them
    void PushMarks(int area, int room, int slot)
    {
        if (slot == 0)
        {
            return;
        }
        Bytes p;
        Put8(p, static_cast<unsigned>(CountInSlot(area, room, slot)));
        for (const auto& member : clients)
        {
            if (member->loggedIn && member->area == area && member->room == room && member->slot == slot)
            {
                const std::string name(member->nickname.begin(), member->nickname.begin() + static_cast<long>(std::min<size_t>(member->nickname.size(), 12)));
                Put8(p, static_cast<unsigned>(member->player));
                Put8(p, readySessions.count(member->session) != 0 ? 1 : 0);
                Put8(p, static_cast<unsigned>(name.size()));
                p.insert(p.end(), name.begin(), name.end());
            }
        }
        for (const auto& member : clients)
        {
            if (!member->loggedIn || member->area != area || member->room != room || member->slot != slot)
            {
                continue;
            }
            for (const auto& control : clients)
            {
                if (control->control && control->session == member->session)
                {
                    Push(*control, Cmd::RoomMarks, p);
                }
            }
        }
    }

    bool HasControl(const std::string& session) const
    {
        for (const auto& other : clients)
        {
            if (other->control && other->alive && other->session == session)
            {
                return true;
            }
        }
        return false;
    }

    // What a game of ours plays by, told to the control connection of each player in the slot as the game starts: the original rules when a PS2 player is in (he cannot
    // be told of ours), the rule set the host chose on the Rule screen, or the host's own custom settings
    void PushPlayRules(int area, int room, int slot)
    {
        if (!settings.extras)
        {
            return;
        }
        const Slot& s = SlotAt(area, room, slot);
        const int set = std::clamp(RuleByName(s, "rule set"), 0, CustomRuleSet);
        std::string hostSession;
        for (const auto& other : clients)
        {
            if (other->loggedIn && other->area == area && other->room == room && other->slot == slot && other->host)
            {
                hostSession = other->session;
            }
        }
        const auto custom = customRulesOf.find(hostSession);
        const bool useCustom = set == CustomRuleSet && custom != customRulesOf.end();
        const uint8_t mode = LegacyIn(area, room, slot) || set == 0 || (set == CustomRuleSet && !useCustom) ? PlayOriginal : useCustom ? PlayCustom : PlayRuleSet;
        Bytes p;
        Put8(p, mode);
        for (const int number : RuleSets[set].numbers)
        {
            Put8(p, static_cast<unsigned>(number));
        }
        Put8(p, RuleByName(s, "ai partners") == 1 && mode != PlayOriginal ? 1 : 0);
        const Bytes snapshot = useCustom ? custom->second : Bytes();
        Put8(p, static_cast<unsigned>(snapshot.size()));
        PutBytes(p, snapshot);
        for (const auto& member : clients)
        {
            if (!member->loggedIn || member->area != area || member->room != room || member->slot != slot)
            {
                continue;
            }
            bool told = false;
            for (const auto& control : clients)
            {
                if (control->control && control->session == member->session)
                {
                    Push(*control, Cmd::PlayRules, p);
                    told = true;
                }
            }
            Say(std::string("rules for player ") + member->handle + ": mode " + std::to_string(mode) + (told ? ", told through his control connection" : ", he has no control connection (a PS2 game, or an old one)"));
        }
    }

    // The server's pulse, about ten times a second: File 1's own game start, the held 0x6002s, the heartbeat every half minute (as the original server told its
    // clients), and what is forgotten
    void Tick()
    {
        const int64_t now = NowMs();
        if (settings.file1)
        {
            // File 1's East Town starts a game by itself when its wait ends
            for (const auto& c : clients)
            {
                if (c->loggedIn && c->area == 1 && c->slot != 0 && c->host && c->game == 0)
                {
                    const Slot& slot = SlotAt(c->area, c->room, c->slot);
                    if (slot.status == SlotOpen && slot.deadline != 0 && now >= slot.deadline)
                    {
                        StartGame(*c);
                    }
                }
            }
        }
        std::set<int> games;
        for (const auto& c : clients)
        {
            if (c->loggedIn && c->heldLeave != nullptr)
            {
                games.insert(c->game);
            }
        }
        for (const int game : games)
        {
            AnswerHeldLeaves(game);
        }
        if (now - lastBeat >= 30000)
        {
            lastBeat = now;
            for (const auto& c : clients)
            {
                if (c->loggedIn)
                {
                    Push(*c, Cmd::Heartbeat, {0x00, 0x02, 0x00, 0x01, 0x03, 0xE7, 0x00, 0x01});
                }
            }
        }
        if (now - lastPrune >= 5000)
        {
            lastPrune = now;
            // A game whose players never dialled the game server (or whose relay never said it was over: half a day) is forgotten once its players have left
            constexpr int64_t LongestMatchMs = 12 * 60 * 60 * 1000LL;
            std::vector<std::string> over;
            for (const auto& entry : known)
            {
                const Known& k = entry.second;
                if (k.game != 0 && !Connected(entry.first) && now - k.gameAt > (k.dialled ? LongestMatchMs : settings.gameDialMs))
                {
                    over.push_back(entry.first);
                }
            }
            for (const std::string& session : over)
            {
                known[session].game = 0;
                ForgetIfIdle(session);
            }
            for (auto it = failures.begin(); it != failures.end();)
            {
                it = now - it->second.since > settings.refuseMs ? failures.erase(it) : std::next(it);
            }
        }
    }

    // The client's answer to the server's first query: the login, then its handle choice and the rest of the start-up
    void Handle(Client& c, const Frame& f)
    {
        if (f.who != FromClient)
        {
            return;
        }
        if (f.kind == Query && !c.loggedIn && (f.cmd == Cmd::Hello || (c.control && (f.cmd == Cmd::PublishRules || f.cmd == Cmd::ReadyMark))))
        {
            ControlFrame(c, f);
            return;
        }
        if (f.kind == Tell)
        {
            switch (f.cmd)
            {
            case Cmd::Login:
                Login(c, f);
                break;
            case Cmd::CheckVersion:
            {
                if (!c.loggedIn)
                {
                    break;
                }
                // The ID and handle pairs this player may use: one new, which the game asks to be given a name
                Bytes p;
                Put8(p, 1);
                Put16(p, 6);
                char handle[8];
                // (every player has an ID of his own: the games take a notice of a player who has the ID of one in the room for that one, so a second player was never "in")
                std::snprintf(handle, sizeof handle, "OO%04d", nextHandle++ % 10000);
                c.handle = handle;
                p.insert(p.end(), c.handle.begin(), c.handle.end());
                Put16(p, 6);
                const std::string name = "Player";
                p.insert(p.end(), name.begin(), name.end());
                Put16(p, 0);
                Push(c, Cmd::IdHandlePairs, p);
                break;
            }
            default:
                break; // connection checks and post-game answers need nothing
            }
            return;
        }
        if (f.kind == Broadcast)
        {
            if (!c.loggedIn)
            {
                return;
            }
            if (f.cmd == Cmd::StartGame)
            {
                StartGame(c);
            }
            else if (f.cmd == Cmd::ChatIn)
            {
                Chat(c, f);
            }
            return;
        }
        if (f.kind != Query || !c.loggedIn)
        {
            return;
        }
        auto number = [&]() { return f.payload.size() >= 2 ? static_cast<int>(Get16(f.payload, 0)) : 0; };
        auto byteAt = [&](size_t at) { return at < f.payload.size() ? static_cast<int>(f.payload[at]) : 0; };
        const int area = c.area, room = c.room, slot = c.slot;
        switch (f.cmd)
        {
        case HelloCommand: c.ours = true; Reply(c, f, {1}); break;
        case Cmd::Timeouts: Reply(c, f, {0x00, 0x09, 0x01, 0x2C, 0x00, 0x00, 0x02, 0x58}); break;
        case Cmd::Timeouts2: Reply(c, f, {0x00, 0x00, 0x03, 0x84, 0x00, 0x00, 0x07, 0x08, 0x00, 0x00}); break;
        case Cmd::CheckRandom:
        {
            int used = 0;
            std::string text = Unpack(f.payload, 0, f.id, used);
            Reply(c, f, {0x00, 0x01, static_cast<uint8_t>(text.empty() ? '0' : text[0])});
            break;
        }
        case Cmd::SelectHandle:
        {
            int used = 0;
            const std::string chosen = Unpack(f.payload, 0, f.id, used);
            int used2 = 0;
            const std::string nick = used >= 0 ? Unpack(f.payload, static_cast<size_t>(used), f.id, used2) : std::string();
            if (used >= 0 && chosen.size() == 6)
            {
                // A handle is six printable characters nobody else here has (the games take a notice about a handle for the player they know by it)
                bool free = chosen != "******" && std::all_of(chosen.begin(), chosen.end(), [](char ch) { return ch > 0x20 && ch < 0x7F; });
                for (const auto& other : clients)
                {
                    free = free && (other.get() == &c || !other->loggedIn || other->handle != chosen);
                }
                c.handle = free ? chosen : c.handle;
                const std::string kept = Cut(nick, MaxNickname);
                c.nickname.assign(kept.begin(), kept.end());
            }
            Bytes p;
            Put16(p, 6);
            p.insert(p.end(), c.handle.begin(), c.handle.end());
            Reply(c, f, p);
            Push(c, Cmd::EndOfLogin, {});
            break;
        }
        case Cmd::MessageOfTheDay:
        {
            Bytes p;
            Put8(p, settings.motd.empty() ? 0u : 1u);
            PutText16(p, settings.motd);
            Reply(c, f, p);
            break;
        }
        case Cmd::CharacterStats:
        {
            if (f.payload.size() >= 4 + 0xD0)
            {
                c.stats.assign(f.payload.begin() + 4, f.payload.begin() + 4 + 0xD0);
                Scramble(c.stats.data(), c.stats.size(), f.id);
                if (settings.log)
                {
                    std::string text = "a player's character record:";
                    char byte[8];
                    for (size_t i = 0; i < c.stats.size(); i++)
                    {
                        std::snprintf(byte, sizeof byte, "%s%02x", i % 16 == 0 ? "\n  " : " ", c.stats[i]);
                        text += byte;
                    }
                    settings.log(text);
                }
            }
            Reply(c, f, {});
            break;
        }
        case Cmd::Unknown6881:
            Reply(c, f, StartUpSizes());
            break;
        case Cmd::Unknown6882: Reply(c, f, StartUpPart(f)); break;
        case Cmd::Rankings: Reply(c, f, Rankings(f)); break;
        case Cmd::Unknown6181: Reply(c, f, {}); break;
        case Cmd::AreaCount: Reply(c, f, {0, static_cast<uint8_t>(areas.size())}); break;
        case Cmd::AreaPlayers: Reply(c, f, AreaPlayersPayload(number())); break;
        case Cmd::AreaStatus:
        {
            const int n = number();
            Bytes p;
            Put16(p, static_cast<unsigned>(n));
            Put8(p, n >= 1 && n <= static_cast<int>(areas.size()) && areas[static_cast<size_t>(n - 1)].active ? AreaOpen : AreaClosed);
            Reply(c, f, p);
            break;
        }
        case Cmd::AreaName:
        case Cmd::AreaDescription:
        {
            const int n = number();
            std::string text;
            if (n >= 1 && n <= static_cast<int>(areas.size()))
            {
                text = f.cmd == Cmd::AreaName ? areas[static_cast<size_t>(n - 1)].name : areas[static_cast<size_t>(n - 1)].description;
            }
            Reply(c, f, TextPayload(static_cast<unsigned>(n), text));
            break;
        }
        case Cmd::AreaSelect:
        {
            if (number() < 1 || number() > static_cast<int>(areas.size()))
            {
                Refuse(c, f, "not possible");
                break;
            }
            c.area = number();
            Bytes p;
            Put16(p, static_cast<unsigned>(c.area));
            Reply(c, f, p);
            TellAreaCounts(c.area);
            break;
        }
        case Cmd::AreaExit:
        {
            const int left = c.area;
            c.area = 0;
            Reply(c, f, {});
            TellAreaCounts(left);
            break;
        }
        case Cmd::RoomCount: Reply(c, f, {0, static_cast<uint8_t>(roomsPerArea)}); break;
        case Cmd::RoomPlayers: Reply(c, f, RoomPlayersPayload(area, number())); break;
        case Cmd::Unknown6308:
            Reply(c, f, settings.file1 ? Bytes{f.payload.size() > 0 ? f.payload[0] : uint8_t(0), f.payload.size() > 1 ? f.payload[1] : uint8_t(1), 0x00, 0x02, 0x81, 0x40} : RoomPlayersPayload(area, number()));
            break;
        case Cmd::RoomStatus:
        {
            const int n = number();
            Bytes p;
            Put16(p, static_cast<unsigned>(n));
            Put8(p, n == 1 || settings.file1 ? AreaOpen : AreaClosed);
            Reply(c, f, p);
            break;
        }
        case Cmd::RoomName:
        {
            const int n = number();
            Reply(c, f, TextPayload(static_cast<unsigned>(n), n == 1 && !settings.file1 ? "free" : "R" + std::to_string(settings.file1 ? n : n - 1)));
            break;
        }
        case Cmd::RoomEnter:
        {
            if (!ValidRoom(c.area, number()))
            {
                Refuse(c, f, "not possible");
                break;
            }
            c.room = number();
            Bytes p;
            Put16(p, static_cast<unsigned>(c.room));
            Reply(c, f, p);
            TellRoomCount(c.area, c.room);
            break;
        }
        case Cmd::SlotLeaveList:
        {
            const int left = c.room;
            c.room = 0;
            Reply(c, f, {});
            TellRoomCount(area, left);
            break;
        }
        case Cmd::SlotCount: Reply(c, f, {0, SlotsPerRoom}); break;
        case Cmd::SlotStatus:
        {
            Reply(c, f, SlotStatusPayload(area, room, number()));
            break;
        }
        case Cmd::SlotPlayers: Reply(c, f, SlotPlayersPayload(area, room, number())); break;
        case Cmd::SlotTitle: Reply(c, f, SlotTitlePayload(area, room, number())); break;
        case Cmd::SlotAttributes: Reply(c, f, SlotAttributesPayload(area, room, number())); break;
        case Cmd::SlotPassword: Reply(c, f, SlotPasswordPayload(area, room, number())); break;
        case Cmd::SlotScenario: Reply(c, f, SlotScenarioPayload(area, room, number())); break;
        case Cmd::RuleCount: Reply(c, f, {static_cast<uint8_t>(SlotAt(area, room, number()).rules.size())}); break;
        case Cmd::RuleChoiceCount:
        {
            const Slot& s = SlotAt(area, room, number());
            const size_t rule = static_cast<size_t>(byteAt(2));
            Reply(c, f, {static_cast<uint8_t>(rule), static_cast<uint8_t>(rule < s.rules.size() ? s.rules[rule].choices.size() : 0)});
            break;
        }
        case Cmd::Unknown6601:
        case Cmd::Unknown6602:
        {
            Bytes p;
            Put8(p, 1);
            Put16(p, static_cast<unsigned>(number()));
            Reply(c, f, p);
            break;
        }
        case Cmd::RuleName:
        {
            const Slot& s = SlotAt(area, room, number());
            const size_t rule = static_cast<size_t>(byteAt(2));
            Bytes p;
            Put8(p, static_cast<unsigned>(rule));
            PutText16(p, rule < s.rules.size() ? s.rules[rule].name : std::string());
            Reply(c, f, p);
            break;
        }
        case Cmd::RuleValue:
        {
            const Slot& s = SlotAt(area, room, number());
            const size_t rule = static_cast<size_t>(byteAt(2));
            Reply(c, f, {static_cast<uint8_t>(rule), static_cast<uint8_t>(rule < s.rules.size() ? s.rules[rule].value : 0)});
            break;
        }
        case Cmd::RuleAttributes:
        {
            const size_t rule = static_cast<size_t>(byteAt(2));
            Reply(c, f, {static_cast<uint8_t>(rule), static_cast<uint8_t>(Changeable(area, room, number(), rule) ? 1 : 0)});
            break;
        }
        case Cmd::ChoiceName:
        {
            const Slot& s = SlotAt(area, room, number());
            const size_t rule = static_cast<size_t>(byteAt(2)), choice = static_cast<size_t>(byteAt(3));
            Bytes p;
            Put8(p, static_cast<unsigned>(rule));
            Put8(p, static_cast<unsigned>(choice));
            PutText16(p, rule < s.rules.size() && choice < s.rules[rule].choices.size() ? s.rules[rule].choices[choice] : std::string());
            Reply(c, f, p);
            break;
        }
        case Cmd::ChoiceAttributes: Reply(c, f, {static_cast<uint8_t>(byteAt(2)), static_cast<uint8_t>(byteAt(3)), 0}); break;
        case Cmd::PlayerStats: Reply(c, f, MemberStats(area, room, number())); break;
        case Cmd::SlotCreate:
        {
            // A game is made in a slot that exists and that nobody has: a slot another player is making, has open or is playing in is his
            const int n = number();
            const bool again = c.slot == n && c.host;   // (asked twice: answered as the first time)
            if (!ValidPlace(area, room, n) || (!again && (SlotAt(area, room, n).status != SlotFree || CountInSlot(area, room, n) != 0)))
            {
                Refuse(c, f, "slot is in use");
                break;
            }
            if (c.slot != 0 && !again)
            {
                LeaveSlot(c, "he makes another game");
            }
            c.slot = n;
            c.host = true;
            c.player = 1;
            SlotAt(area, room, n).status = SlotBeingMade;
            TellSlot(area, room, n);
            Bytes p;
            Put16(p, static_cast<unsigned>(n));
            Reply(c, f, p);
            break;
        }
        case Cmd::SelectScenario:
        {
            // The scenario and type go on to every joiner's game, which looks its tables up by them: only numbers the games have are kept (a number they have not
            // leaves the slot as it was, and the answer says what the slot has)
            int type = byteAt(1), scenario = byteAt(3);
            if (slot != 0)
            {
                Slot& s = SlotAt(area, room, slot);
                if (scenario <= (settings.file1 ? MaxScenarioFile1 : MaxScenarioFile2) && KnownType(type))
                {
                    s.type = type;
                    s.scenario = scenario;
                }
                else
                {
                    Say("player " + c.handle + " asked for scenario " + std::to_string(scenario) + " of type " + std::to_string(type) + ", which no game has: not taken");
                    type = s.type;
                    scenario = s.scenario;
                }
                s.deadline = NowMs() + WaitMs(s);
            }
            Bytes p;
            Put16(p, static_cast<unsigned>(slot));
            Put16(p, static_cast<unsigned>(type));
            Put16(p, static_cast<unsigned>(scenario));
            Reply(c, f, p);
            break;
        }
        case Cmd::SlotName:
        {
            int used = 0;
            const std::string title = Cut(Unpack(f.payload, 0, f.id, used), MaxTitle);
            if (slot != 0 && used >= 0)
            {
                SlotAt(area, room, slot).title = title;
                ToSlotAndRoom(area, room, slot, Cmd::SlotTitle, SlotTitlePayload(area, room, slot));
            }
            Reply(c, f, {});
            break;
        }
        case Cmd::SetRule:
        {
            if (slot != 0)
            {
                Slot& s = SlotAt(area, room, slot);
                const size_t rule = static_cast<size_t>(byteAt(0));
                if (Changeable(area, room, slot, rule) && byteAt(1) < static_cast<int>(s.rules[rule].choices.size()))
                {
                    s.rules[rule].value = byteAt(1);
                }
            }
            Reply(c, f, {1});
            break;
        }
        case Cmd::SlotSetPassword:
        {
            int used = 0;
            const std::string password = Cut(Unpack(f.payload, 0, f.id, used), MaxPassword);
            if (slot != 0 && used >= 0)
            {
                Slot& s = SlotAt(area, room, slot);
                s.password = password;
                s.hasPassword = !password.empty();
            }
            Reply(c, f, {});
            break;
        }
        case Cmd::Unknown660C: Reply(c, f, {}); break;
        case Cmd::SlotTimer:
        {
            const int n = number();
            const int64_t left = std::max<int64_t>(0, (SlotAt(area, room, n).deadline - NowMs()) / 1000);
            Bytes p;
            Put16(p, static_cast<unsigned>(n));
            Put16(p, static_cast<unsigned>(std::min<int64_t>(left, 0xFFFF)));
            Reply(c, f, p);
            if (left == 0 && SlotAt(area, room, n).deadline != 0 && c.slot == n && c.host)
            {
                StartGame(c);
            }
            break;
        }
        case Cmd::Unknown6412:
        {
            Bytes p;
            Put16(p, static_cast<unsigned>(number()));
            Put32(p, 0);
            Reply(c, f, p);
            break;
        }
        case Cmd::Unknown6504:
        {
            if (slot != 0)
            {
                if (c.host)
                {
                    Slot& s = SlotAt(area, room, slot);
                    s.status = SlotOpen;
                    s.deadline = NowMs() + WaitMs(s);
                }
                TellSlot(area, room, slot);
                ToRoom(area, room, Cmd::SlotPassword, SlotPasswordPayload(area, room, slot));
                ToSlotAndRoom(area, room, slot, Cmd::SlotScenario, SlotScenarioPayload(area, room, slot));
                ToSlot(area, room, slot, Cmd::PlayerReady, {0, static_cast<uint8_t>(c.player), 0, 0});
            }
            Reply(c, f, {static_cast<uint8_t>(byteAt(0))});
            break;
        }
        case Cmd::SlotCancel:
        {
            LeaveSlot(c, "he asked to (0x6501)");
            Reply(c, f, {});
            break;
        }
        case Cmd::SlotJoin:
        {
            const int n = number();
            if (!ValidPlace(area, room, n) || c.slot == n)
            {
                Refuse(c, f, "not possible");
                break;
            }
            if (SlotAt(area, room, n).status == SlotFull)
            {
                Refuse(c, f, "game is full");
                break;
            }
            if (SlotAt(area, room, n).status != SlotOpen)
            {
                Refuse(c, f, "not possible");
                break;
            }
            int used = 0;
            const std::string given = f.payload.size() >= 6 ? Unpack(f.payload, 2, f.id, used) : std::string();
            if (SlotAt(area, room, n).hasPassword && given != SlotAt(area, room, n).password)
            {
                Refuse(c, f, "wrong password");
                break;
            }
            if (c.slot != 0)
            {
                LeaveSlot(c, "he joins another game");   // (a player is in one slot: the one he was in is told he left)
            }
            Slot& s = SlotAt(area, room, n);
            int taken[8] = {};
            for (const auto& other : clients)
            {
                if (other->loggedIn && other->area == area && other->room == room && other->slot == n && other->player < 8)
                {
                    taken[other->player] = 1;
                }
            }
            int player = 1;
            while (player < 8 && taken[player])
            {
                player++;
            }
            c.player = player;
            c.slot = n;
            Say(std::string("player ") + c.handle + " joins slot " + std::to_string(n) + " as player " + std::to_string(player));
            Bytes p;
            Put16(p, static_cast<unsigned>(n));
            Reply(c, f, p);
            if (CountInSlot(area, room, n) >= MaxPlayers(s))
            {
                s.status = SlotFull;
            }
            TellSlot(area, room, n);
            Bytes who = HandlePair(c);
            Put16(who, static_cast<unsigned>(c.stats.size()));
            PutBytes(who, c.stats);
            ToSlot(area, room, n, Cmd::PlayerJoined, who);
            break;
        }
        case Cmd::PlayerCount: Reply(c, f, {static_cast<uint8_t>(CountInSlot(area, room, slot))}); break;
        case Cmd::PlayerNumber: Reply(c, f, {static_cast<uint8_t>(c.player)}); break;
        case Cmd::PlayerStat:
        {
            const int wanted = byteAt(0);
            const Client* who = nullptr;
            for (const auto& other : clients)
            {
                if (other->loggedIn && other->area == area && other->room == room && other->slot == slot && other->player == wanted)
                {
                    who = other.get();
                }
            }
            Bytes p;
            if (who == nullptr)
            {
                p = {static_cast<uint8_t>(wanted), 0};
            }
            else
            {
                Put8(p, static_cast<unsigned>(wanted));
                Put8(p, 1);
                PutBytes(p, HandlePair(*who));
                Put16(p, static_cast<unsigned>(who->stats.size()));
                PutBytes(p, who->stats);
                Put8(p, 0);
                Put8(p, 0);
                Put8(p, 6);
            }
            Reply(c, f, p);
            break;
        }
        case Cmd::PlayerScore:
        {
            Bytes p;
            Put8(p, static_cast<unsigned>(byteAt(0)));
            Put16(p, static_cast<unsigned>(SlotAt(area, room, slot).scenario));
            for (int n = 0; n < 5; n++)
            {
                Put32(p, 0);
            }
            Reply(c, f, p);
            break;
        }
        case Cmd::GameSession:
        {
            Bytes p;
            Put16(p, 15);
            char digits[20];
            std::snprintf(digits, sizeof digits, "%015d", c.game);
            p.insert(p.end(), digits, digits + 15);
            Put16(p, 0);
            Reply(c, f, p);
            break;
        }
        case Cmd::GameDifficulty: Reply(c, f, GameDifficultyPayload(SlotAt(area, room, slot))); break;
        case Cmd::GameServerInfo:
        {
            Bytes p;
            Put16(p, 4);
            unsigned a = 127, b = 0, d = 0, e = 1;
            std::sscanf(settings.gameHost.c_str(), "%u.%u.%u.%u", &a, &b, &d, &e);
            Put8(p, a);
            Put8(p, b);
            Put8(p, d);
            Put8(p, e);
            Put16(p, 2);
            Put16(p, static_cast<unsigned>(settings.gamePort != 0 ? settings.gamePort : settings.file1 ? 8690 : 8590));
            Put16(p, 0);
            Put16(p, 0x1E00);
            Reply(c, f, p);
            break;
        }
        case Cmd::Unknown6002:
        {
            if (c.game != 0 && c.slot != 0)
            {
                c.heldLeave = std::make_unique<Frame>(f);
                c.heldSince = NowMs();
                AnswerHeldLeaves(c.game);
                break;
            }
            DetachFromSlot(c);
            Reply(c, f, {});
            break;
        }
        case Cmd::EnterAfterGame:
        {
            c.area = AfterGameArea;
            Reply(c, f, {});
            break;
        }
        case Cmd::LeaveAfterGame:
        {
            c.area = 0;
            c.game = 0;
            Reply(c, f, {});
            break;
        }
        case Cmd::AfterGamePlayers:
        {
            int n = 0;
            for (const auto& other : clients)
            {
                n += other->loggedIn && c.game != 0 && other->game == c.game;
            }
            Reply(c, f, {0, static_cast<uint8_t>(n)});
            break;
        }
        case Cmd::GetInformation:
        {
            int used = 0;
            const std::string url = Unpack(f.payload, 0, f.id, used);
            Bytes p;
            PutText16(p, url);
            PutText16(p, "<HTML><BODY>Nothing here</BODY></HTML>");
            Reply(c, f, p);
            break;
        }
        case Cmd::BuddyList:
        case Cmd::CheckBuddy:
        case Cmd::PrivateMessage:
        {
            Bytes p;
            PutText16(p, "<BODY><SIZE=3>not connected<END>");
            Reply(c, f, p, true);
            break;
        }
        case Cmd::EventData:
        {
            // A message from one player's game to another's, through the server (the games use it for their own talk, for instance a host's answer to a player who asks
            // to enter: the joiner's game waits for it): the recipient's handle and the event's bytes, both scrambled by the frame's id. The recipient is told as a
            // broadcast with the sender's handle and the bytes as they are; the sender is told the recipient's handle
            int usedHandle = 0, usedData = 0;
            const std::string recipient = Unpack(f.payload, 0, f.id, usedHandle);
            const std::string data = usedHandle >= 0 ? Unpack(f.payload, static_cast<size_t>(usedHandle), f.id, usedData) : std::string();
            if (usedHandle >= 0 && usedData >= 0 && data.size() <= MaxEventData)
            {
                for (const auto& other : clients)
                {
                    if (other->loggedIn && other->handle == recipient)
                    {
                        Bytes out;
                        Put16(out, 6);
                        out.insert(out.end(), c.handle.begin(), c.handle.end());
                        Put16(out, static_cast<unsigned>(data.size()));
                        out.insert(out.end(), data.begin(), data.end());
                        Push(*other, Cmd::EventDataOut, out);
                    }
                }
            }
            Bytes answer;
            const std::string named = Cut(recipient, 6);
            Put16(answer, static_cast<unsigned>(named.size()));
            answer.insert(answer.end(), named.begin(), named.end());
            Reply(c, f, answer);
            break;
        }
        case Cmd::Logout:
        {
            Reply(c, f, {});
            Remove(c);
            pump.Close(c.id);
            break;
        }
        default:
            Reply(c, f, {}); // a question this server does not know: answered empty, so the screen is not left waiting
            break;
        }
    }
};

int Server::GameForSession(const std::string& session)
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    const auto found = s.known.find(session);
    return found == s.known.end() ? 0 : found->second.game;
}

RelaySeat Server::SeatForSession(const std::string& session)
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    RelaySeat seat;
    const auto found = s.known.find(session);
    if (found != s.known.end() && found->second.game != 0)
    {
        found->second.dialled = true;
        seat.game = found->second.game;
        seat.address = found->second.address;
        seat.token = found->second.token;
        seat.proof = found->second.proof;
    }
    return seat;
}

void Server::ForgetGame(int game)
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    std::vector<std::string> sessions;
    for (auto& entry : s.known)
    {
        if (entry.second.game == game)
        {
            entry.second.game = 0;
            entry.second.dialled = false;
            sessions.push_back(entry.first);
        }
    }
    for (const std::string& session : sessions)
    {
        s.ForgetIfIdle(session);
    }
}

int Server::SessionsKept()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    return static_cast<int>(s.known.size());
}

int Server::SlotsKept()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    return static_cast<int>(s.slots.size());
}

Server::Server() : m_state(std::make_unique<State>()) {}
Server::~Server() { Stop(); }

int Server::Port() const { return m_state->pump.Port(); }

bool Server::Start(int port, bool loopbackOnly, const Settings& settings)
{
    State& s = *m_state;
    if (s.pump.Running())
    {
        return false;
    }
    s.settings = settings;
    s.ConfigureAreas(settings.file1);
    s.lastBeat = s.lastPrune = NowMs();
    Online::PumpLimits limits;
    limits.maxConnections = settings.maxConnections;
    limits.maxPerAddress = settings.maxPerAddress;
    limits.loginMs = settings.loginMs;
    Online::Pump::Handlers handlers;
    handlers.opened = [this](Online::Pump::Id id, const std::string& address) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        auto client = std::make_shared<State::Client>();
        client->id = id;
        client->address = address;
        st.clients.push_back(client);
        // The server speaks first: its login question, with the number the session is scrambled by
        Frame q;
        q.who = FromServer;
        q.kind = Query;
        q.cmd = Cmd::Login;
        q.id = static_cast<uint16_t>(++st.nextId);
        q.payload = {0x28, 0x37};
        st.Send(*client, q);
    };
    handlers.received = [this](Online::Pump::Id id, std::string& unread) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        const auto found = std::find_if(st.clients.begin(), st.clients.end(), [id](const auto& c) { return c->id == id; });
        if (found == st.clients.end())
        {
            return false;
        }
        const std::shared_ptr<State::Client> client = *found;   // (kept: a frame may close other connections, never this list's entry)
        client->pending.insert(client->pending.end(), unread.begin(), unread.end());
        unread.clear();
        Frame f;
        bool bad = false;
        while (client->alive && Take(client->pending, f, bad))
        {
            st.Handle(*client, f);
        }
        return !bad;
    };
    handlers.closed = [this](Online::Pump::Id id, Online::Pump::End why) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        const auto found = std::find_if(st.clients.begin(), st.clients.end(), [id](const auto& c) { return c->id == id; });
        if (found == st.clients.end())
        {
            return;
        }
        const std::shared_ptr<State::Client> client = *found;
        if (client->loggedIn && client->alive)
        {
            st.Say("player " + client->handle + "'s connection ended: " + Online::EndText(why));
        }
        st.Remove(*client);
        st.clients.erase(std::find(st.clients.begin(), st.clients.end(), client));
        st.ForgetIfIdle(client->session);
    };
    handlers.tick = [this] {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        st.Tick();
    };
    return s.pump.Start(port, loopbackOnly, limits, std::move(handlers));
}

void Server::Stop()
{
    State& s = *m_state;
    s.pump.Stop();   // (every connection is closed and told to the handler above; nothing here waits on a peer)
    std::lock_guard<std::mutex> guard(s.lock);
    s.clients.clear();
    s.known.clear();
    s.customRulesOf.clear();
    s.readySessions.clear();
    s.failures.clear();
}

std::vector<SlotView> Server::Slots()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    std::vector<SlotView> out;
    for (const auto& entry : s.slots)
    {
        const State::Slot& slot = entry.second;
        if (slot.status == SlotFree)
        {
            continue;
        }
        SlotView v;
        v.area = entry.first / 10000;
        v.room = entry.first / 100 % 100;
        v.slot = entry.first % 100;
        v.title = slot.title;
        v.status = slot.status;
        v.scenario = slot.scenario;
        v.maxPlayers = State::MaxPlayers(slot);
        v.difficulty = State::RuleByName(slot, "difficulty level");
        for (const auto& c : s.clients)
        {
            if (c->loggedIn && c->area == v.area && c->room == v.room && c->slot == v.slot)
            {
                v.members.push_back(c->handle);
            }
        }
        v.players = static_cast<int>(v.members.size());
        if (s.settings.extras)
        {
            const int set = std::clamp(State::RuleByName(slot, "rule set"), 0, CustomRuleSet);
            v.custom = set != 0;
            std::copy(RuleSets[set].numbers, RuleSets[set].numbers + 4, v.numbers);
            v.aiPartners = State::RuleByName(slot, "ai partners") == 1;
            v.legacyPlayer = s.LegacyIn(v.area, v.room, v.slot);
        }
        out.push_back(v);
    }
    return out;
}

int Server::Clients()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    int n = 0;
    for (const auto& c : s.clients)
    {
        n += c->loggedIn && c->alive;
    }
    return n;
}
}
