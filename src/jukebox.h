// The jukebox: the music of a room chosen from the disc's own tracks (its bgm.afs, the archive the game's music streams from). Two rows
// in the Sound tab (shown as Audio): "Music in this room" (kept for each room the player sets one for) and "Music in every room" (the
// fallback). Original is the game's own choice and the default; Silence plays nothing. A track the player picks starts at once when
// the settings close, and is what a room's script asks for from then on: the game's script op that plays music (and the request
// under it) is overridden, nothing else about the music changes (the menus', results' and online lobby's music stay the game's).
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace Jukebox
{
struct Layout
{
    const char* game;          // "file1" or "file2": the folder the room choices are kept under
    uint32_t optionsRecord;    // the game's options record (+0x1A the scenario, +0x1C the room, +0x3B nonzero while a game runs)
    uint32_t requestStream;    // request_stream_or_prior_transition(stream, track, partition)
    // The task list (a count, then the tasks' addresses) and the tasks that say what the game is doing: the game's own play, a
    // cutscene or movie, and the status screen. A track chosen in the settings is started only while the game is in plain play
    uint32_t taskCount, taskList, playTask, cutsceneTask, statusTask;
};
void Use(const Layout& layout);

// The rows (before the game starts) and, once the settings folder and the disc are known, the track list and the saved choices
void AddSettings();
void Prepare(const char* settingsDir);

// Each frame, before the game closes its frame (src/mods.cpp FrameEnd): a track chosen in the settings is started once the game is back in play
void Frame(Ps2Cpu* c);

// Overrides: the request for a stream's music (a0 the stream, a1 the track) and the script op that plays music (a0 the op's arguments)
void RequestStream(Ps2Cpu* c, Ps2Function original);
void ScriptMusic(Ps2Cpu* c, Ps2Function original);

// What the tracks are (for the checks in tests/): how many the choices hold, and the file number choice `i` plays (-1: none)
int TrackCount();
int TrackFile(int choice);
}
