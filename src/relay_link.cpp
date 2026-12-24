// A game's connection to the relay, kept up across a drop (relay_link.h)
#include "relay_link.h"

#include "game_relay.h"
#include "online_socket.h"

#include <chrono>
#include <system_error>
#include <vector>

namespace RelayLink
{
namespace
{
using Clock = std::chrono::steady_clock;
// What is kept of the game's own bytes to send again after a drop: the same as the relay keeps for the other direction (game_relay.cpp's MaxHistory)
constexpr size_t MaxHistory = 256 * 1024;

std::string Text(const Lobby::Bytes& bytes) { return std::string(bytes.begin(), bytes.end()); }

std::string ProofFrame(const Lobby::Bytes& token, bool resume, uint64_t received)
{
    Lobby::Frame f;
    f.who = Lobby::FromGameClient;
    f.kind = Lobby::Tell;
    f.cmd = Lobby::GameProofCommand;
    f.payload = Lobby::ProofPayload(token, resume, received);
    return Text(Lobby::Encode(f));
}

// A whole frame from the relay, waited for until `deadline`; what came behind it stays in `stream`
bool ReadFrame(Online::SocketHandle socket, Lobby::Bytes& stream, Lobby::Frame& frame, Clock::time_point deadline)
{
    while (true)
    {
        bool bad = false;
        if (Lobby::Take(stream, frame, bad))
        {
            return true;
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
        std::string chunk;
        if (bad || left <= 0 || Online::Receive(socket, chunk, static_cast<int>(std::min<long long>(left, 200))) == Online::Wait::Closed)
        {
            return false;
        }
        stream.insert(stream.end(), chunk.begin(), chunk.end());
    }
}
}

Keeper::~Keeper() { Stop(); }

bool Keeper::Start(const std::string& host, int port, Options options)
{
    Stop();
    m_host = host;
    m_relayPort = port;
    m_options = std::move(options);
    int bound = 0;
    m_listener = Online::Listen(bound, true);
    if (m_listener == Online::NoSocket)
    {
        return false;
    }
    m_port = bound;
    m_stop = false;
    try
    {
        m_thread = std::thread([this] { Run(); });
    }
    catch (const std::system_error&)
    {
        Online::Close(m_listener);
        m_listener = Online::NoSocket;
        m_port = 0;
        return false;
    }
    return true;
}

void Keeper::Stop()
{
    m_stop = true;
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    Online::Close(m_listener);
    m_listener = Online::NoSocket;
    m_port = 0;
}

void Keeper::Run()
{
    while (!m_stop)
    {
        const Online::SocketHandle game = Online::Accept(m_listener, 100);
        if (game != Online::NoSocket)
        {
            Serve(game);   // (a game has one connection to the game server at a time)
            Online::Close(game);
        }
    }
}

// One match's connection: the game on one side, the relay on the other
void Keeper::Serve(intptr_t game)
{
    auto say = [this](const std::string& line) {
        if (m_options.log)
        {
            m_options.log(line);
        }
    };
    m_cut = false;
    std::string error;
    Online::SocketHandle relay = Online::Connect(m_host, m_relayPort, m_options.connectMs, error);
    if (relay == Online::NoSocket)
    {
        say("the game server cannot be reached: " + error);
        return;
    }
    const Lobby::Bytes token = m_options.token ? m_options.token() : Lobby::Bytes();
    const bool keeps = token.size() == Lobby::TokenBytes;
    // The game's login, as the game sent it: sent again as it is after a drop (the relay reads the session out of it with the frame's own id)
    Lobby::Bytes beforeLogin;
    std::string login;
    // What the game has sent since its login (the last MaxHistory bytes and the count of all), and how many bytes the relay has sent since its login question
    std::string history;
    uint64_t sent = 0, received = 0;
    bool questionSeen = false;
    Lobby::Bytes fromRelay;

    // The relay dialled again after a drop: its question read, the proof and the login sent, its answer read, and each side sent what it missed
    auto resume = [&]() {
        const Clock::time_point until = Clock::now() + std::chrono::milliseconds(m_options.tryForMs);
        say("the connection to the game server dropped: dialling it again");
        int unheard = 0;
        while (!m_stop && Clock::now() < until)
        {
            // (the game goes on sending meanwhile: its bytes are kept, and sent with the rest once the relay is back)
            std::string chunk;
            const Online::Wait local = Online::Receive(game, chunk, 100, 65536);
            if (local == Online::Wait::Closed)
            {
                return false;
            }
            sent += chunk.size();
            history += chunk;
            if (history.size() > MaxHistory)
            {
                history.erase(0, history.size() - MaxHistory);
            }
            relay = Online::Connect(m_host, m_relayPort, std::min(m_options.connectMs, 1000), error);
            if (relay == Online::NoSocket)
            {
                continue;
            }
            Lobby::Bytes stream;
            Lobby::Frame question, answer;
            const Clock::time_point soon = Clock::now() + std::chrono::milliseconds(m_options.connectMs);
            if (ReadFrame(relay, stream, question, soon) && Online::SendAll(relay, ProofFrame(token, true, received) + login) && ReadFrame(relay, stream, answer, soon) &&
                answer.cmd == Lobby::GameProofCommand && answer.payload.size() == 9 && answer.payload[0] == 1)
            {
                uint64_t relayHas = 0;
                for (size_t i = 1; i < 9; i++)
                {
                    relayHas = (relayHas << 8) | answer.payload[i];
                }
                if (relayHas <= sent && sent - relayHas <= history.size() && Online::SendAll(relay, history.substr(history.size() - static_cast<size_t>(sent - relayHas))))
                {
                    fromRelay = stream;   // (what came behind the answer is the match's bytes)
                    m_resumed++;
                    say("the game server is back: the match goes on (" + std::to_string(sent - relayHas) + " bytes sent again)");
                    return true;
                }
            }
            // The relay answered "no", or was reached and would not hear this game three times: its place is gone (asking on would only count against this address)
            const bool refused = (answer.cmd == Lobby::GameProofCommand && answer.payload.size() == 1) || ++unheard >= 3;
            Online::Close(relay);
            relay = Online::NoSocket;
            if (refused)
            {
                say("the game server gave this player's place up: the match is over for him");
                return false;
            }
        }
        say("the game server did not come back in time");
        return false;
    };

    // What the relay sent goes to the game as it is. The count is of the match's bytes: those behind the relay's login question
    Lobby::Bytes question;
    auto toGame = [&](const std::string& bytes) {
        if (questionSeen)
        {
            received += bytes.size();
        }
        else
        {
            question.insert(question.end(), bytes.begin(), bytes.end());
            Lobby::Frame frame;
            bool bad = false;
            if (Lobby::Take(question, frame, bad))
            {
                questionSeen = true;
                received = question.size();
            }
        }
        return bytes.empty() || Online::SendAll(game, bytes);
    };

    while (!m_stop)
    {
        bool dropped = m_cut.exchange(false);
        if (!toGame(Text(fromRelay)))
        {
            break;
        }
        fromRelay.clear();
        std::vector<Online::PollItem> items(2);
        items[0].socket = game;
        items[1].socket = relay;
        items[0].read = items[1].read = true;
        Online::PollMany(items, 50);
        if (items[0].readable || items[0].gone)
        {
            std::string chunk;
            if (items[0].gone || Online::Receive(game, chunk, 0, 65536) == Online::Wait::Closed)
            {
                break;   // the game closed its connection: the match is over
            }
            std::string out = chunk;
            if (login.empty())
            {
                // Up to the end of the game's login frame nothing is counted; the proof goes in front of the login
                beforeLogin.insert(beforeLogin.end(), chunk.begin(), chunk.end());
                Lobby::Bytes rest = beforeLogin;
                Lobby::Frame frame;
                bool bad = false;
                if (!Lobby::Take(rest, frame, bad))
                {
                    if (bad || beforeLogin.size() > 256)
                    {
                        break;   // (no game's first message: nothing to take to the relay)
                    }
                    continue;
                }
                login = Text(Lobby::Bytes(beforeLogin.begin(), beforeLogin.end() - static_cast<long>(rest.size())));
                chunk = Text(rest);
                out = (keeps ? ProofFrame(token, false, 0) : std::string()) + login + chunk;
            }
            sent += chunk.size();
            if (keeps)
            {
                history += chunk;
                if (history.size() > MaxHistory)
                {
                    history.erase(0, history.size() - MaxHistory);
                }
            }
            dropped = dropped || !Online::SendAll(relay, out);
        }
        if (!dropped && (items[1].readable || items[1].gone))
        {
            std::string chunk;
            dropped = items[1].gone || Online::Receive(relay, chunk, 0, 65536) == Online::Wait::Closed;
            fromRelay.assign(chunk.begin(), chunk.end());
        }
        if (dropped)
        {
            Online::Close(relay);
            relay = Online::NoSocket;
            if (!keeps || login.empty() || !resume())
            {
                break;
            }
        }
    }
    Online::Close(relay);
}
}
