// Several players on one computer. Each profile is a folder with file1 and file2 side by side, as DATA CONVERT needs them: saves, back-ups, settings and controls.
// The first is the player's folder itself, so nothing moves for those who played before there were profiles. The others are in profiles/. Their names are in
// profiles.json; a folder that is not in it counts all the same, under its own name.
#pragma once

#include <QList>
#include <QString>

struct Profile {
    QString name;
    QString folder;                       // in profiles/, and always the same; empty for the first
};

class Profiles {
public:
    enum { LongestName = 24 };
    explicit Profiles(const QString &home) : m_home(home) {}

    QList<Profile> all() const;           // never empty
    QString homeOf(const QString &folder) const { return folder.isEmpty() ? m_home : m_home + QStringLiteral("/profiles/") + folder; }
    QString freeName() const;             // Player 2
    // Each answers what went wrong, in words for the player, or nothing
    QString add(const QString &name, QString *folder) const;
    QString rename(const QString &folder, const QString &name) const;
    // Moves all of it to "Deleted Profiles", where it stays. The last one cannot go.
    QString remove(const QString &folder) const;

    // The name as a folder that Windows, a Mac and Linux can all keep, in any alphabet
    static QString safeFolder(const QString &name);

private:
    bool keep(const QList<Profile> &all) const;
    const QString m_home;
};
