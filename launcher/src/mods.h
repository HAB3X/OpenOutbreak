// The player's mods: each in a folder of its own, and a list of them in mods.json, the uppermost first. Where two change the same thing the upper one counts.
#pragma once

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

struct ModModel {
    QString file;                         // in the mod's folder: models/0.nbd
    QString replaces;                     // P05_00.NBD
    QStringList canReplace;               // all of the disc's with a skeleton that fits, always in the same order
};

struct Mod {
    QString id, name;
    QString source;                       // what its file was called
    QByteArray content;                   // a sum: the same for the same mod again
    bool isOn = true;
    QSet<int> games;                      // 1, 2 or both
    QStringList textures;                 // names, as on the files in textures/
    int texturesSeen = 0;                 // in the archive; those that match nothing are left out
    QList<ModModel> models;
    qint64 size = 0;
};

class Mods {
public:
    explicit Mods(const QString &home) : m_home(home) {}      // the folder with mods.json and mods/

    QList<Mod> all() const;
    bool keep(const QList<Mod> &mods) const;
    QString folderOf(const QString &id) const { return m_home + QStringLiteral("/mods/") + id; }
    // `ready`: its folder, which is moved in place. `instead`: the id of one it takes the place of, with its name, order and choices, or nothing
    bool add(Mod mod, const QString &ready, const QString &instead) const;
    // The one that this is again: the same content, or a file of the same name for the same textures. Empty when there is none
    static QString twinOf(const QList<Mod> &mods, const Mod &mod);
    void clearUnfinished() const;                             // what a launcher that was closed has left behind
    bool remove(const QString &id) const;
    // The upper mods that take the place of something in this one, and whether of all of it
    struct Hidden { QStringList by; bool isWhole = false; };
    static Hidden hidden(const QList<Mod> &mods, const QString &id);
    // Writes what the game reads (platform/mods.h); empty when no mod is on
    QString writeList(int game) const;

private:
    QString m_home;
};
