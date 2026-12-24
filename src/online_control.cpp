// The control connection (online_control.h)
#include "online_control.h"

#include "lobby_server.h"
#include "lobby_wire.h"
#include "online_socket.h"

#include <atomic>
#include <cstdio>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

namespace OnlineControl
{
namespace
{
struct Link
{
    std::string host;
    int port = 0;
    std::atomic<bool> stop{false};
    std::atomic<bool> connected{false};
    std::thread worker;
};

std::mutex g_lock;
std::unique_ptr<Link> g_link;
std::vector<int> g_publish;      // what is to be sent (empty: nothing)
int g_publishVersion = 0;        // counted up by each Publish, so each connection sends what it has not yet sent
int g_readyVersion = 0, g_ready = 0;   // the same for the ready mark (-1: never said)
std::vector<Mark> g_marks;
bool g_havePlay = false;
PlayRules g_play;
std::string g_session;           // this game's session as its login says it (empty before the game has logged in)
int g_sessionVersion = 0;
Lobby::Bytes g_token;            // the secret the lobby gave this session's control connection (empty before its first hello is answered): shown again after a drop
bool g_willProve = false;        // the game shows the secret to the relay too

constexpr int TryForSeconds = 120;

void Say(Online::SocketHandle socket, uint16_t cmd, const Lobby::Bytes& payload, uint16_t& id)
{
    Lobby::Frame f;
    f.who = Lobby::FromClient;
    f.kind = Lobby::Query;
    f.cmd = cmd;
    f.id = ++id;
    f.payload = payload;
    const Lobby::Bytes data = Lobby::Encode(f);
    Online::SendAll(socket, std::string(data.begin(), data.end()));
}

// What the lobby told: the rules (the payload as lobby_server.h says)
void Told(const Lobby::Frame& f)
{
    if (f.cmd == Lobby::Cmd::RoomMarks && !f.payload.empty())
    {
        std::vector<Mark> marks;
        size_t at = 1;
        for (unsigned n = 0; n < f.payload[0] && at + 3 <= f.payload.size(); n++)
        {
            Mark mark;
            mark.player = f.payload[at];
            mark.ready = f.payload[at + 1] != 0;
            const size_t length = f.payload[at + 2];
            at += 3;
            if (at + length > f.payload.size())
            {
                break;
            }
            mark.name.assign(f.payload.begin() + static_cast<long>(at), f.payload.begin() + static_cast<long>(at + length));
            at += length;
            marks.push_back(mark);
        }
        std::lock_guard<std::mutex> guard(g_lock);
        g_marks = marks;
        return;
    }
    if (f.cmd != Lobby::Cmd::PlayRules || f.payload.size() < 7)
    {
        return;
    }
    PlayRules rules;
    rules.mode = f.payload[0];
    for (int i = 0; i < 4; i++)
    {
        rules.numbers[i] = f.payload[1 + static_cast<size_t>(i)];
    }
    rules.aiPartners = f.payload[5] != 0;
    const size_t count = f.payload[6];
    if (f.payload.size() < 7 + count)
    {
        return;
    }
    rules.custom.assign(f.payload.begin() + 7, f.payload.begin() + 7 + static_cast<long>(count));
    std::lock_guard<std::mutex> guard(g_lock);
    g_play = rules;
    g_havePlay = true;
}

// The connection is made, and made again whenever it drops (the lobby is asked for TryForSeconds each time before it is given up): each new one says hello with
// the secret the lobby gave the first, so the lobby knows the same game is back, and sends again what was published and the ready mark
void Run(Link* link)
{
    auto started = std::chrono::steady_clock::now();
    uint16_t id = 0;
    while (!link->stop)
    {
        std::string error;
        const Online::SocketHandle socket = Online::Connect(link->host, link->port, 1500, error);
        if (socket == Online::NoSocket)
        {
            if (std::chrono::steady_clock::now() - started > std::chrono::seconds(TryForSeconds))
            {
                std::fprintf(stderr, "[online] the control connection to %s:%d was not made in %d seconds (%s): this game's extras are not shared\n", link->host.c_str(), link->port, TryForSeconds,
                             error.c_str());
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }
        started = std::chrono::steady_clock::now();
        Lobby::Bytes pending;
        int sentVersion = 0, sentReady = 0, saidSession = 0;
        bool refused = false;
        while (!link->stop)
        {
            // Hello is said once the game's login has told the session, and again when a later login tells another (what was published is then sent anew)
            std::string session;
            Lobby::Bytes hello;
            {
                std::lock_guard<std::mutex> guard(g_lock);
                if (g_sessionVersion != saidSession)
                {
                    session = g_session;
                    saidSession = g_sessionVersion;
                    sentVersion = 0;
                    sentReady = 0;
                    hello = Lobby::HelloPayload(session, g_willProve ? Lobby::HelloWillProve : 0, g_token);
                }
            }
            if (!session.empty())
            {
                Say(socket, Lobby::Cmd::Hello, hello, id);
            }
            std::string chunk;
            const Online::Wait wait = Online::Receive(socket, chunk, 100);
            if (wait == Online::Wait::Closed)
            {
                break;
            }
            pending.insert(pending.end(), chunk.begin(), chunk.end());
            Lobby::Frame f;
            bool bad = false;
            while (Lobby::Take(pending, f, bad))
            {
                if (f.cmd == Lobby::Cmd::Hello && f.kind == Lobby::Tell && f.error)
                {
                    // The lobby holds this session for someone else (or has another secret for it): asking again would only count against this address
                    refused = true;
                    std::fprintf(stderr, "[online] the lobby at %s:%d refused this game's control connection: this game's extras are not shared\n", link->host.c_str(), link->port);
                }
                else if (f.cmd == Lobby::Cmd::Hello && f.kind == Lobby::Tell)
                {
                    if (f.payload.size() == 1 + Lobby::TokenBytes)
                    {
                        std::lock_guard<std::mutex> guard(g_lock);
                        g_token.assign(f.payload.begin() + 1, f.payload.end());
                    }
                    link->connected = true;
                    std::fprintf(stderr, "[online] the control connection to %s:%d is up\n", link->host.c_str(), link->port);
                }
                else if (f.who == Lobby::FromServer)
                {
                    Told(f);
                }
            }
            if (bad || refused)
            {
                break;
            }
            std::vector<int> publish;
            {
                std::lock_guard<std::mutex> guard(g_lock);
                if (link->connected && !g_publish.empty() && g_publishVersion != sentVersion)
                {
                    publish = g_publish;
                    sentVersion = g_publishVersion;
                }
            }
            if (!publish.empty())
            {
                Say(socket, Lobby::Cmd::PublishRules, Lobby::Bytes(publish.begin(), publish.end()), id);
            }
            int ready = -1;
            {
                std::lock_guard<std::mutex> guard(g_lock);
                if (link->connected && g_readyVersion != sentReady)
                {
                    ready = g_ready;
                    sentReady = g_readyVersion;
                }
            }
            if (ready >= 0)
            {
                Say(socket, Lobby::Cmd::ReadyMark, Lobby::Bytes{static_cast<uint8_t>(ready)}, id);
            }
        }
        link->connected = false;
        Online::Close(socket);
        if (refused)
        {
            return;
        }
    }
}

void Stop()
{
    std::unique_ptr<Link> link;
    {
        std::lock_guard<std::mutex> guard(g_lock);
        link = std::move(g_link);
    }
    if (link)
    {
        link->stop = true;
        if (link->worker.joinable())
        {
            link->worker.join();
        }
    }
}
}

// The connection is closed when the program ends (a thread still running at exit would end the program badly)
struct CloseAtExit
{
    ~CloseAtExit() { Stop(); }
} g_closeAtExit;

void Feed(bool sent, const Lobby::Frame& frame)
{
    if (!sent || frame.cmd != Lobby::Cmd::Login || frame.kind != Lobby::Tell || frame.payload.size() < 12)
    {
        return;
    }
    const std::string session = Lobby::DecodeSession(frame.payload.data() + 2, frame.id);
    std::lock_guard<std::mutex> guard(g_lock);
    if (session != g_session)
    {
        g_token.clear();   // (another session's secret is not this one's)
    }
    g_session = session;
    g_sessionVersion++;
}

void Open(const std::string& host, int port)
{
    Stop();
    auto link = std::make_unique<Link>();
    link->host = host;
    link->port = port;
    Link* raw = link.get();
    {
        std::lock_guard<std::mutex> guard(g_lock);
        g_havePlay = false;
        g_marks.clear();
        g_link = std::move(link);
    }
    raw->worker = std::thread(Run, raw);
}

void Close()
{
    Stop();
    std::lock_guard<std::mutex> guard(g_lock);
    g_publish.clear();
    g_havePlay = false;
    g_marks.clear();
    g_ready = 0;
    g_readyVersion = 0;
}

void WillProve(bool on)
{
    std::lock_guard<std::mutex> guard(g_lock);
    g_willProve = on;
}

Lobby::Bytes Token()
{
    std::lock_guard<std::mutex> guard(g_lock);
    return g_token;
}

bool Connected()
{
    std::lock_guard<std::mutex> guard(g_lock);
    return g_link != nullptr && g_link->connected;
}

void Publish(const std::vector<int>& custom)
{
    std::lock_guard<std::mutex> guard(g_lock);
    g_publish = custom;
    g_publishVersion++;
}

void SetReady(bool ready)
{
    std::lock_guard<std::mutex> guard(g_lock);
    g_ready = ready ? 1 : 0;
    g_readyVersion++;
}

std::vector<Mark> Marks()
{
    std::lock_guard<std::mutex> guard(g_lock);
    return g_marks;
}

bool Take(PlayRules& rules)
{
    std::lock_guard<std::mutex> guard(g_lock);
    if (!g_havePlay)
    {
        return false;
    }
    rules = g_play;
    g_havePlay = false;
    return true;
}
}
