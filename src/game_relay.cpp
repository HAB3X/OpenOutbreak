// The game server's relay (game_relay.h)
#include "game_relay.h"

#include "lobby_server.h"
#include "online_socket.h"

#include <atomic>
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
    Log log;
    std::mutex lock;
    std::atomic<bool> running{false};
    Online::SocketHandle listener = Online::NoSocket;
    int port = 0;
    std::thread acceptor;
    std::vector<std::thread> threads;
    std::vector<std::shared_ptr<Player>> players;
    int nextId = 0;
    Traffic traffic;

    // The bytes a player sent, which are not a login, to the others of his game
    void Pass(Player& from, const std::string& data)
    {
        traffic.received += data.size();
        if (log)
        {
            static const char* hex = "0123456789abcdef";
            std::string head;
            for (size_t i = 0; i < data.size() && i < 24; ++i)
            {
                head += hex[static_cast<unsigned char>(data[i]) >> 4];
                head += hex[static_cast<unsigned char>(data[i]) & 15];
                head += ' ';
            }
            log("player " + std::to_string(from.number) + " of game " + std::to_string(from.game) + " sends " + std::to_string(data.size()) + " bytes: " + head);
        }
        for (const auto& other : players)
        {
            if (other.get() != &from && other->loggedIn && other->alive && other->game == from.game)
            {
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

bool Relay::Start(int port, bool loopbackOnly, GameOf gameOf, Log log)
{
    State& s = *m_state;
    if (s.running)
    {
        return false;
    }
    s.gameOf = std::move(gameOf);
    s.log = std::move(log);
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
