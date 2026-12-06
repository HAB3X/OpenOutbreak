#include "cardimport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace
{
// The first bytes of every card the PS2's format made
const char CardFormatName[] = "Sony PS2 Memory Card Format ";
constexpr int CardFormatNameBytes = sizeof(CardFormatName) - 1;

// A name in `folder` for the card being replaced: the game's own ("port0 <date> <time>.ps2"); a second one in the same second
// gets a number so the first is never overwritten
QString BackupPath(const QDir& folder)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"));
    QString path = folder.filePath(QStringLiteral("port0 %1.ps2").arg(stamp));
    for (int n = 2; QFileInfo::exists(path); ++n)
    {
        path = folder.filePath(QStringLiteral("port0 %1 (%2).ps2").arg(stamp).arg(n));
    }
    return path;
}
}

QString CardImageProblem(const QString& file)
{
    QFile image(file);
    if (!image.exists())
    {
        return QStringLiteral("That file isn't there.");
    }
    if (image.size() != CardImageBytes)
    {
        return QStringLiteral("That isn't a memory card image the game can use: it is %1 bytes, and a card made by PCSX2 (a .ps2 "
                              "file) is %2.")
            .arg(image.size())
            .arg(CardImageBytes);
    }
    if (!image.open(QIODevice::ReadOnly))
    {
        return QStringLiteral("That file can't be read: %1").arg(image.errorString());
    }
    if (image.read(CardFormatNameBytes) != QByteArray(CardFormatName, CardFormatNameBytes))
    {
        return QStringLiteral("That file isn't a PS2 memory card: it doesn't start with the card format's name.");
    }
    return {};
}

bool ImportCard(const QString& file, const QString& settingsFolder, QString& error)
{
    error = CardImageProblem(file);
    if (!error.isEmpty())
    {
        return false;
    }
    const QDir cards(QDir(settingsFolder).filePath(QStringLiteral("memcards")));
    const QDir backups(cards.filePath(QStringLiteral("backups")));
    if (!QDir().mkpath(backups.path()))
    {
        error = QStringLiteral("The folder for the game's saves can't be made: %1").arg(QDir::toNativeSeparators(backups.path()));
        return false;
    }

    // The new card is copied beside the old one first, so a full disk or a lost folder stops the import before anything moves
    const QString card = cards.filePath(QStringLiteral("port0.ps2"));
    const QString incoming = cards.filePath(QStringLiteral("port0.ps2.importing"));
    QFile::remove(incoming);
    if (!QFile::copy(file, incoming))
    {
        error = QStringLiteral("The card can't be copied into the game's saves folder (is the disk full?).");
        return false;
    }

    QString backup;
    if (QFileInfo::exists(card))
    {
        backup = BackupPath(backups);
        if (!QFile::rename(card, backup))
        {
            QFile::remove(incoming);
            error = QStringLiteral("The game's current card can't be put in its backups folder, so nothing was changed.");
            return false;
        }
    }
    if (!QFile::rename(incoming, card))
    {
        // Put the old card back where the game looks for it
        if (!backup.isEmpty())
        {
            QFile::rename(backup, card);
        }
        QFile::remove(incoming);
        error = QStringLiteral("The new card can't be put in place, so nothing was changed.");
        return false;
    }
    return true;
}
