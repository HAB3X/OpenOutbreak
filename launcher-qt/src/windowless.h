// The launcher without its window, for a program that starts the games itself (RecompLauncher: recomplauncher.json,
// docs/launcher.md):
//
//   --prepare --file1=DISC [--file2=DISC]   what the install wizard does with a disc: checks it, and makes the English patch
//                                           when it's due. Prints "progress FRACTION TEXT" lines; a disc that can't be used is
//                                           "wrong-input file1 REASON". Exit status 0 when the games are ready
//   --play --file1=DISC                     what the Play button does, and waits for the game: its exit status
//
// Without --prepare or --play nothing here runs.
#pragma once

#include "games.h"

#include <QList>
#include <QString>
#include <QStringList>

enum class WindowlessMode
{
    None,
    Prepare,
    Play,
};

struct GivenDisc
{
    Game game;
    QString path;
};

// The mode asked for (before the "--" that starts the game's own options)
WindowlessMode WindowlessModeOf(int argc, char** argv);
// --prepare, --play, --file1= and --file2= taken out of `arguments`, which are the launcher's usual ones then; the discs given
QList<GivenDisc> TakeDiscs(QStringList& arguments);
int RunPrepare(int argc, char** argv);
int RunPlay(int argc, char** argv);
