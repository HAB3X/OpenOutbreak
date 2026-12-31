// Takes in a mod beside everything else the launcher does: finds out what is in a folder, an archive or a file, unpacks what belongs to the player's discs
// into a folder of its own and checks it. The launcher then puts it among the others. Nothing of a mod that fails stays.
#pragma once

#include "mods.h"

#include <QThread>

struct ArchiveFile;

struct DiscToMatch {
    int game;                             // 1 or 2
    QString image, mark, kept;            // contentsOf of disc_contents.h
};

// Characters are laid aside: docs/MODS.md. All there is for them stays, but none is taken in, and no page speaks of them.
constexpr bool TakesCharacters = false;

class ModAdder : public QThread {
    Q_OBJECT
public:
    ModAdder(const QString &source, const QString &home, const QList<DiscToMatch> &discs, QObject *parent = nullptr);
    ~ModAdder() override;

    // What its file is called, without its endings
    static QString nameOf(const QString &path);
    // Whether a file or folder that was dropped is meant as a mod, by its name alone
    static bool isMeant(const QString &path);
    static bool isWholeMod(const QString &path);              // no single picture, and no download that is not finished
    // Once it has finished: what went wrong, a title and more words, or the mod
    QString title() const { return m_title; }
    QString words() const { return m_words; }
    Mod mod() const { return m_mod; }
    QString ready() const { return m_home + QStringLiteral("/mods/.new-") + m_mod.id; }       // its folder, for Mods::add

signals:
    void progressed(double part);         // 0 to 1

protected:
    void run() override;

private:
    struct Found;
    bool fail(const QString &title, const QString &words = {});
    bool add(const QString &folder);
    bool look(Found *found);
    QString whyNothingFits(const QList<ArchiveFile> &files) const;
    bool bring(const Found &found, const QString &folder);
    bool sort(const Found &found, const QString &from, const QString &folder);
    void makePreview(const QString &folder) const;

    const QString m_source, m_home;
    const QList<DiscToMatch> m_discs;
    QString m_title, m_words;
    Mod m_mod;
};
