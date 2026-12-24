// Many connections served by one thread (online_pump.h)
#include "online_pump.h"

#include <chrono>
#include <system_error>
#include <vector>

namespace Online
{
namespace
{
int64_t NowMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
constexpr int PollMs = 20, TickMs = 100, CloseWithinMs = 1000;
constexpr size_t ReadAtOnce = 65536;
}

struct Pump::Link
{
    Id id = 0;
    SocketHandle socket = NoSocket;
    std::string address;
    // The pump's thread only
    std::string unread, sending;
    int64_t openedAt = 0, heardAt = 0, takenAt = 0;
    // Under m_lock
    std::string queued;
    bool admitted = false, slow = false, gone = false;
    int64_t closeBy = 0;   // not 0: closed once nothing is left to send, or at this time
};

const char* EndText(Pump::End why)
{
    switch (why)
    {
    case Pump::End::Peer: return "the peer closed it";
    case Pump::End::Server: return "the server closed it";
    case Pump::End::LoginTime: return "it did not log in in time";
    case Pump::End::Silent: return "it went silent";
    case Pump::End::Slow: return "it stopped taking what it was sent";
    case Pump::End::Stopped: return "the server stopped";
    }
    return "";
}

Pump::Pump() = default;
Pump::~Pump() { Stop(); }

bool Pump::Start(int port, bool loopbackOnly, const PumpLimits& limits, Handlers handlers)
{
    if (m_running)
    {
        return false;
    }
    int bound = port;
    m_listener = Listen(bound, loopbackOnly);
    if (m_listener == NoSocket)
    {
        return false;
    }
    SetNonBlocking(m_listener);
    m_port = bound;
    m_limits = limits;
    m_handlers = std::move(handlers);
    m_running = true;
    try
    {
        m_thread = std::thread([this] { Run(); });
    }
    catch (const std::system_error&)
    {
        // No thread to be had: the server is not started, and the game goes on without it
        m_running = false;
        Online::Close(m_listener);
        m_listener = NoSocket;
        m_port = 0;
        return false;
    }
    return true;
}

void Pump::Stop()
{
    if (!m_running.exchange(false))
    {
        return;
    }
    if (m_thread.joinable())
    {
        m_thread.join();   // (the thread waits on nothing for longer than PollMs)
    }
    Online::Close(m_listener);
    m_listener = NoSocket;
}

bool Pump::Send(Id id, const std::string& data)
{
    std::lock_guard<std::mutex> guard(m_lock);
    const auto found = m_links.find(id);
    if (found == m_links.end() || found->second->gone || found->second->slow || found->second->closeBy != 0)
    {
        return false;
    }
    Link& link = *found->second;
    if (link.queued.size() + data.size() > m_limits.maxQueued)
    {
        link.slow = true;
        return false;
    }
    link.queued += data;
    return true;
}

void Pump::Admit(Id id)
{
    std::lock_guard<std::mutex> guard(m_lock);
    const auto found = m_links.find(id);
    if (found != m_links.end())
    {
        found->second->admitted = true;
    }
}

void Pump::Close(Id id)
{
    std::lock_guard<std::mutex> guard(m_lock);
    const auto found = m_links.find(id);
    if (found != m_links.end() && found->second->closeBy == 0)
    {
        found->second->closeBy = NowMs() + CloseWithinMs;
    }
}

void Pump::Refuse(const std::string& address, int milliseconds)
{
    std::lock_guard<std::mutex> guard(m_lock);
    m_refusedUntil[address] = NowMs() + milliseconds;
}

int Pump::Connections()
{
    std::lock_guard<std::mutex> guard(m_lock);
    return static_cast<int>(m_links.size());
}

void Pump::Drop(const std::shared_ptr<Link>& link, End why)
{
    {
        std::lock_guard<std::mutex> guard(m_lock);
        link->gone = true;
        m_links.erase(link->id);
    }
    Online::Close(link->socket);
    link->socket = NoSocket;
    if (m_handlers.closed)
    {
        m_handlers.closed(link->id, why);
    }
}

// Every connection waiting on the listener: taken, or closed at once when a limit says so (so a flood costs no more than its own sockets for a moment)
void Pump::TakeNew(int64_t now)
{
    for (int taken = 0; taken < 64; taken++)
    {
        std::string address;
        const SocketHandle socket = AcceptNow(m_listener, address);
        if (socket == NoSocket)
        {
            return;
        }
        auto link = std::make_shared<Link>();
        bool keep = true;
        {
            std::lock_guard<std::mutex> guard(m_lock);
            int fromAddress = 0;
            for (const auto& entry : m_links)
            {
                fromAddress += entry.second->address == address;
            }
            const auto refused = m_refusedUntil.find(address);
            if (refused != m_refusedUntil.end() && refused->second <= now)
            {
                m_refusedUntil.erase(refused);
            }
            keep = static_cast<int>(m_links.size()) < m_limits.maxConnections && fromAddress < m_limits.maxPerAddress && m_refusedUntil.count(address) == 0;
            if (keep)
            {
                link->id = m_nextId++;
                link->socket = socket;
                link->address = address;
                link->openedAt = link->heardAt = link->takenAt = now;
                m_links[link->id] = link;
            }
        }
        if (!keep)
        {
            Online::Close(socket);
            continue;
        }
        if (m_handlers.opened)
        {
            m_handlers.opened(link->id, address);
        }
    }
}

void Pump::Run()
{
    std::vector<std::shared_ptr<Link>> links;
    std::vector<PollItem> items;
    int64_t lastTick = NowMs(), listenAgainAt = 0;
    while (m_running)
    {
        // What each connection is waited on for: bytes from it always, room to send when something is queued for it
        links.clear();
        items.clear();
        {
            std::lock_guard<std::mutex> guard(m_lock);
            for (const auto& entry : m_links)
            {
                Link& link = *entry.second;
                link.sending += link.queued;
                link.queued.clear();
                links.push_back(entry.second);
            }
        }
        for (const auto& link : links)
        {
            PollItem item;
            item.socket = link->socket;
            item.read = true;
            item.write = !link->sending.empty();
            items.push_back(item);
        }
        int64_t now = NowMs();
        const bool listening = now >= listenAgainAt;
        if (listening)
        {
            PollItem item;
            item.socket = m_listener;
            item.read = true;
            items.push_back(item);
        }
        PollMany(items, PollMs);
        now = NowMs();
        if (listening && items.back().readable)
        {
            const int before = Connections();
            TakeNew(now);
            if (Connections() == before)
            {
                // Readable and nothing kept: the limits closed them, or no socket could be had (the file handles are used up). Either way the listener is left alone
                // for a moment, so a flood cannot keep this thread busy
                listenAgainAt = now + 100;
            }
        }
        for (size_t i = 0; i < links.size(); i++)
        {
            const std::shared_ptr<Link>& link = links[i];
            End why = End::Peer;
            bool drop = items[i].gone;
            if (!drop && items[i].readable)
            {
                size_t count = 0;
                const Now got = ReceiveSome(link->socket, link->unread, ReadAtOnce, count);
                if (got == Now::Gone)
                {
                    drop = true;
                }
                else if (got == Now::Some)
                {
                    link->heardAt = now;
                    if (m_handlers.received && !m_handlers.received(link->id, link->unread))
                    {
                        Close(link->id);
                    }
                    if (link->unread.size() > m_limits.maxUnread)
                    {
                        drop = true;
                        why = End::Server;
                    }
                }
            }
            if (drop)
            {
                Drop(link, why);
            }
        }
        if (now - lastTick >= TickMs)
        {
            lastTick = now;
            if (m_handlers.tick)
            {
                m_handlers.tick();
            }
        }
        // What the handlers queued goes out now (a relay's bytes do not wait for the next round), then the limits
        for (const auto& link : links)
        {
            if (link->socket == NoSocket)
            {
                continue;
            }
            bool admitted, slow;
            int64_t closeBy;
            {
                std::lock_guard<std::mutex> guard(m_lock);
                link->sending += link->queued;
                link->queued.clear();
                admitted = link->admitted;
                slow = link->slow;
                closeBy = link->closeBy;
            }
            bool gone = false;
            while (!link->sending.empty())
            {
                size_t count = 0;
                const Now sent = SendSome(link->socket, link->sending.data(), link->sending.size(), count);
                if (sent == Now::Some)
                {
                    link->sending.erase(0, count);
                    link->takenAt = now;
                    continue;
                }
                gone = sent == Now::Gone;
                break;
            }
            if (link->sending.empty())
            {
                link->takenAt = now;
            }
            if (gone)
            {
                Drop(link, End::Peer);
            }
            else if (slow || now - link->takenAt > m_limits.stallMs || link->sending.size() > m_limits.maxQueued)
            {
                Drop(link, End::Slow);
            }
            else if (closeBy != 0 && (link->sending.empty() || now >= closeBy))
            {
                Drop(link, End::Server);
            }
            else if (!admitted && now - link->openedAt > m_limits.loginMs)
            {
                Drop(link, End::LoginTime);
            }
            else if (admitted && m_limits.idleMs > 0 && now - link->heardAt > m_limits.idleMs)
            {
                Drop(link, End::Silent);
            }
        }
    }
    std::vector<std::shared_ptr<Link>> left;
    {
        std::lock_guard<std::mutex> guard(m_lock);
        for (const auto& entry : m_links)
        {
            left.push_back(entry.second);
        }
    }
    for (const auto& link : left)
    {
        Drop(link, End::Stopped);
    }
}
}
