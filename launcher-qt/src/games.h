// The two games this launcher starts, as facts: their names, their programs, and the disc executables they are built from
#pragma once

#include <QString>
#include <array>

enum class Game
{
    File1,
    File2,
};

struct GameInfo
{
    Game game;
    const char* id;          // "file1": the tools' name for it (bh_build_patch.py GAME), the launcher's settings group
    const char* title;       // the game's own title
    const char* shortName;   // "File 1"
    const char* code;        // the disc's product code, "SLPM-65428"
    const char* executable;  // the disc's program, "SLPM_654.28": what SYSTEM.CNF boots
    const char* sha1;        // that program's SHA-1 on the supported disc (config/fileN.toml's [executable] sha1)
    const char* discVersion; // the supported disc's version (SYSTEM.CNF's VER)
    const char* program;     // the recompiled game's program, without the system's ".exe"
};

const std::array<GameInfo, 2>& AllGames();
const GameInfo& Info(Game game);
// The game named "file1" or "file2"; false when the name is neither
bool GameFromId(const QString& id, Game& game);
