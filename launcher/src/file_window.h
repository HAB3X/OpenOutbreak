// The system's own window for choosing a file, opened by SDL3: Qt's would bring all its button styles into the program.
#pragma once

#include <QObject>
#include <QString>

#include <functional>

enum class FileKind { Disc, Card };

// Calls `chosen` later, in the program's main thread: with a path, with nothing when the player chose none, or with why no window could be shown.
void showFileWindow(FileKind kind, QObject *context, std::function<void(const QString &path, const QString &fault)> chosen);
