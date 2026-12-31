// Which disc an image holds, and whether it can be played. All that depends on a release is in one table in known_disc.cpp: a release that
// becomes playable is a changed row there.
#pragma once

#include <QSettings>
#include <QString>

struct DiscVerdict {
    enum Kind { Plays, KnownNotYet, Changed, NotComplete, OtherGame, NotAnImage, Gone };
    Kind kind = NotAnImage;
    int file = 0;             // 1 or 2 when it is one of the two games
    QString serial;           // SLPM-65428
    QString title, words;     // for the player: docs/LAUNCHER.md, "Words"
};

DiscVerdict identifyDisc(const QString &path);
// Keeps the place of a disc that plays
void rememberDisc(QSettings *store, const QString &path, const DiscVerdict &verdict);
