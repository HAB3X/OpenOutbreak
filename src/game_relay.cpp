// The game server's relay (game_relay.h)
#include "game_relay.h"

#include "online_pump.h"

#include <chrono>
#include <map>
#include <mutex>
#include <vector>

namespace Lobby
{
namespace
{
int64_t NowMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void Put64(Bytes& out, uint64_t v)
{
    for (int shift = 56; shift >= 0; shift -= 8)
    {
        out.push_back(static_cast<uint8_t>(v >> shift));
    }
}

uint64_t Get64(const Bytes& in, size_t at)
{
    uint64_t v = 0;
    for (size_t i = 0; i < 8; i++)
    {
        v = (v << 8) | in[at + i];
    }
    return v;
}
}

Bytes ProofPayload(const Bytes& token, bool resume, uint64_t received)
{
    Bytes out = token;
    out.resize(TokenBytes);
    out.push_back(resume ? 1 : 0);
    Put64(out, received);
    return out;
}

struct Relay::State
{
    // A connection: a game that has dialled, logged in or not yet
    struct Player
    {
        Online::Pump::Id id = 0;
        std::string address, session;
        int game = 0;
        int number = 0;
        bool loggedIn = false;
        Bytes pending;
        // What its proof said (a game of ours), before its login
        bool proved = false, resume = false;
        Bytes token;
        uint64_t resumeFrom = 0;
    };
    // A player's place in a game, by his session. A game of ours that proved itself keeps its place for a while when its connection drops: what the others send
    // meanwhile is kept (`history`, the last MaxHistory bytes passed to him) and sent when he is back
    struct Seat
    {
        int game = 0;
        int number = 0;
        Online::Pump::Id player = 0;   // 0: away
        bool keeps = false;
        int64_t awaySince = 0;
        std::string history;
        uint64_t passed = 0, received = 0;
    };
    struct Failures
    {
        int count = 0;
        int64_t since = 0;
    };
    static constexpr size_t MaxHistory = 256 * 1024;
    // What the first player of a game sent before anybody else had logged in, per game: it goes to the next player who logs in. A game dials the game server when its own
    // machine gets to it, so the second player can be seconds behind the first and the first's opening messages would be lost to him (the original server drops them too; its players log in
    // together). Only the first player's chunks are kept, and at most MaxHeld bytes of them (the opening is a few dozen bytes).
    static constexpr size_t MaxHeld = 4096;

    SeatOf seatOf;
    Options options;
    Online::Pump pump;
    std::mutex lock;   // everything below; the pump's handlers take it, and nothing is sent while it is held (Pump::Send only queues)
    std::map<Online::Pump::Id, Player> players;
    std::map<std::string, Seat> seats;
    std::map<int, std::vector<std::string>> held;
    std::map<std::string, Failures> failures;
    int nextNumber = 1, nextId = 0;
    Traffic traffic;

    void Say(const std::string& line) const
    {
        if (options.log)
        {
            options.log(line);
        }
    }

    // Bytes for a player's place: to his connection if he has one, and into what is kept for his return
    void Deliver(Seat& seat, const std::string& data)
    {
        seat.passed += data.size();
        if (seat.keeps)
        {
            seat.history += data;
            if (seat.history.size() > MaxHistory)
            {
                seat.history.erase(0, seat.history.size() - MaxHistory);
            }
        }
        if (seat.player != 0 && pump.Send(seat.player, data))
        {
            traffic.passed += data.size();
        }
    }

    // The bytes a player sent, which are not a login, to the others of his game
    void Pass(Player& from, const std::string& data)
    {
        traffic.received += data.size();
        if (options.log && options.logChunks)
        {
            static const char* hex = "0123456789abcdef";
            std::string head;
            for (size_t i = 0; i < data.size() && i < 24; ++i)
            {
                head += hex[static_cast<unsigned char>(data[i]) >> 4];
                head += hex[static_cast<unsigned char>(data[i]) & 15];
                head += ' ';
            }
            options.log("player " + std::to_string(from.number) + " of game " + std::to_string(from.game) + " sends " + std::to_string(data.size()) + " bytes: " + head);
        }
        bool anybody = false;
        for (auto& entry : seats)
        {
            if (entry.second.game == from.game && entry.first != from.session)
            {
                anybody = true;
                Deliver(entry.second, data);
            }
        }
        seats[from.session].received += data.size();
        if (!anybody)
        {
            size_t total = data.size();
            for (const std::string& chunk : held[from.game])
            {
                total += chunk.size();
            }
            if (total <= MaxHeld)
            {
                held[from.game].push_back(data);
            }
        }
    }

    // The opening a late player missed
    void Catch(Player& late, Seat& seat)
    {
        const auto found = held.find(late.game);
        if (found == held.end())
        {
            return;
        }
        for (const std::string& chunk : found->second)
        {
            Deliver(seat, chunk);
            Say("player " + std::to_string(late.number) + " of game " + std::to_string(late.game) + " gets " + std::to_string(chunk.size()) + " bytes sent before he logged in");
        }
        held.erase(found);
    }

    // A login that is refused: said in the log, counted against the address, and an address that keeps failing is not listened to for a while (a session is two
    // numbers of four digits: nobody is given the tries to guess one)
    bool Fail(const Player& p, const char* why)
    {
        Say("player " + std::to_string(p.number) + " is refused: " + why);
        Failures& f = failures[p.address];
        const int64_t now = NowMs();
        if (now - f.since > options.refuseMs)
        {
            f = {0, now};
        }
        if (++f.count >= options.failuresAllowed)
        {
            pump.Refuse(p.address, options.refuseMs);
            failures.erase(p.address);
            Say("the address " + p.address + " failed too many logins: its connections are refused for a while");
        }
        return false;
    }

    bool Login(Player& p, const Frame& f)
    {
        if (f.payload.size() < 10)
        {
            return Fail(p, "its login is too short");
        }
        const std::string session = DecodeSession(f.payload.data(), f.id);
        const RelaySeat known = seatOf ? seatOf(session) : RelaySeat();
        if (known.game <= 0)
        {
            return Fail(p, "its session is in no game");
        }
        if (!known.address.empty() && known.address != p.address)
        {
            return Fail(p, "its session logged into the lobby from another address");
        }
        const bool proved = p.proved && known.token.size() == TokenBytes && p.token == known.token;
        if (known.proof && !proved)
        {
            return Fail(p, "it did not show its session's secret");
        }
        auto found = seats.find(session);
        if (found != seats.end() && found->second.game != known.game)
        {
            seats.erase(found);   // (a place left from an earlier game of this session)
            found = seats.end();
        }
        if (found != seats.end() && (found->second.player != 0 || found->second.keeps) && !proved)
        {
            return Fail(p, "its session is logged in already");
        }
        if (p.resume && !proved)
        {
            return Fail(p, "it did not show its session's secret");
        }
        if (p.resume && (found == seats.end() || !found->second.keeps || p.resumeFrom > found->second.passed || found->second.passed - p.resumeFrom > found->second.history.size()))
        {
            // His place is gone (he was away too long, or more was sent meanwhile than is kept): he is told, and his game shows its own lost-connection message
            Frame no;
            no.who = FromGameServer;
            no.kind = Tell;
            no.cmd = GameProofCommand;
            no.id = f.id;
            no.payload = {0};
            const Bytes data = Encode(no);
            pump.Send(p.id, std::string(data.begin(), data.end()));
            Say("player " + std::to_string(p.number) + " came back too late: his place is gone");
            return false;
        }
        if (found != seats.end() && found->second.player != 0)
        {
            // He is back on a new connection while the old one still stands (a connection that died without a word): the old one goes
            const Online::Pump::Id old = found->second.player;
            found->second.player = 0;
            players.erase(old);
            pump.Close(old);
        }
        Seat& seat = found != seats.end() ? found->second : seats[session];
        p.session = session;
        p.game = known.game;
        p.loggedIn = true;
        pump.Admit(p.id);
        failures.erase(p.address);
        if (p.resume)
        {
            p.number = seat.number;
            seat.player = p.id;
            Frame yes;
            yes.who = FromGameServer;
            yes.kind = Tell;
            yes.cmd = GameProofCommand;
            yes.id = f.id;
            yes.payload = {1};
            Put64(yes.payload, seat.received);
            const Bytes data = Encode(yes);
            const std::string missed = seat.history.substr(seat.history.size() - static_cast<size_t>(seat.passed - p.resumeFrom));
            pump.Send(p.id, std::string(data.begin(), data.end()) + missed);
            traffic.passed += missed.size();
            Say("player " + std::to_string(p.number) + " of game " + std::to_string(p.game) + " is back after a drop and is sent the " + std::to_string(missed.size()) + " bytes he missed");
            return true;
        }
        seat = Seat();
        seat.game = known.game;
        seat.number = p.number;
        seat.player = p.id;
        seat.keeps = proved;
        Say("player " + std::to_string(p.number) + " logs in (game " + std::to_string(p.game) + ")");
        Catch(p, seat);
        return true;
    }

    // What a connection sent: before its login whole frames (a proof, then the login), after it the match's bytes, passed on unread
    bool Take(Player& p, std::string& unread)
    {
        if (p.loggedIn)
        {
            Pass(p, unread);
            unread.clear();
            return true;
        }
        p.pending.insert(p.pending.end(), unread.begin(), unread.end());
        unread.clear();
        Frame f;
        bool bad = false;
        while (!p.loggedIn && Lobby::Take(p.pending, f, bad))
        {
            if (f.who != FromGameClient || f.kind != Tell)
            {
                return Fail(p, "its first message is no login");
            }
            if (f.cmd == GameProofCommand && f.payload.size() == TokenBytes + 9 && !p.proved)
            {
                p.proved = true;
                p.token.assign(f.payload.begin(), f.payload.begin() + TokenBytes);
                p.resume = f.payload[TokenBytes] != 0;
                p.resumeFrom = Get64(f.payload, TokenBytes + 1);
            }
            else if (f.cmd != GameLoginCommand || !Login(p, f))
            {
                return f.cmd == GameLoginCommand ? false : Fail(p, "its first message is no login");
            }
        }
        if (bad || p.pending.size() > 256)
        {
            return Fail(p, "its first message is no login");   // (a login and its proof are under a hundred bytes)
        }
        if (p.loggedIn && !p.pending.empty())
        {
            // What came behind the login is the game's first message
            std::string rest(p.pending.begin(), p.pending.end());
            p.pending.clear();
            Pass(p, rest);
        }
        return true;
    }

    // A game nobody is in any more is forgotten, here and (through `ended`) by the lobby
    void ForgetIfOver(int game)
    {
        if (game <= 0)
        {
            return;
        }
        for (const auto& entry : seats)
        {
            if (entry.second.game == game)
            {
                return;
            }
        }
        held.erase(game);
        Say("game " + std::to_string(game) + " is over: its last player has gone");
        if (options.ended)
        {
            options.ended(game);
        }
    }

    void Gone(Online::Pump::Id id, Online::Pump::End why)
    {
        const auto found = players.find(id);
        if (found == players.end())
        {
            return;   // (the old connection of a player who came back)
        }
        const Player p = found->second;
        players.erase(found);
        Say("player " + std::to_string(p.number) + " of game " + std::to_string(p.game) + " is gone (" + Online::EndText(why) + "); the match moved " + std::to_string(traffic.received) +
            " bytes in and " + std::to_string(traffic.passed) + " on");
        const auto seat = seats.find(p.session);
        if (!p.loggedIn || seat == seats.end() || seat->second.player != id)
        {
            return;
        }
        if (seat->second.keeps && why != Online::Pump::End::Stopped)
        {
            seat->second.player = 0;
            seat->second.awaySince = NowMs();
            return;
        }
        seats.erase(seat);
        ForgetIfOver(p.game);
    }

    // A place kept for a player who dropped is given up when he has been away too long, or when more was sent meanwhile than is kept for him
    void Tick()
    {
        const int64_t now = NowMs();
        std::vector<int> games;
        for (auto it = seats.begin(); it != seats.end();)
        {
            const Seat& seat = it->second;
            if (seat.player == 0 && (now - seat.awaySince >= options.resumeMs))
            {
                Say("player " + std::to_string(seat.number) + " of game " + std::to_string(seat.game) + " did not come back: his place is given up");
                games.push_back(seat.game);
                it = seats.erase(it);
            }
            else
            {
                ++it;
            }
        }
        for (const int game : games)
        {
            ForgetIfOver(game);
        }
        for (auto it = failures.begin(); it != failures.end();)
        {
            it = now - it->second.since > options.refuseMs ? failures.erase(it) : std::next(it);
        }
    }
};

Relay::Relay() : m_state(std::make_unique<State>()) {}
Relay::~Relay() { Stop(); }
int Relay::Port() const { return m_state->pump.Port(); }

int Relay::Players()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    int n = 0;
    for (const auto& p : s.players)
    {
        n += p.second.loggedIn;
    }
    return n;
}

int Relay::Games()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    std::map<int, int> games;
    for (const auto& seat : s.seats)
    {
        games[seat.second.game]++;
    }
    for (const auto& held : s.held)
    {
        games[held.first]++;
    }
    return static_cast<int>(games.size());
}

Relay::Traffic Relay::Moved()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    return s.traffic;
}

bool Relay::Start(int port, bool loopbackOnly, SeatOf seatOf, Options options)
{
    State& s = *m_state;
    if (s.pump.Running())
    {
        return false;
    }
    s.seatOf = std::move(seatOf);
    s.options = std::move(options);
    Online::PumpLimits limits;
    limits.maxConnections = s.options.maxConnections;
    limits.maxPerAddress = s.options.maxPerAddress;
    limits.loginMs = s.options.loginMs;
    limits.maxQueued = 1024 * 1024;   // a match's bytes for one player: a game that takes none of a megabyte is not playing
    Online::Pump::Handlers handlers;
    handlers.opened = [this](Online::Pump::Id id, const std::string& address) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        State::Player& p = st.players[id];
        p.id = id;
        p.address = address;
        p.number = st.nextNumber++;
        // The server speaks first: its login question
        Frame q;
        q.who = FromGameServer;
        q.kind = Query;
        q.cmd = GameLoginCommand;
        q.id = static_cast<uint16_t>(++st.nextId);
        const Bytes data = Encode(q);
        st.pump.Send(id, std::string(data.begin(), data.end()));
        st.Say("player " + std::to_string(p.number) + " connects");
    };
    handlers.received = [this](Online::Pump::Id id, std::string& unread) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        const auto found = st.players.find(id);
        return found != st.players.end() && st.Take(found->second, unread);
    };
    handlers.closed = [this](Online::Pump::Id id, Online::Pump::End why) {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        st.Gone(id, why);
    };
    handlers.tick = [this] {
        State& st = *m_state;
        std::lock_guard<std::mutex> guard(st.lock);
        st.Tick();
    };
    return s.pump.Start(port, loopbackOnly, limits, std::move(handlers));
}

void Relay::Stop()
{
    State& s = *m_state;
    s.pump.Stop();
    std::lock_guard<std::mutex> guard(s.lock);
    s.players.clear();
    s.seats.clear();
    s.held.clear();
    s.failures.clear();
}
}
