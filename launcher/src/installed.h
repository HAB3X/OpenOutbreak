// The program's own folder, and taking a new version into its place. The new one is made whole beside it first, in a folder of our own; then swap/swap.c, a small program that
// runs while the launcher is closed, exchanges the two, starts the new one and takes the old one back when that does not come up.
//
//   Games/OpenOutbreak-Linux-arm64                 the program: on a Mac OpenOutbreak.app, else the folder with everything in it
//   Games/.OpenOutbreak-Linux-arm64.update         ours, on the same disk
//       download      the file from the releases page
//       app           the new version; after the exchange the old one
//       swap, plan    the small program, and what it has to do
//       started       the new version has come up
//       done          nothing more happens to `app`, so that all this can go
#pragma once

#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace installed {
struct Place {
    QString root;                             // what is exchanged
    QString program;                          // the launcher, as it is called from there
    QString work;                             // the folder of our own
};

// Where the launcher runs from. Nothing when it cannot be exchanged: no app or not a folder of a download, a place that may not be written, or one that belongs to more than us.
std::optional<Place> place();
bool makeWorkFolder(const Place &place);
// Unpacks work/download into work/app and looks at every file: only plain files and folders with plain names, and a whole program.
bool unpack(const Place &place, const std::function<bool()> &stops);
// What the player has put into the program's folder: a disc image perhaps. It moves along. Nothing when it would be in the new version's way.
std::optional<QStringList> playersOwn(const Place &place);
// Starts the small program, which waits until this one has ended. `options` are for the new version, or the old one when it comes back.
bool beginSwap(const Place &place, const QStringList &playersOwn, const QStringList &options);
void tellStarted(const Place &place);         // the new version has come up
void clearAway(const Place &place);           // our folder, when nobody needs it any more. It waits a little: for a thread

QStringList listOfFiles(const QString &folder);          // files.txt, which tools/downloads.py writes: every file of a version. Empty when there is none
QStringList notInList(const QString &folder, const QStringList &files);              // paths from there; a folder with nothing of ours in it is one of them
bool isPlainPath(const QString &path);
}
