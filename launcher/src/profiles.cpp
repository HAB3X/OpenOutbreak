#include "profiles.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>

namespace {
const QString taken = QStringLiteral("Name Already Used"), noChange = QStringLiteral("Couldn\u2019t Save Profile. Check disk space and folder permissions.");

// Two that differ only in capitals, or in how an accent is put together, are the same folder on a Mac and on Windows
bool isSame(const QString &a, const QString &b) {
    return a.normalized(QString::NormalizationForm_KC).toCaseFolded() == b.normalized(QString::NormalizationForm_KC).toCaseFolded();
}

QString tidy(const QString &name) {
    QString made = name.simplified().normalized(QString::NormalizationForm_C).left(Profiles::LongestName);
    if (!made.isEmpty() && made.back().isHighSurrogate())          // half a letter
        made.chop(1);
    return made.trimmed();
}

bool isTaken(const QList<Profile> &all, const QString &name, const QString &but) {
    return std::any_of(all.begin(), all.end(), [&](const Profile &one) { return one.folder != but && isSame(one.name, name); });
}
}

QString Profiles::safeFolder(const QString &name) {
    static const QRegularExpression unfit(QStringLiteral("[<>:\"/\\\\|?*\\x{0}-\\x{1f}\\x{7f}]")), ends(QStringLiteral("^[. ]+|[. ]+$"));
    static const QRegularExpression ofWindows(QStringLiteral("^(con|prn|aux|nul|com[0-9]|lpt[0-9])(\\..*)?$"), QRegularExpression::CaseInsensitiveOption);
    QString made = tidy(name).replace(unfit, QStringLiteral("_")).remove(ends);
    if (made.isEmpty() || ofWindows.match(made).hasMatch())
        made.prepend(QStringLiteral("Player "));
    return made.trimmed();
}

QList<Profile> Profiles::all() const {
    QList<Profile> all;
    QFile file(m_home + QStringLiteral("/profiles.json"));
    const QJsonDocument kept = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()) : QJsonDocument();
    const QDir folders(m_home + QStringLiteral("/profiles"));
    const QStringList there = folders.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QJsonValue &value : kept.array()) {
        const Profile one{value[QStringLiteral("name")].toString(), value[QStringLiteral("folder")].toString()};
        if (!one.name.isEmpty() && (one.folder.isEmpty() || there.contains(one.folder)))
            all << one;
    }
    if (!kept.isArray())                                   // none yet, or damaged
        all << Profile{QStringLiteral("Player 1"), {}};
    for (const QString &folder : there)
        if (std::none_of(all.begin(), all.end(), [&folder](const Profile &one) { return one.folder == folder; }))
            all << Profile{folder, folder};
    if (all.isEmpty())
        all << Profile{QStringLiteral("Player 1"), {}};
    return all;
}

bool Profiles::keep(const QList<Profile> &all) const {
    QJsonArray list;
    for (const Profile &one : all)
        list << QJsonObject{{QStringLiteral("name"), one.name}, {QStringLiteral("folder"), one.folder}};
    QSaveFile file(m_home + QStringLiteral("/profiles.json"));
    return QDir().mkpath(m_home) && file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(list).toJson()) > 0 && file.commit();
}

QString Profiles::freeName() const {
    const QList<Profile> list = all();
    int number = int(list.size()) + 1;
    while (isTaken(list, QStringLiteral("Player %1").arg(number), QStringLiteral("/")))
        number++;
    return QStringLiteral("Player %1").arg(number);
}

QString Profiles::add(const QString &name, QString *folder) const {
    QList<Profile> list = all();
    const QString wanted = tidy(name);
    if (wanted.isEmpty() || isTaken(list, wanted, QStringLiteral("/")))        // no folder is called so: all are looked at
        return wanted.isEmpty() ? noChange : taken;
    const QDir folders(m_home + QStringLiteral("/profiles"));
    const QStringList there = folders.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    const QString base = safeFolder(wanted);
    QString made = base;
    for (int i = 2; std::any_of(there.begin(), there.end(), [&made](const QString &other) { return isSame(other, made); }); i++)
        made = QStringLiteral("%1 %2").arg(base).arg(i);
    if (!QDir().mkpath(folders.filePath(made)))
        return noChange;
    if (!keep(list << Profile{wanted, made})) {
        folders.rmdir(made);
        return noChange;
    }
    *folder = made;
    return {};
}

QString Profiles::rename(const QString &folder, const QString &name) const {
    QList<Profile> list = all();
    const QString wanted = tidy(name);
    if (wanted.isEmpty())
        return {};                                         // an empty field changes nothing
    if (isTaken(list, wanted, folder))
        return taken;
    for (Profile &one : list)
        if (one.folder == folder)
            one.name = wanted;
    return keep(list) ? QString() : noChange;
}

QString Profiles::remove(const QString &folder) const {
    const QString failure = QStringLiteral("Couldn\u2019t Delete Profile. Check disk space and folder permissions.");
    QList<Profile> list = all();
    const auto found = std::find_if(list.begin(), list.end(), [&folder](const Profile &one) { return one.folder == folder; });
    if (found == list.end() || list.size() < 2)
        return failure;
    const QString deleted = m_home + QStringLiteral("/Deleted Profiles/"), base = safeFolder(found->name) + QDateTime::currentDateTime().toString(QStringLiteral(" yyyy-MM-dd HH.mm.ss"));
    QString to = deleted + base;
    for (int i = 2; QFileInfo::exists(to); i++)
        to = deleted + QStringLiteral("%1 %2").arg(base).arg(i);
    // The list first: when a folder then does not move, it is put back as it was
    const QList<Profile> before = list;
    list.erase(found);
    if (!QDir().mkpath(folder.isEmpty() ? to : deleted) || !keep(list))
        return failure;
    bool good = true;
    if (folder.isEmpty()) {                                // the first shares its folder with the launcher's own files
        QStringList moved;
        for (const QString &part : {QStringLiteral("file1"), QStringLiteral("file2")})
            if (good && QFileInfo::exists(m_home + u'/' + part)) {
                good = QDir().rename(m_home + u'/' + part, to + u'/' + part);
                if (good)
                    moved << part;
            }
        for (const QString &part : std::as_const(moved))
            if (!good)
                QDir().rename(to + u'/' + part, m_home + u'/' + part);
    } else {
        good = QDir().rename(homeOf(folder), to);
    }
    if (good)
        return {};
    keep(before);
    return failure;
}
