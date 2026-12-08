// The OpenOutbreak room directory's messages (online_protocol.h)
#include "online_protocol.h"

#include <cctype>
#include <cstdlib>

#include <cstdlib>

namespace Online
{
namespace
{
const char* const File1Scenarios[] = {"Outbreak", "Below Freezing Point", "The Hive", "Hellfire", "Decisions, Decisions"};
const char* const File2Scenarios[] = {"Wild Things", "Underbelly", "Flashback", "Desperate Times", "End of the Road",
                                      "Elimination 1", "Elimination 2", "Elimination 3", "Showdown 1", "Showdown 2", "Showdown 3"};
constexpr int VirusMax = 5, DamageMax = 5, TimeMax = 4, OptionalMax = 15;

bool Plain(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == ':'; }

std::string Escape(const std::string& text)
{
    static const char* digits = "0123456789ABCDEF";
    std::string out;
    for (const char ch : text)
    {
        if (Plain(ch))
        {
            out += ch;
        }
        else
        {
            const auto byte = static_cast<unsigned char>(ch);
            out += '%';
            out += digits[byte >> 4];
            out += digits[byte & 15];
        }
    }
    return out;
}

int Hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool Unescape(const std::string& text, std::string& out)
{
    out.clear();
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] != '%')
        {
            out += text[i];
            continue;
        }
        if (i + 2 >= text.size())
        {
            return false;
        }
        const int hi = Hex(text[i + 1]), lo = Hex(text[i + 2]);
        if (hi < 0 || lo < 0)
        {
            return false;
        }
        out += static_cast<char>(hi * 16 + lo);
        i += 2;
    }
    return true;
}

// One number of a rules text ("v2"), the letter checked
bool Number(const std::string& part, char letter, int low, int high, int& value)
{
    if (part.size() < 2 || part[0] != letter)
    {
        return false;
    }
    char* end = nullptr;
    const long v = std::strtol(part.c_str() + 1, &end, 10);
    if (*end != '\0' || v < low || v > high)
    {
        return false;
    }
    value = static_cast<int>(v);
    return true;
}
}

const char* GameName(Game game) { return game == Game::File1 ? "file1" : "file2"; }

bool ParseGame(const std::string& text, Game& game)
{
    if (text == "file1" || text == "file2")
    {
        game = text == "file1" ? Game::File1 : Game::File2;
        return true;
    }
    return false;
}

int ScenarioCount(Game game) { return game == Game::File1 ? 5 : 11; }

const char* ScenarioName(Game game, int index)
{
    if (index < 0 || index >= ScenarioCount(game))
    {
        return "?";
    }
    return game == Game::File1 ? File1Scenarios[index] : File2Scenarios[index];
}

HostRules OriginalRules() { return HostRules{}; }

const char* DifficultyName(int difficulty)
{
    static const char* const names[] = {"Easy", "Normal", "Hard", "Very Hard", "Custom"};
    return difficulty >= 0 && difficulty < 5 ? names[difficulty] : "?";
}

// File 2's room-title presets (its network overlay, the strings at 0xAE498 on: EASY NORMAL HARD V.H. and the greetings)
const char* const Tones[] = {"None", "Anyone welcome", "Fastest clear", "Beginners wanted", "Intermediate wanted", "Advanced wanted", "Looking for SP", "Relaxed play", "First play"};
int ToneCount() { return static_cast<int>(sizeof(Tones) / sizeof(Tones[0])); }
const char* ToneName(int tone) { return tone >= 0 && tone < ToneCount() ? Tones[tone] : "?"; }

std::string EscapeText(const std::string& text) { return Escape(text); }
bool UnescapeText(const std::string& text, std::string& out) { return Unescape(text, out); }

std::string EncodeRules(const HostRules& rules)
{
    std::string out = "v" + std::to_string(rules.virus) + ",b" + std::to_string(rules.bite) + ",d" + std::to_string(rules.damage) + ",t" +
                      std::to_string(rules.time);
    if (rules.partner >= 0)
    {
        out += ",p" + std::to_string(rules.partner);
    }
    if (rules.inventory >= 0)
    {
        out += ",i" + std::to_string(rules.inventory);
    }
    return out;
}

bool ParseRules(const std::string& text, HostRules& rules)
{
    std::vector<std::string> parts;
    size_t start = 0;
    while (true)
    {
        const size_t comma = text.find(',', start);
        parts.push_back(text.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (comma == std::string::npos)
        {
            break;
        }
        start = comma + 1;
    }
    HostRules out;
    if (parts.size() < 4 || !Number(parts[0], 'v', 0, VirusMax, out.virus) || !Number(parts[1], 'b', 0, VirusMax, out.bite) ||
        !Number(parts[2], 'd', 0, DamageMax, out.damage) || !Number(parts[3], 't', 0, TimeMax, out.time))
    {
        return false;
    }
    for (size_t i = 4; i < parts.size(); i++)
    {
        if (!(Number(parts[i], 'p', 0, OptionalMax, out.partner) || Number(parts[i], 'i', 0, OptionalMax, out.inventory)))
        {
            return false;
        }
    }
    rules = out;
    return true;
}

HostRules EffectiveRules(const Room& room) { return room.ps2Players > 0 ? OriginalRules() : room.rules; }

std::string CheckName(const std::string& name)
{
    if (name.empty())
    {
        return "A name is needed";
    }
    if (static_cast<int>(name.size()) > MaxNameLength)
    {
        return "At most " + std::to_string(MaxNameLength) + " letters";
    }
    for (const char ch : name)
    {
        if (ch < 0x20 || ch > 0x7E)
        {
            return "Letters, digits and signs on the keyboard only";
        }
    }
    if (name.front() == ' ' || name.back() == ' ')
    {
        return "No space at either end";
    }
    return "";
}

const std::string* Message::Find(const std::string& key) const
{
    for (const auto& field : fields)
    {
        if (field.first == key)
        {
            return &field.second;
        }
    }
    return nullptr;
}

std::string Message::Get(const std::string& key, const std::string& fallback) const
{
    const std::string* found = Find(key);
    return found != nullptr ? *found : fallback;
}

int Message::GetInt(const std::string& key, int fallback) const
{
    const std::string* found = Find(key);
    if (found == nullptr || found->empty())
    {
        return fallback;
    }
    char* end = nullptr;
    const long v = std::strtol(found->c_str(), &end, 10);
    return *end == '\0' ? static_cast<int>(v) : fallback;
}

std::string Encode(const Message& message)
{
    std::string line = message.verb;
    for (const auto& field : message.fields)
    {
        line += ' ' + field.first + '=' + Escape(field.second);
    }
    return line + '\n';
}

bool Decode(const std::string& text, Message& message)
{
    std::string line = text;
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
    {
        line.pop_back();
    }
    if (line.empty())
    {
        return false;
    }
    Message out;
    size_t at = 0;
    bool first = true;
    while (at < line.size())
    {
        const size_t space = line.find(' ', at);
        const std::string token = line.substr(at, space == std::string::npos ? std::string::npos : space - at);
        at = space == std::string::npos ? line.size() : space + 1;
        if (token.empty())
        {
            return false;
        }
        if (first)
        {
            out.verb = token;
            first = false;
            continue;
        }
        const size_t equals = token.find('=');
        std::string value;
        if (equals == std::string::npos || equals == 0 || !Unescape(token.substr(equals + 1), value))
        {
            return false;
        }
        out.fields.emplace_back(token.substr(0, equals), value);
    }
    message = out;
    return true;
}

Message RoomMessage(const Room& room)
{
    Message m;
    m.verb = "ROOM";
    m.fields = {{"id", room.id},
                {"name", room.name},
                {"host", room.host},
                {"game", GameName(room.game)},
                {"scenario", std::to_string(room.scenario)},
                {"players", std::to_string(room.players)},
                {"max", std::to_string(room.maxPlayers)},
                {"locked", room.locked ? "1" : "0"},
                {"ps2", std::to_string(room.ps2Players)},
                {"ruleset", room.ruleSet},
                {"rules", EncodeRules(room.rules)},
                {"diff", std::to_string(room.difficulty)},
                {"inf", room.infinity ? "1" : "0"},
                {"night", room.nightmare ? "1" : "0"},
                {"tone", std::to_string(room.tone)},
                {"mode", std::to_string(room.mode)},
                {"seed", std::to_string(room.seed)},
                {"day", std::to_string(room.dailyDay)}};
    std::string members;
    for (const std::string& name : room.members)
    {
        members += (members.empty() ? "" : ",") + Escape(name);
    }
    m.fields.emplace_back("members", members);
    return m;
}

bool ParseRoom(const Message& message, Room& room)
{
    Room out;
    Game game;
    if (message.verb != "ROOM" || message.Find("id") == nullptr || message.Get("id").empty() || !ParseGame(message.Get("game"), game) ||
        !ParseRules(message.Get("rules"), out.rules))
    {
        return false;
    }
    out.game = game;
    out.id = message.Get("id");
    out.name = message.Get("name");
    out.host = message.Get("host");
    out.scenario = message.GetInt("scenario", -1);
    out.players = message.GetInt("players", -1);
    out.maxPlayers = message.GetInt("max", -1);
    out.ps2Players = message.GetInt("ps2", -1);
    out.locked = message.GetInt("locked", 0) != 0;
    out.difficulty = message.GetInt("diff", 1);
    out.infinity = message.GetInt("inf", 0) != 0;
    out.nightmare = message.GetInt("night", 0) != 0;
    out.tone = message.GetInt("tone", 0);
    out.mode = message.GetInt("mode", 0);
    out.ruleSet = message.Get("ruleset");
    out.seed = static_cast<uint32_t>(std::strtoul(message.Get("seed", "0").c_str(), nullptr, 10));
    out.dailyDay = static_cast<uint32_t>(std::strtoul(message.Get("day", "0").c_str(), nullptr, 10));
    // The names, each escaped (a comma in a name is %2C), the host first
    std::string names = message.Get("members");
    size_t from = 0;
    while (from <= names.size() && !names.empty())
    {
        const size_t comma = names.find(',', from);
        std::string name;
        if (!Unescape(names.substr(from, comma == std::string::npos ? std::string::npos : comma - from), name))
        {
            return false;
        }
        out.members.push_back(name);
        if (comma == std::string::npos)
        {
            break;
        }
        from = comma + 1;
    }
    if (out.scenario < 0 || out.scenario >= ScenarioCount(game) || out.players < 0 || out.maxPlayers < 2 || out.maxPlayers > 4 ||
        out.players > out.maxPlayers || out.ps2Players < 0 || out.ps2Players > out.players || out.difficulty < 0 || out.difficulty > 4 || out.tone < 0 ||
        out.tone >= ToneCount() || out.mode < 0 || out.mode > 1 || (game == Game::File1 && (out.nightmare || out.tone != 0)) || (game == Game::File2 && out.mode != 0))
    {
        return false;
    }
    room = out;
    return true;
}

Message ResultMessage(const RunResult& r)
{
    Message m;
    m.verb = "RESULT";
    m.fields = {{"player", r.player},
                {"game", GameName(r.game)},
                {"scenario", std::to_string(r.scenario)},
                {"diff", std::to_string(r.difficulty)},
                {"rules", EncodeRules(r.rules)},
                {"seed", std::to_string(r.seed)},
                {"day", std::to_string(r.dailyDay)},
                {"frames", std::to_string(r.frames)},
                {"replay", r.replayHash},
                {"replaybytes", std::to_string(r.replayBytes)}};
    return m;
}

bool ParseResult(const Message& message, RunResult& result)
{
    RunResult out;
    Game game;
    const std::string hash = message.Get("replay");
    if (message.verb != "RESULT" || !ParseGame(message.Get("game"), game) || !ParseRules(message.Get("rules"), out.rules) || !CheckName(message.Get("player")).empty())
    {
        return false;
    }
    for (char ch : hash)
    {
        if (!std::isxdigit(static_cast<unsigned char>(ch)))
        {
            return false;
        }
    }
    out.game = game;
    out.player = message.Get("player");
    out.scenario = message.GetInt("scenario", -1);
    out.difficulty = message.GetInt("diff", -1);
    out.seed = static_cast<uint32_t>(std::strtoul(message.Get("seed", "0").c_str(), nullptr, 10));
    out.dailyDay = static_cast<uint32_t>(std::strtoul(message.Get("day", "0").c_str(), nullptr, 10));
    out.frames = static_cast<uint32_t>(std::strtoul(message.Get("frames", "0").c_str(), nullptr, 10));
    out.replayBytes = static_cast<uint32_t>(std::strtoul(message.Get("replaybytes", "0").c_str(), nullptr, 10));
    out.replayHash = hash;
    if (out.scenario < 0 || out.scenario >= ScenarioCount(game) || out.difficulty < 0 || out.difficulty > 4 || out.frames == 0 ||
        (!hash.empty() && hash.size() != 64))
    {
        return false;
    }
    out.verified = false;
    result = out;
    return true;
}
}
