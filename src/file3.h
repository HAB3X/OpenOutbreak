// File 3's engine layer: the one registry of what the combined game holds, and the hooks that make File 2's program (the engine) take
// another game's scenario where it expects its own. docs/file3-architecture.md says what each piece is for.
//
// File 3 is File 2's program with File 1's scenarios laid into File 2's disc by tools/bh_file3_data.py (a runtime patch built from the
// player's two discs). Everything here is data first: config/file3.toml lists the scenarios, tools/bh_file3_registry.py writes them as
// tables, and the hooks below read the tables, so a new scenario (or a restored cut one) is a line in that file and its data.
// The hooks are also compiled into File 2's own program, where the registry is empty and each one hands straight on to the game's
// own function (File 2 behaves as it always did).
#pragma once

#include "ps2/recomp.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace File3
{
// Whose files, scripts and enemy code a scenario uses
enum class Source : uint8_t { File2, File1 };

struct Scenario
{
    uint16_t number;      // the game's own scenario (stage) number: no two scenarios of the two games share one
    Source source;
    const char* name;     // English title
    int archive;          // the id of its r<NNN>.afs in NETBIO00.DAT's table, and of its r<NNN>_h.bin (-1: File 2's own, the game finds them)
    int list;
};

// A room of a scenario (its file r<NNN><room><variant>.rdt)
struct RoomRef
{
    uint16_t scenario;
    uint8_t room;
    uint8_t variant;
    int32_t x, z;        // a place to stand in it (where a character comes in through a door that leads to it; 0, 0: none known)
    uint16_t turn;       // and the way he faces (65536 a full turn)
};

struct Registry
{
    const Scenario* scenarios;
    size_t count;
    const RoomRef* rooms = nullptr;      // every scenario's rooms, scenario by scenario
    size_t roomCount = 0;
};

// The registry this program has (File 2's has none)
void Use(const Registry& registry);
bool Active();
const Scenario* Find(uint16_t number);
// A scenario's rooms in order (room, then variant)
std::vector<RoomRef> RoomsOf(uint16_t scenario);
const Registry& Current();

// The room the characters start in, asked for by a screen of ours (the room browser): while the scenario loads, the game's set-up of each character (it copies
// the scenario's room into the character's) is given this room in place of the one the scenario's opening script chose. -1: the script's own
void RequestStartRoom(int room);
int RequestedStartRoom();

// The "Game rules" tab's rows (src/file3_rules.cpp), added once before the game starts; and what they say now
void AddRules();
// Whether File 1's enemy kinds that File 2 has no AI for run their carried AI (the row says File 1, or Per scenario in a scenario of File 1)
bool CarriedEnemiesRun();

// The id the game's archive lookup gives an added archive's name ("R001_AFS", "R001_H_BIN"), or -1
int ArchiveId(const std::string& name);
}
