// The saves of one game: a folder as the game keeps it (platform/card_folder.h), and dated copies of it beside. What takes the place of
// the present saves is made whole first, and the present saves are always kept as a back-up before.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

struct CardSave;

struct SaveState {
    bool there = false;
    QDateTime changed;
    qint64 size = 0;
};

struct BackUp {
    QDateTime when;
    bool isPlayers = false;                      // made by the player, and never thrown away
};

class Saves {
public:
    enum { MostAutomatic = 10 };
    // `home` holds saves/ and backups/. A save on a card belongs to the game when its name starts with `code`.
    Saves(const QString &home, const QString &code) : m_home(home), m_code(code) {}

    QString folder() const { return m_home + QStringLiteral("/saves"); }
    SaveState state() const;
    QList<BackUp> backUps() const;               // the newest first; no two hold the same

    // Each answers what went wrong, in a sentence for the player, or nothing.
    QString backUpForPlayer(bool *isNew);        // one that is there already becomes the player's
    QString backUpAroundGame();                  // the only one that throws away: automatic back-ups after the last 10
    QString putBack(const QDateTime &when);
    // How many saves of this game a card has, and why they cannot be taken.
    QString look(const QString &cardImage, int *found) const;
    // Takes them. This and putBack keep what is here as a back-up before; the player has to be asked when state().there.
    QString bringIn(const QString &cardImage, int *brought);

private:
    QString folderOf(const BackUp &backUp) const;
    QString readCard(const QString &path, QList<CardSave> *found) const;       // sound saves of this game; a fault when any of its is not
    std::optional<BackUp> sameAsNow() const;
    QString store(bool isPlayers, bool *isNew);
    QString exchange(const QString &made, const QString &failure);       // makes the folder `made` the saves

    const QString m_home, m_code;
};
