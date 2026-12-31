// The system's own window for choosing a file, opened by SDL3: Qt's would bring all its button styles into the program.
#pragma once

#include <QObject>
#include <QStringList>

#include <functional>

enum class FileKind { Disc, Card };

// Calls `chosen` later, in the program's main thread: with the paths, none when the player chose nothing, or with why no window could be shown.
// Disc images can be chosen several at once, a card alone.
void showFileWindow(FileKind kind, QObject *context, std::function<void(const QStringList &paths, const QString &fault)> chosen);
