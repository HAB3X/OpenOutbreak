// What a releases page has: which version is newer than this one, what is new in it, and which file is for this system. All of it comes from outside and is read with limits.
#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

// v0.5.0, v0.5.0-beta or v0.5.0-beta2. A stage comes before the version without one.
struct Version {
    int numbers[3] = {};
    QString stage;                            // beta, or nothing
    int stageNumber = 1;

    static std::optional<Version> read(const QString &tag);
    bool isNewerThan(const Version &other) const;           // never between two stages of different names
    QString words() const;                    // 0.5.0 beta 2, as the player sees it
};

struct Release {
    Version version;
    QString tag;
    QString notes;                            // plain text
    QString file;                             // the one for this system
    qint64 size = 0;
};

inline constexpr qint64 LargestDownload = 400'000'000;
QString systemsFile(const QString &tag);      // what tools/downloads.py calls the download for this system
// The newest one after `own` that has a file for this system. Nothing when there is none, or when the answer is not what it should be. Versions with a stage, and those that the page
// marks as early, are only for somebody who has one with a stage.
std::optional<Release> newestRelease(const QByteArray &answer, const Version &own);
std::optional<QByteArray> sumOf(const QByteArray &sums, const QString &file);        // out of SHA256SUMS.txt: 32 bytes
QString plainNotes(const QString &markdown);
