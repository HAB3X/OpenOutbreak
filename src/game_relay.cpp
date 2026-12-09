// The game server's relay (game_relay.h)
#include "game_relay.h"

#include "lobby_server.h"
#include "online_socket.h"

#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace Lobby
{
struct Relay::State
{
    struct Player
    {
        Online::SocketHandle socket = Online::NoSocket;
        int game = 0;
        int number = 0;
        bool loggedIn = false;
        bool alive = true;
        Bytes pending;
    };
    GameOf gameOf;
    Options options;
    std::mutex lock;
    std::atomic<bool> running{false};
    Online::SocketHandle listener = Online::NoSocket;
    int port = 0;
    std::thread acceptor;
    std::vector<std::thread> threads;
    std::vector<std::shared_ptr<Player>> players;
    int nextId = 0;
    Traffic traffic;
    // What the first player of a game sent before anybody else had logged in, per game: it goes to the next player who logs in. A game dials the game server when its own
    // machine gets to it, so the second player can be seconds behind the first and the first's opening messages would be lost to him (the original server drops them too; its players log in
    // together). Only the first player's chunks are kept, and at most MaxHeld bytes of them (the opening is a few dozen bytes).
    static constexpr size_t MaxHeld = 4096;
    std::map<int, std::vector<std::string>> held;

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
        for (const auto& other : players)
        {
            if (other.get() != &from && other->loggedIn && other->alive && other->game == from.game)
            {
                anybody = true;
                if (!Online::SendAll(other->socket, data))
                {
                    other->alive = false;
                }
                else
                {
                    traffic.passed += data.size();
                }
            }
        }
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
    void Catch(Player& late)
    {
        const auto found = held.find(late.game);
        if (found == held.end())
        {
            return;
        }
        for (const std::string& chunk : found->second)
        {
            if (!Online::SendAll(late.socket, chunk))
            {
                late.alive = false;
                break;
            }
            traffic.passed += chunk.size();
            if (options.log)
            {
                options.log("player " + std::to_string(late.number) + " of game " + std::to_string(late.game) + " gets " + std::to_string(chunk.size()) + " bytes sent before he logged in");
            }
        }
        held.erase(found);
    }

    // A chunk of what a player sent: a login frame (the first), or what is passed on
    bool Take(Player& p, std::string& chunk)
    {
        if (!p.loggedIn)
        {
            p.pending.insert(p.pending.end(), chunk.begin(), chunk.end());
            Frame f;
            bool bad = false;
            if (!Lobby::Take(p.pending, f, bad))
            {
                return !bad; // not all of the login yet, or not a frame at all
            }
            if (f.who != FromGameClient || f.kind != Tell || f.cmd != GameLoginCommand || f.payload.size() < 10)
            {
                return false;
            }
            const int game = gameOf ? gameOf(DecodeSession(f.payload.data(), f.id)) : 0;
            if (game <= 0)
            {
                return false; // not a session of a game: the connection is closed
            }
            p.game = game;
            p.loggedIn = true;
            if (options.log)
            {
                options.log("player " + std::to_string(p.number) + " logs in (game " + std::to_string(game) + ")");
            }
            Catch(p);
            chunk.assign(p.pending.begin(), p.pending.end()); // what came behind the login is the game's first message
            p.pending.clear();
            if (!chunk.empty())
            {
                Pass(p, chunk);
            }
            return true;
        }
        Pass(p, chunk);
        return true;
    }
};

Relay::Relay() : m_state(std::make_unique<State>()) {}
Relay::~Relay() { Stop(); }
int Relay::Port() const { return m_state->port; }

int Relay::Players()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    int n = 0;
    for (const auto& p : s.players)
    {
        n += p->loggedIn && p->alive;
    }
    return n;
}

Relay::Traffic Relay::Moved()
{
    State& s = *m_state;
    std::lock_guard<std::mutex> guard(s.lock);
    return s.traffic;
}

bool Relay::Start(int port, bool loopbackOnly, GameOf gameOf, Options options)
{
    State& s = *m_state;
    if (s.running)
    {
        return false;
    }
    s.gameOf = std::move(gameOf);
    s.options = std::move(options);
    int bound = port;
    s.listener = Online::Listen(bound, loopbackOnly);
    if (s.listener == Online::NoSocket)
    {
        return false;
    }
    s.port = bound;
    s.running = true;
    s.acceptor = std::thread([this] {
        State& st = *m_state;
        while (st.running)
        {
            const Online::SocketHandle socket = Online::Accept(st.listener, 200);
            if (socket == Online::NoSocket)
            {
                continue;
            }
            auto player = std::make_shared<State::Player>();
            player->socket = socket;
            {
                std::lock_guard<std::mutex> guard(st.lock);
                player->number = static_cast<int>(st.players.size()) + 1;
                st.players.push_back(player);
                Frame q;
                q.who = FromGameServer;
                q.kind = Query;
                q.cmd = GameLoginCommand;
                q.id = static_cast<uint16_t>(++st.nextId);
                const Bytes data = Encode(q);
                Online::SendAll(socket, std::string(data.begin(), data.end()));
                if (st.options.log)
                {
                    st.options.log("player " + std::to_string(player->number) + " connects");
                }
            }
            st.threads.emplace_back([this, player] {
                State& stt = *m_state;
                std::string chunk;
                while (stt.running && player->alive)
                {
                    chunk.clear();
                    const Online::Wait w = Online::Receive(player->socket, chunk, 200, 65536);
                    if (w == Online::Wait::Closed)
                    {
                        break;
                    }
                    if (w == Online::Wait::Timeout || chunk.empty())
                    {
                        continue;
                    }
                    std::lock_guard<std::mutex> guard(stt.lock);
                    if (!stt.Take(*player, chunk))
                    {
                        break;
                    }
                }
                std::lock_guard<std::mutex> guard(stt.lock);
                if (stt.options.log)
                {
                    stt.options.log("player " + std::to_string(player->number) + " of game " + std::to_string(player->game) + " is gone (the game closed its connection, or the server did); the match moved " +
                            std::to_string(stt.traffic.received) + " bytes in and " + std::to_string(stt.traffic.passed) + " on");
                }
                player->alive = false;
                player->loggedIn = false;
                Online::Close(player->socket);
                player->socket = Online::NoSocket;
            });
        }
    });
    return true;
}

void Relay::Stop()
{
    State& s = *m_state;
    if (!s.running.exchange(false))
    {
        return;
    }
    if (s.acceptor.joinable())
    {
        s.acceptor.join();
    }
    for (std::thread& t : s.threads)
    {
        if (t.joinable())
        {
            t.join();
        }
    }
    s.threads.clear();
    Online::Close(s.listener);
    s.listener = Online::NoSocket;
    s.players.clear();
}
}
