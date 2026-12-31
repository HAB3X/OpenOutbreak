// A file that starts one game at once: outbreak-launcher --play file1. It starts the launcher and not the game, so that it still works, or
// says why not, when the disc image has moved.
#pragma once

#include <QStringList>

// `options`: what this launcher itself was started with, when that was not the usual. Answers where the shortcut is, or nothing, with the reason in `fault`.
QString makeShortcut(const QString &folder, int file, const QStringList &options, QString *fault);
