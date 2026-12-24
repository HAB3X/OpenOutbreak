// Converted movies: the game's movies played from files the player made from their own disc (tools/convert_movies.py: AV1
// video, a fraction of the size) instead of the disc's MPEG files. One row on the Display tab, "Movie files": Disc (the
// default, and what the Original gate holds it at) or Converted. The row is only listed when the Movies folder holds a list.
//
// How it fits the game (the decompiled engine/movies/movie.c and CRI's mwsflsc.c):
//  - the game queues a movie by archive and file number (mwPlyEntryAfs), sets looping (mwPlySetLpFlg), starts the queue
//    (mwPlyStartSeamless) and may release it (mwPlyReleaseSeamless); each frame its update_movie asks the player for its
//    state and its next picture, uploads the picture and draws it; Movie_Destroy ends it (the skip buttons call that).
//  - here each queued movie is looked up by where it sits on the disc. When the Movies folder has its converted twin, the
//    runtime's player (ps2/movie.h) takes it and Sofdec is never told; update_movie's work is then done from that player,
//    with the game's own upload and draw. Everything else (when a movie starts, its sound, its subtitles, skipping, what
//    happens when it ends) is still the game's code, untouched.
//  - a movie with no converted twin, a file that fails to open, or the row on Disc: the game's own call goes through to
//    Sofdec exactly as before.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace ConvertedMovies
{
// Where the game keeps what this needs (each game's addresses, from the decompilation's symbol lists)
struct Layout
{
    const char* game;        // "file1" or "file2": the Movies folder's subfolder
    uint32_t movie;          // gMovie: the pointer to the game's movie record
    uint32_t frameNumber;    // the frame number the game keeps for its debug display (D_0023BD20)
    uint32_t preparing;      // the "movie is preparing" byte (D_003065CF)
    uint32_t frameMemory;    // one megabyte of the runtime's extra main memory, for the picture the game uploads
    Ps2Function fileRange;   // ADXF_GetFnameRangeEx(archive, file, name, &folder, &sector, &sectors)
    Ps2Function drawFrame;   // draw_movie_frame(picture, width, height)
    Ps2Function destroy;     // Movie_Destroy()
    Ps2Function entry;       // mwPlyEntryAfs as recompiled, for handing a list back to Sofdec
};
// Megabytes of extra main memory the picture needs (Ps2GameInfo::extraRamMb is raised by this much)
constexpr int FrameMemoryMb = 1;

// Before the game starts: the row, and the count of vertical blanks
void Use(const Layout& layout);
// The settings folder is known: the Movies folder's list is read
void Prepare();

// Overrides of CRI's player calls (a0 the player; then the archive and file, or the loop flag)
void EntryAfs(Ps2Cpu* c, Ps2Function original);
void StartAfs(Ps2Cpu* c, Ps2Function original);
void StartAfsLoop(Ps2Cpu* c, Ps2Function original);
void SetLoop(Ps2Cpu* c, Ps2Function original);
void StartSeamless(Ps2Cpu* c, Ps2Function original);
void ReleaseSeamless(Ps2Cpu* c, Ps2Function original);
// Overrides of the game's own movie functions
void Update(Ps2Cpu* c, Ps2Function original);
void Destroy(Ps2Cpu* c, Ps2Function original);
void StopPlayback(Ps2Cpu* c, Ps2Function original);
void StopAndSilence(Ps2Cpu* c, Ps2Function original);
}
