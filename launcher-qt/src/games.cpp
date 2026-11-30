#include "games.h"

const std::array<GameInfo, 2>& AllGames()
{
    // The SHA-1s are the recompiler's: config/file1.toml and config/file2.toml, [executable] sha1
    static const std::array<GameInfo, 2> games = {{
        {Game::File1, "file1", "Biohazard Outbreak", "File 1", "SLPM-65428", "SLPM_654.28",
         "0211217647e5ad47aec97073feb8b8f9265d361b", "1.04", "biohazard-file1"},
        {Game::File2, "file2", "Biohazard Outbreak File 2", "File 2", "SLPM-65692", "SLPM_656.92",
         "5c82ff5cabe85ddea2a92fbd4e70cbe630dcaa9e", "1.03", "biohazard-file2"},
    }};
    return games;
}

const GameInfo& Info(Game game) { return AllGames()[static_cast<size_t>(game)]; }

bool GameFromId(const QString& id, Game& game)
{
    for (const GameInfo& info : AllGames())
    {
        if (id == QLatin1String(info.id))
        {
            game = info.game;
            return true;
        }
    }
    return false;
}
