// Fastest-clear rankings and the Daily Challenge (online_rankings.h)
#include "online_rankings.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace Online
{
namespace
{
constexpr size_t MaxReplayBytes = 4u << 20;
constexpr size_t BoardLength = 100;

uint32_t Rotr(uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }

// A number from a day: a few rounds of mixing, so the days' challenges do not follow one another
uint32_t Mix(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
}

std::string Sha256Hex(const std::string& data)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74,
        0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
        0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e,
        0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
        0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string msg = data;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56)
    {
        msg += '\0';
    }
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    for (int i = 7; i >= 0; i--)
    {
        msg += static_cast<char>((bits >> (8 * i)) & 0xFF);
    }
    for (size_t chunk = 0; chunk < msg.size(); chunk += 64)
    {
        uint32_t w[64];
        for (int i = 0; i < 16; i++)
        {
            const unsigned char* p = reinterpret_cast<const unsigned char*>(msg.data()) + chunk + static_cast<size_t>(i) * 4;
            w[i] = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
        }
        for (int i = 16; i < 64; i++)
        {
            const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++)
        {
            const uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + s1 + ch + k[i] + w[i];
            const uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = s0 + maj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    char out[65];
    for (int i = 0; i < 8; i++)
    {
        std::snprintf(out + i * 8, 9, "%08x", h[i]);
    }
    return out;
}

uint32_t TodayNumber() { return static_cast<uint32_t>(std::time(nullptr) / 86400); }

Daily DailyFor(uint32_t day, Game game)
{
    Daily d;
    d.day = day;
    d.game = game;
    const uint32_t a = Mix(day * 2 + (game == Game::File1 ? 1 : 2));
    d.scenario = static_cast<int>(a % static_cast<uint32_t>(ScenarioCount(game)));
    const uint32_t b = Mix(a ^ 0x5EEDu);
    d.seed = (Mix(b) & 0x7FFFFFFFu) | 1u;
    // A third of the days are on Custom numbers, the rest on one of the game's own levels
    if (b % 3 == 0)
    {
        d.difficulty = 4;
        const uint32_t c = Mix(b);
        d.rules.virus = static_cast<int>(1 + c % 4);          // x0.5 to x2
        d.rules.bite = static_cast<int>(1 + (c >> 4) % 4);
        d.rules.damage = static_cast<int>(1 + (c >> 8) % 4);  // x0.75 to x2
        d.rules.time = static_cast<int>(1 + (c >> 12) % 3);   // x0.75 to x1.5
    }
    else
    {
        d.difficulty = static_cast<int>(b % 4);
        d.rules = OriginalRules();
    }
    return d;
}

std::string Rankings::Key(Game game, int scenario, int difficulty) { return std::string(GameName(game)) + ":" + std::to_string(scenario) + ":" + std::to_string(difficulty); }

namespace
{
// A player's best only, the fastest first; returns the rank (1-based) of the player's entry, 0 when it did not make the board
int Insert(std::vector<Entry>& board, const Entry& entry)
{
    for (const Entry& e : board)
    {
        if (e.player == entry.player && e.frames <= entry.frames)
        {
            return 0;   // an equal or better time of the player's is there
        }
    }
    board.erase(std::remove_if(board.begin(), board.end(), [&](const Entry& e) { return e.player == entry.player; }), board.end());
    auto at = std::find_if(board.begin(), board.end(), [&](const Entry& e) { return e.frames > entry.frames; });
    const int rank = static_cast<int>(at - board.begin()) + 1;
    board.insert(at, entry);
    if (board.size() > BoardLength)
    {
        board.resize(BoardLength);
    }
    return rank <= static_cast<int>(board.size()) ? rank : 0;
}
}

Outcome Rankings::Submit(const RunResult& result, const std::string& replay)
{
    Outcome out;
    auto reject = [&](const std::string& why) {
        out.verdict = Verdict::Rejected;
        out.reason = why;
        return out;
    };
    if (result.frames == 0 || result.player.empty())
    {
        return reject("The result has no player or no time");
    }
    if (replay.empty() || replay.size() > MaxReplayBytes)
    {
        return reject("A clear needs its replay to rank (at most 4 MB)");
    }
    if (result.replayBytes != replay.size() || Sha256Hex(replay) != result.replayHash)
    {
        return reject("The replay is not the one the result names");
    }
    if (result.dailyDay != 0)
    {
        const uint32_t today = m_today();
        if (result.dailyDay != today)
        {
            return reject("That is not today's Daily Challenge");
        }
        const Daily daily = DailyFor(today, result.game);
        if (result.scenario != daily.scenario || result.difficulty != daily.difficulty || result.seed != daily.seed ||
            (daily.difficulty == 4 && !(result.rules == daily.rules)))
        {
            return reject("The run was not played with the Daily Challenge's scenario, level and seed");
        }
    }
    if (!m_verifier)
    {
        m_pending++;
        out.verdict = Verdict::Pending;
        out.reason = "Kept, not ranked: this server cannot replay runs yet";
        return out;
    }
    const Replayed replayed = m_verifier(result, replay);
    if (!replayed.ok)
    {
        return reject(replayed.reason.empty() ? "The replay does not play back" : replayed.reason);
    }
    if (replayed.frames != result.frames)
    {
        return reject("The replay reaches " + std::to_string(replayed.frames) + " frames, not the " + std::to_string(result.frames) + " the result says");
    }
    Entry entry{result.player, result.frames, result.replayHash, result.dailyDay};
    out.verdict = Verdict::Verified;
    out.rank = Insert(m_boards[Key(result.game, result.scenario, result.difficulty)], entry);
    if (result.dailyDay != 0)
    {
        out.rank = Insert(m_daily[std::to_string(result.dailyDay) + ":" + GameName(result.game)], entry);
    }
    return out;
}

std::vector<Entry> Rankings::Top(Game game, int scenario, int difficulty, size_t count) const
{
    auto it = m_boards.find(Key(game, scenario, difficulty));
    if (it == m_boards.end())
    {
        return {};
    }
    return std::vector<Entry>(it->second.begin(), it->second.begin() + static_cast<long>(std::min(count, it->second.size())));
}

std::vector<Entry> Rankings::DailyTop(uint32_t day, Game game, size_t count) const
{
    auto it = m_daily.find(std::to_string(day) + ":" + GameName(game));
    if (it == m_daily.end())
    {
        return {};
    }
    return std::vector<Entry>(it->second.begin(), it->second.begin() + static_cast<long>(std::min(count, it->second.size())));
}

std::string Rankings::Save() const
{
    std::ostringstream out;
    for (const auto& board : m_boards)
    {
        for (const Entry& e : board.second)
        {
            out << "board " << board.first << " " << EscapeText(e.player) << " " << e.frames << " " << e.replayHash << " " << e.day << "\n";
        }
    }
    for (const auto& board : m_daily)
    {
        for (const Entry& e : board.second)
        {
            out << "daily " << board.first << " " << EscapeText(e.player) << " " << e.frames << " " << e.replayHash << " " << e.day << "\n";
        }
    }
    return out.str();
}

bool Rankings::Load(const std::string& text)
{
    std::istringstream in(text);
    std::map<std::string, std::vector<Entry>> boards, daily;
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
        {
            continue;
        }
        std::istringstream fields(line);
        std::string kind, key, player, hash, plain;
        uint32_t frames = 0, day = 0;
        if (!(fields >> kind >> key >> player >> frames >> hash >> day) || (kind != "board" && kind != "daily") || !UnescapeText(player, plain))
        {
            return false;
        }
        (kind == "board" ? boards : daily)[key].push_back({plain, frames, hash, day});
    }
    m_boards = boards;
    m_daily = daily;
    return true;
}
}
