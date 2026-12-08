// Which game a disc image is, read by the launcher itself before any game program runs: the image opened as a PS2 disc (an
// .iso, a raw .bin or the .bin its .cue names), SYSTEM.CNF's boot program found, and that program's SHA-1 compared with the
// one each game is recompiled from. The games' own --disc-check compares only the program's size, which a fan translation
// keeps: the hash is what tells the original disc from a modified one.
#pragma once

#include "games.h"

#include <QString>
#include <QStringList>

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

// Disc images lying about: the .iso, .img and .cue files (and .bin files with no .cue beside them) under `folders`, down to
// `depth` folders deep, whose size (a .cue's .bin) is at least `minBytes`. A PS2 disc image is hundreds of megabytes; the
// wizard looks in the places people keep downloads and games and offers what it finds
QStringList FindDiscImages(const QStringList& folders, int depth, qint64 minBytes);
// The places the wizard looks (Downloads, Documents, Desktop, Movies, ~/Games, ~/ISOs)
QStringList UsualDiscFolders();
