// Which game a disc image is, read by the launcher itself before any game program runs: the image opened as a PS2 disc (an
// .iso, a raw .bin or the .bin its .cue names), SYSTEM.CNF's boot program found, and that program's SHA-1 compared with the
// one each game is recompiled from. The games' own --disc-check compares only the program's size, which a fan translation
// keeps: the hash is what tells the original disc from a modified one.
#pragma once

#include "games.h"

#include <QString>

struct DiscVerdict
{
    // The supported disc of `game`
    bool supported = false;
    // `game` is meaningful: the image boots one of the two games' programs (supported or not)
    bool recognised = false;
    Game game = Game::File1;
    // Supported: what it is ("Biohazard Outbreak File 2 (SLPM-65692, version 1.03)"); otherwise why it is refused, as a
    // sentence for the player
    QString text;
};

DiscVerdict IdentifyDisc(const QString& path);
