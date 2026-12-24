// A game's side of the lobby's conversation, scripted: connects, logs in as a game does, asks and waits for answers. For the lobby server's test and the
// scripted second player of the real-game runs (tools/lobby_peer.cpp).
#pragma once

#include "lobby_server.h"
#include <cstdio>
#include "online_socket.h"

namespace Lobby::Test
{
// A player's side of the conversation
class Player
{
public:
    bool Connect(int port)
    {
        std::string error;
        m_socket = Online::Connect("127.0.0.1", port, 2000, error);
        return m_socket != Online::NoSocket;
    }
    ~Player()
    {
        if (m_socket != Online::NoSocket)
        {
            Online::Close(m_socket);
        }
    }

    // The next frame from the server, waiting up to two seconds
    bool Next(Frame& f)
    {
        for (int tries = 0; tries < 40; tries++)
        {
            bool bad = false;
            if (Take(m_stream, f, bad))
            {
                return true;
            }
            std::string chunk;
            if (Online::Receive(m_socket, chunk, 50) == Online::Wait::Closed)
            {
                return false;
            }
            m_stream.insert(m_stream.end(), chunk.begin(), chunk.end());
        }
        return false;
    }

    // The next frame from the server if one comes within `milliseconds`
    bool Within(Frame& f, int milliseconds)
    {
        for (int waited = 0; waited <= milliseconds; waited += 50)
        {
            bool bad = false;
            if (Take(m_stream, f, bad))
            {
                return true;
            }
            std::string chunk;
            if (Online::Receive(m_socket, chunk, 50) == Online::Wait::Closed)
            {
                return false;
            }
            m_stream.insert(m_stream.end(), chunk.begin(), chunk.end());
        }
        return false;
    }

    // The next frame of this command (others, such as broadcasts, are put aside in `m_seen`)
    bool Expect(uint16_t cmd, Frame& f)
    {
        while (Next(f))
        {
            if (f.cmd == cmd)
            {
                return true;
            }
            m_seen.push_back(f);
        }
        return false;
    }

    bool Saw(uint16_t cmd, Frame* out = nullptr)
    {
        for (const Frame& f : m_seen)
        {
            if (f.cmd == cmd)
            {
                if (out != nullptr)
                {
                    *out = f;
                }
                return true;
            }
        }
        return false;
    }

    void Send(uint8_t kind, uint16_t cmd, const Bytes& payload, uint16_t id = 0)
    {
        Frame f;
        f.who = FromClient;
        f.kind = kind;
        f.cmd = cmd;
        f.id = id != 0 ? id : static_cast<uint16_t>(++m_id);
        f.payload = payload;
        const Bytes data = Encode(f);
        Online::SendAll(m_socket, std::string(data.begin(), data.end()));
    }

    // A question and its answer
    bool Ask(uint16_t cmd, const Bytes& payload, Frame& answer)
    {
        Send(Query, cmd, payload);
        while (Expect(cmd, answer))
        {
            if (answer.kind == Tell)
            {
                return true;
            }
            m_seen.push_back(answer); // a broadcast of the same command, told as it happened
        }
        return false;
    }

    // Bytes as they are (a test of what the lobby does with what is no frame)
    void SendRaw(const std::string& bytes) { Online::SendAll(m_socket, bytes); }

    // Whether the server has closed the connection (what is still unread is thrown away)
    bool Gone()
    {
        std::string chunk;
        return Online::Receive(m_socket, chunk, 50) == Online::Wait::Closed;
    }

    // Everything the server has sent so far is read and thrown away
    void Drain()
    {
        std::string chunk;
        while (Online::Receive(m_socket, chunk, 0, 65536) == Online::Wait::Data)
        {
            chunk.clear();
        }
        m_stream.clear();
    }

    // The start of a session as a game does it; the chosen handle is the one the server offered
    bool Login(int port, const std::string& nickname) { return LoginWith(port, nickname, nullptr); }
    // The same with the session another player logged in with: the same game, logging in again after its connection dropped
    bool LoginAs(int port, const std::string& nickname, const Player& before) { return LoginWith(port, nickname, &before); }

    bool LoginWith(int port, const std::string& nickname, const Player* before)
    {
        if (!Connect(port))
        {
            return false;
        }
        Frame f;
        if (!Expect(Cmd::Login, f) || f.kind != Query || f.payload.size() != 2)
        {
            return false;
        }
        // Two bytes and ten digits: the session's two numbers (four digits each, as the game's login makes them) plus the frame's id, which differs for every player here
        m_loginPayload = Bytes{0, 0};
        char digits[16];
        ++s_players;
        unsigned first = 100 + 7 * s_players, second = 200 + 11 * s_players;
        if (before != nullptr)
        {
            const std::string session = before->Session();
            first = static_cast<unsigned>(std::stoi(session.substr(0, 4)));
            second = static_cast<unsigned>(std::stoi(session.substr(4, 4)));
        }
        std::snprintf(digits, sizeof digits, "%05u%05u", first + f.id, second + f.id);
        m_loginPayload.insert(m_loginPayload.end(), digits, digits + 10);
        Send(Tell, Cmd::Login, m_loginPayload, f.id);
        m_loginId = f.id;
        if (!Expect(Cmd::CheckVersion, f))
        {
            return false;
        }
        Send(Tell, Cmd::CheckVersion, {0, 0}, f.id);
        if (!Expect(Cmd::IdHandlePairs, f) || f.payload.size() < 10 || f.payload[0] != 1)
        {
            return false;
        }
        m_handle.assign(f.payload.begin() + 3, f.payload.begin() + 9);
        if (!Ask(Cmd::Timeouts, {}, f) || !Ask(Cmd::Timeouts2, {}, f))
        {
            return false;
        }
        // The random check: a zero scrambled by the id it travels under comes back unscrambled
        {
            Frame q;
            q.id = static_cast<uint16_t>(m_id + 1);
            Bytes p = Pack("0", q.id);
            Send(Query, Cmd::CheckRandom, p);
            if (!Expect(Cmd::CheckRandom, f) || f.payload.size() != 3 || f.payload[2] != '0')
            {
                return false;
            }
        }
        // The choice of the handle and the pilot's name: both scrambled by the id
        Bytes choice;
        const uint16_t id = static_cast<uint16_t>(m_id + 1);
        PutBytes(choice, Pack(m_handle, id));
        PutBytes(choice, Pack(nickname, id));
        Send(Query, Cmd::SelectHandle, choice);
        if (!Expect(Cmd::SelectHandle, f) || f.payload.size() != 8)
        {
            return false;
        }
        return Expect(Cmd::EndOfLogin, f);
    }

    // The session the lobby knows this player by
    std::string Session() const { return DecodeSession(m_loginPayload.data() + 2, m_loginId); }

    // The login as the game sent it (what a game's control connection hears of through OnlineControl::Feed)
    Frame SentLogin() const
    {
        Frame f;
        f.who = FromClient;
        f.kind = Tell;
        f.cmd = Cmd::Login;
        f.id = static_cast<uint16_t>(m_loginId);
        f.payload = m_loginPayload;
        return f;
    }

    std::string m_handle;
    Bytes m_stream;
    std::vector<Frame> m_seen;

private:
    Online::SocketHandle m_socket = Online::NoSocket;
    int m_id = 100;
    unsigned m_loginId = 0;
    Bytes m_loginPayload;
    static inline unsigned s_players = 0;
};

inline std::string Text(const Frame& f, size_t at)
{
    const unsigned length = Get16(f.payload, at + 2);
    return std::string(f.payload.begin() + static_cast<long>(at + 4), f.payload.begin() + static_cast<long>(at + 4 + length));
}
}
