// The wire format of the game's own lobby protocol (the one both Outbreak discs speak to a lobby server on TCP 8200): a 12-byte header and a payload,
// all numbers big endian, and the text the client sends scrambled by a cipher that depends on the message's id. No sockets here: lobby_server.cpp
// is the server, and the tests build and read frames through this.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Lobby
{
using Bytes = std::vector<uint8_t>;

constexpr size_t HeaderBytes = 12;

// Who sent a frame, and what kind it is
enum Who : uint8_t { FromServer = 0x18, FromClient = 0x81, FromGameServer = 0x28, FromGameClient = 0x82 };
enum Kind : uint8_t { Query = 0x01, Tell = 0x02, Broadcast = 0x10 };

// The commands (the two discs share them; File 1's list differs by a few extras)
namespace Cmd
{
constexpr uint16_t ConnCheck = 0x6001, Unknown6002 = 0x6002, Logout = 0x6006, CheckRandom = 0x600E;
constexpr uint16_t Login = 0x6101, CheckVersion = 0x6103, EndOfLogin = 0x6104, IdHandlePairs = 0x6131, SelectHandle = 0x6132, Rankings = 0x6145,
                   MessageOfTheDay = 0x614C, PostGameInfo = 0x6138, Unknown6181 = 0x6181, CharacterStats = 0x6190, Timeouts = 0x61A0, Timeouts2 = 0x61A1;
constexpr uint16_t Heartbeat = 0x6202, AreaCount = 0x6203, AreaName = 0x6204, AreaPlayers = 0x6205, AreaStatus = 0x6206, AreaSelect = 0x6207,
                   AreaExit = 0x6209, AreaDescription = 0x620A, EnterAfterGame = 0x6210, LeaveAfterGame = 0x6211, AfterGamePlayers = 0x6212,
                   AfterGameStats = 0x6213, AfterGameLeft = 0x6214, AfterGameJoined = 0x6215;
constexpr uint16_t RoomCount = 0x6301, RoomName = 0x6302, RoomPlayers = 0x6303, RoomStatus = 0x6304, RoomEnter = 0x6305, Unknown6308 = 0x6308;
constexpr uint16_t SlotCount = 0x6401, SlotTitle = 0x6402, SlotPlayers = 0x6403, SlotStatus = 0x6404, SlotPassword = 0x6405, SlotJoin = 0x6406,
                   SlotCreate = 0x6407, SlotLeaveList = 0x6408, SlotTimer = 0x6409, PlayerStats = 0x640A, SlotAttributes = 0x640B, Unknown6412 = 0x6412;
constexpr uint16_t SlotCancel = 0x6501, SlotLeave = 0x6502, PlayerJoined = 0x6503, Unknown6504 = 0x6504, SlotCancelled = 0x6505, PlayerReady = 0x6506,
                   StartGame = 0x6508, SelectScenario = 0x6509, SlotScenario = 0x650A;
constexpr uint16_t Unknown6601 = 0x6601, Unknown6602 = 0x6602, RuleCount = 0x6603, RuleName = 0x6604, RuleAttributes = 0x6605, RuleValue = 0x6606,
                   RuleChoiceCount = 0x6607, ChoiceName = 0x6608, SlotName = 0x6609, SlotSetPassword = 0x660A, SetRule = 0x660B, Unknown660C = 0x660C,
                   ChoiceAttributes = 0x660E;
constexpr uint16_t ChatIn = 0x6701, ChatOut = 0x6702, CheckBuddy = 0x6703, PrivateMessage = 0x6704, PrivateMessageOut = 0x6705, BuddyList = 0x6707,
                   EventData = 0x670D, EventDataOut = 0x670E;
constexpr uint16_t GetInformation = 0x6801, Unknown6881 = 0x6881, Unknown6882 = 0x6882;
// OpenOutbreak's own commands (no original server knows them; a game of ours speaks them on a second connection of its own, "the control connection": its first
// frame is Hello with its session, which makes every game of that session one of ours and carries what an original lobby has no word for)
constexpr uint16_t Hello = 0x6FF0;          // a query: the session text; answered with 1
constexpr uint16_t PublishRules = 0x6FF1;   // a query from a host's control connection: his custom settings (one byte a row); answered with 1
constexpr uint16_t PlayRules = 0x6FF3;      // sent to a control connection when its game starts: the rules the game plays by
constexpr uint16_t ReadyMark = 0x6FF4;      // a query from a control connection: its player is ready (1) or no longer (0); answered with 1
constexpr uint16_t RoomMarks = 0x6FF5;      // sent to the control connections of a slot when its players or their ready marks change: a count, then for each player his number, his mark and his name
constexpr uint16_t GetReady = 0x6910, PlayerCount = 0x6911, PlayerNumber = 0x6912, PlayerStat = 0x6913, GameDifficulty = 0x6914, GameSession = 0x6915,
                   GameServerInfo = 0x6916, PlayerScore = 0x6917;
}

struct Frame
{
    uint8_t who = 0;
    uint8_t kind = 0;
    uint16_t cmd = 0;
    uint16_t id = 0;
    bool error = false;
    Bytes payload;
};

// A frame as bytes (the trailing three header bytes are FF, as the server's always were)
Bytes Encode(const Frame& frame);

// Takes the first whole frame off the front of `stream` into `out`: false while one is not all there yet. `bad` is set when the header cannot be one
bool Take(Bytes& stream, Frame& out, bool& bad);

// The scrambling of text in a payload: the same call scrambles and unscrambles. `id` is the frame's id (only its low byte matters)
void Scramble(uint8_t* data, size_t size, uint16_t id);

// Text as the game sends it: a 16-bit length (which counts a 16-bit sum), the sum, then the scrambled bytes. `Unpack` returns the text and sets `used`
// to the bytes taken (-1 if the payload is too short)
std::string Unpack(const Bytes& payload, size_t offset, uint16_t id, int& used);

// The session text of a login's ten digits (two groups of five, each the session's four digits plus the frame's id): "%04d%04d" of the two values
// less the id. The lobby and the game server send the same session, each in a frame of its own id
std::string DecodeSession(const uint8_t* digits, unsigned id);
Bytes Pack(const std::string& text, uint16_t id);

// Writers and readers for the payloads
void Put8(Bytes& out, unsigned v);
void Put16(Bytes& out, unsigned v);
void Put32(Bytes& out, uint32_t v);
void PutText16(Bytes& out, const std::string& text); // a 16-bit length, then the bytes
void PutBytes(Bytes& out, const Bytes& data);
unsigned Get16(const Bytes& in, size_t at);

// The time of day to the millisecond ("16:42:50.488"): the lobby, the game server and (with PS2_LOG_TIME) the games log with it, so their logs lay side by side
std::string TimeOfDay();
}
