// ZIP, 7Z and RAR files, by the system's own tar (libarchive), which every Mac has. What is in them comes from strangers: only the files that are asked for come out,
// each a plain file, and the names that would lead out of the folder are never asked for.
#pragma once

#include <QList>
#include <QString>

#include <functional>
#include <optional>

struct ArchiveFile {
    QString path;
    qint64 size = 0;
};

// Its plain files. `isWhole` is false when the list ends early: the file is cut off or damaged. Nothing when it is no archive or `stops` says so.
std::optional<QList<ArchiveFile>> listArchive(const QString &archive, bool *isWhole, const std::function<bool()> &stops);
// Unpacks these into an empty folder. `progress` is told the bytes written so far, and stops the work when it answers false. More bytes than the list promised stop it too.
bool unpackArchive(const QString &archive, const QList<ArchiveFile> &files, const QString &folder, const std::function<bool(qint64)> &progress);
