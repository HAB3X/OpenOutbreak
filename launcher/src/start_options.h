// What the launcher is asked for when it starts, besides what QCommandLineParser reads. Other programs start it too: a desktop shortcut, and RecompLauncher,
// which installs ports of games and hands over the discs itself.
#pragma once

#include <QSettings>
#include <QString>
#include <QStringList>

struct StartOptions {
    enum What { Window, Play, Prepare };
    What what = Window;
    int file = 0;                 // to play: 1 or 2
    QString discs[2];             // of File 1 and File 2, where given
    QString fault;                // it was asked for something there is not
    QStringList others;           // all other arguments
};

// --play file1, --play --file1=DISC and --prepare --file1=DISC --file2=DISC. What follows -- is the game's.
StartOptions readStart(const QStringList &arguments);

// Where settings, saves and back-ups are when --data does not say. RecompLauncher names a folder of its own in RECOMPLAUNCHER_DATA.
QString playersFolder();
bool isFolderGiven();

// Remembers the discs, without a window, and prints how far it is in the words RecompLauncher reads. Answers the exit status.
int prepare(const StartOptions &start, QSettings *store);
