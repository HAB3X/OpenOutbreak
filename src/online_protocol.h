// The OpenOutbreak room directory's messages and the data they carry (no sockets, no game memory: tests/online_protocol_test.cpp checks it).
//
// A server the player can play on is a DNS address the game's own network code is pointed at (obsrv.org's for the old PS2 Outbreak servers, an
// OpenOutbreak server's own otherwise: it answers DNAS, the browser and the lobby the way obsrv's does). An OpenOutbreak server also has a
// directory port (8700), which lists its rooms for the Host and Join screens and carries the host's rules to the players before the scenario
// loads. A server without the port (obsrv.org's) is a PS2 server: its rooms are the game's own lobby's, and the original rules apply.
//
// The directory speaks lines of text over TCP: a verb, then key=value pairs separated by spaces, values percent-escaped.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Online
{
constexpr int ProtocolVersion = 1;
constexpr int DirectoryPort = 8700;

enum class Game { File1, File2 };
const char* GameName(Game game);                     // "file1", "file2"
bool ParseGame(const std::string& text, Game& game);

// The scenarios a room can play, as each game's own select names them (the room's scenario is an index)
int ScenarioCount(Game game);
const char* ScenarioName(Game game, int index);

// The host's rules for the room: each is a choice number of the Difficulty rows (src/rules.cpp), as the rows list them. partner and inventory stay -1 (not
// set) until those rows exist
struct HostRules
{
    int virus = 2;
    int bite = 2;
    int damage = 2;
    int time = 2;
    int partner = -1;
    int inventory = -1;
    bool operator==(const HostRules&) const = default;
};
// The original game's rules: every row at x1
HostRules OriginalRules();
std::string EncodeRules(const HostRules& rules);                 // "v2,b2,d2,t2"
bool ParseRules(const std::string& text, HostRules& rules);      // false when a part is missing or out of range

struct Room
{
    std::string id;
    std::string name;
    std::string host;          // the host's username
    Game game = Game::File2;
    int scenario = 0;
    int players = 0;
    int maxPlayers = 4;
    bool locked = false;       // has a password
    int ps2Players = 0;        // players on the PS2 game's own rules: while there is one, the original rules apply
    std::string ruleSet;       // the host's named rule set, shown on the card ("" for none)
    std::vector<std::string> members;  // the OpenOutbreak players' names, the host first (PS2 players have no names here)
    // What the game's own lobby lets a room set (seen in the discs' data: docs/research/online-modes.md): carried and shown on the card; not acted on here
    int difficulty = 1;        // the game's own: 0 Easy, 1 Normal, 2 Hard, 3 Very Hard, 4 Custom (the four numbers above are the Custom ones)
    bool infinity = false;     // infinite ammo (the game's Infinity)
    bool nightmare = false;    // File 2's Nightmare
    int tone = 0;              // File 2's room-title presets, 0 none
    int mode = 0;              // File 1: 0 scenario mode, 1 free mode
    HostRules rules;
    // For rankings and the Daily Challenge (checked by replay, tools/replay_run.py): the seed everyone's run starts from (0: none, the game's own
    // random start), and the day of a Daily Challenge room (days since 1970-01-01; 0: not one)
    uint32_t seed = 0;
    uint32_t dailyDay = 0;
};

// A finished run offered for the rankings. It counts only when its replay (the recorded inputs, ps2-native-runtime/runtime/src/replay.cpp) plays back
// to the same result: the replay's file is named by its SHA-256 and sent with the result (not built yet); the server marks `verified` after replaying it
struct RunResult
{
    std::string player;
    Game game = Game::File2;
    int scenario = 0;
    int difficulty = 1;
    HostRules rules;
    uint32_t seed = 0;
    uint32_t dailyDay = 0;      // the Daily Challenge it was run for, 0 for a plain ranking
    uint32_t frames = 0;        // the clear time in frames (60 a second)
    std::string replayHash;     // 64 hex digits, "" while there is no replay
    uint32_t replayBytes = 0;
    bool verified = false;      // set by the server alone: never read from a player's message
};

// The names of the choices above
const char* DifficultyName(int difficulty);
int ToneCount();
const char* ToneName(int tone);

// The rules the room plays by: the host's, or the original's while a PS2 player is in it
HostRules EffectiveRules(const Room& room);

// A username the games' lobbies take: 1 to 8 printable ASCII characters (the game's font draws these), no space at either end. Empty text when it
// is fine, otherwise what is wrong, in words for the screen
constexpr int MaxNameLength = 8;
std::string CheckName(const std::string& name);

// --- the wire ---
// A name or a word inside a list field (a comma, a colon or a space in it written as %XX), and back
std::string EscapeText(const std::string& text);
bool UnescapeText(const std::string& text, std::string& out);
using Fields = std::vector<std::pair<std::string, std::string>>;
struct Message
{
    std::string verb;
    Fields fields;
    const std::string* Find(const std::string& key) const;
    std::string Get(const std::string& key, const std::string& fallback = "") const;
    int GetInt(const std::string& key, int fallback = 0) const;
};
// The longest line either side sends or takes (a connection that sends a longer one is closed). A RESULT's replay does not go in a line: the line says how long it is
// (`replaybytes`, at most MaxReplayBytes) and exactly that many bytes follow it, as they are
constexpr size_t MaxLineBytes = 8192;
constexpr size_t MaxReplayBytes = 4u << 20;
std::string Encode(const Message& message);                      // one line, ending in a newline
bool Decode(const std::string& line, Message& message);          // false for an empty or malformed line

Message RoomMessage(const Room& room);                           // verb "ROOM"
bool ParseRoom(const Message& message, Room& room);
Message ResultMessage(const RunResult& result);                    // verb "RESULT"
bool ParseResult(const Message& message, RunResult& result);       // `verified` is always false on a parsed message
}
