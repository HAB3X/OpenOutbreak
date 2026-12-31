#include "saves.h"

#include "save_check.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>

namespace {
const QString stamp = QStringLiteral("yyyy-MM-dd HH.mm.ss");       // a name every system can store, and that sorts by time
const QString noBackUp = QStringLiteral("Couldn\u2019t Create Backup. Check disk space and folder permissions.");
const QString noRestore = QStringLiteral("Couldn\u2019t Restore Save."), noImport = QStringLiteral("Couldn\u2019t Import Save. Check disk space and folder permissions.");
const QString noCard = QStringLiteral("Not a PS2 Memory Card"), damagedCard = QStringLiteral("Memory Card Damaged");
constexpr char Automatic[] = " auto";                                   // after the date in the name of one that no player asked for
constexpr char UnfinishedCopy[] = ".being-made";

QList<QFileInfo> filesIn(const QString &folder) {
    QList<QFileInfo> files;
    for (QDirIterator all(folder, QDir::Files, QDirIterator::Subdirectories); all.hasNext();)
        files << all.nextFileInfo();
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.filePath() < b.filePath(); });
    return files;
}

QByteArray sumOf(const QString &folder) {
    QCryptographicHash sum(QCryptographicHash::Sha1);
    for (const QFileInfo &info : filesIn(folder)) {
        QFile file(info.filePath());
        sum.addData(QDir(folder).relativeFilePath(info.filePath()).toUtf8());
        if (!file.open(QIODevice::ReadOnly) || !sum.addData(&file))
            return {};                                 // never the same as anything
    }
    return sum.result();
}

bool writeFile(const QString &path, const QByteArray &bytes, const QDateTime &changed) {
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.flush())
        return false;
    file.setFileTime(changed.isValid() ? changed : QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    return true;
}

bool copyFolder(const QString &from, const QString &to) {
    QDir().mkpath(to);
    for (const QFileInfo &info : filesIn(from)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly) || !writeFile(QDir(to).filePath(QDir(from).relativeFilePath(info.filePath())), file.readAll(), info.lastModified()))
            return false;
    }
    return true;
}
}

SaveState Saves::state() const {
    SaveState state;
    for (const QFileInfo &file : filesIn(folder())) {
        state.there = true;
        state.size += file.size();
        state.changed = state.changed.isValid() ? std::max(state.changed, file.lastModified()) : file.lastModified();
    }
    return state;
}

QString Saves::folderOf(const BackUp &backUp) const {
    return m_home + QStringLiteral("/backups/") + backUp.when.toString(stamp) + (backUp.isPlayers ? QString() : QLatin1String(Automatic));
}

QList<BackUp> Saves::backUps() const {
    QList<BackUp> all;
    for (QString name : QDir(m_home + QStringLiteral("/backups")).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) {
        const bool isPlayers = !name.endsWith(QLatin1String(Automatic));
        if (!isPlayers)
            name.chop(qstrlen(Automatic));
        if (const QDateTime when = QDateTime::fromString(name, stamp); when.isValid())
            all << BackUp{when, isPlayers};
    }
    return all;
}

std::optional<BackUp> Saves::sameAsNow() const {
    const QByteArray now = sumOf(folder());
    for (const BackUp &backUp : backUps())
        if (!now.isEmpty() && sumOf(folderOf(backUp)) == now)
            return backUp;
    return {};
}

QString Saves::store(bool isPlayers, bool *isNew) {
    *isNew = false;
    if (!state().there)
        return {};
    if (const std::optional<BackUp> same = sameAsNow()) {
        const bool stays = same->isPlayers || !isPlayers;
        return stays || QDir().rename(folderOf(*same), folderOf({same->when, true})) ? QString() : noBackUp;
    }
    BackUp made{QDateTime::currentDateTime(), isPlayers};
    const QList<BackUp> all = backUps();
    const auto isTaken = [&made](const BackUp &other) { return other.when.toString(stamp) == made.when.toString(stamp); };
    while (std::any_of(all.begin(), all.end(), isTaken))           // two in one second
        made.when = made.when.addSecs(1);
    const QString unfinished = folderOf(made) + QLatin1String(UnfinishedCopy);
    QDir(unfinished).removeRecursively();
    if (!copyFolder(folder(), unfinished) || !QDir().rename(unfinished, folderOf(made))) {
        QDir(unfinished).removeRecursively();
        return noBackUp;
    }
    *isNew = true;
    return {};
}

QString Saves::backUpForPlayer(bool *isNew) { return store(true, isNew); }

QString Saves::backUpAroundGame() {
    bool isNew;
    if (const QString fault = store(false, &isNew); !fault.isEmpty())
        return fault;
    int automatic = 0;
    for (const BackUp &backUp : backUps())
        if (!backUp.isPlayers && ++automatic > MostAutomatic)
            QDir(folderOf(backUp)).removeRecursively();
    return {};
}

QString Saves::exchange(const QString &made, const QString &failure) {
    bool isNew;
    if (const QString fault = store(false, &isNew); !fault.isEmpty()) {
        QDir(made).removeRecursively();
        return fault;
    }
    const QString old = folder() + QStringLiteral(".old");
    QDir(old).removeRecursively();
    const bool hadSaves = QDir(folder()).exists();
    if ((hadSaves && !QDir().rename(folder(), old)) || !QDir().rename(made, folder())) {
        if (hadSaves && !QDir(folder()).exists())
            QDir().rename(old, folder());
        QDir(made).removeRecursively();
        return failure;
    }
    QDir(old).removeRecursively();
    return {};
}

QString Saves::putBack(const QDateTime &when) {
    const QString made = folder() + QLatin1String(UnfinishedCopy);
    QDir(made).removeRecursively();
    const QList<BackUp> all = backUps();
    const auto wanted = std::find_if(all.begin(), all.end(), [&when](const BackUp &backUp) { return backUp.when == when; });
    if (wanted == all.end())
        return noRestore;
    if (!copyFolder(folderOf(*wanted), made)) {
        QDir(made).removeRecursively();
        return noRestore;
    }
    return exchange(made, noRestore);
}

QString Saves::readCard(const QString &path, QList<CardSave> *found) const {
    const CardImage card(path);
    if (!card.isCard())
        return noCard;
    const auto all = card.saves(m_code);
    if (!all)
        return damagedCard;
    for (const CardSave &save : *all)
        switch (judge(save)) {
        case SaveVerdict::Sound: *found << save; break;
        case SaveVerdict::Damaged: return damagedCard;
        case SaveVerdict::NotASave: break;
        }
    return {};
}

QString Saves::look(const QString &cardImage, int *found) const {
    QList<CardSave> all;
    const QString fault = readCard(cardImage, &all);
    *found = fault.isEmpty() ? int(all.size()) : 0;
    return fault;
}

QString Saves::bringIn(const QString &cardImage, int *brought) {
    *brought = 0;
    QList<CardSave> all;
    if (const QString fault = readCard(cardImage, &all); !fault.isEmpty())
        return fault;
    const QString made = folder() + QLatin1String(UnfinishedCopy);
    QDir(made).removeRecursively();
    bool good = copyFolder(folder(), made);            // saves the card has not stay
    for (const CardSave &save : std::as_const(all)) {
        QDir(made + u'/' + save.name).removeRecursively();
        for (const CardFile &file : save.files)
            good = good && writeFile(made + u'/' + save.name + u'/' + file.name, file.bytes, file.changed);
        ++*brought;
    }
    if (*brought && good)
        return exchange(made, noImport);
    QDir(made).removeRecursively();
    return good ? QString() : noImport;
}
