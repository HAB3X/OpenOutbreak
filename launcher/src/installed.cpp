#include "installed.h"

#include "console.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QThread>

#include <QtCore/private/qzipreader_p.h>

#include <algorithm>

namespace {
constexpr qint64 LargestVersion = 1'500'000'000;          // unpacked
enum { MostFiles = 5000, Look = 50, ForgottenAfter = 600, ClearFor = 10'000 };            // milliseconds, seconds, milliseconds

#ifdef Q_OS_WINDOWS
const QString Swap = QStringLiteral("swap.exe");
#else
const QString Swap = QStringLiteral("swap");
#endif

QString swapIn(const QString &root, const QString &program) { return QFileInfo(root + u'/' + program).path() + u'/' + Swap; }

bool write(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.flush();
}

#ifndef Q_OS_LINUX
bool unpackZip(const QString &archive, const QString &folder, const std::function<bool()> &stops) {
    QZipReader zip(archive);
    qint64 all = 0;
    const QList<QZipReader::FileInfo> files = zip.fileInfoList();
    if (files.isEmpty() || files.size() > MostFiles)
        return false;
    for (const QZipReader::FileInfo &file : files) {
        const QString path = file.filePath.endsWith(u'/') ? file.filePath.chopped(1) : file.filePath;
        all += file.size;
        if (stops() || !installed::isPlainPath(path) || file.isSymLink || file.isDir == file.isFile || file.size < 0 || all > LargestVersion)
            return false;
        const QString to = folder + u'/' + path;
        if (file.isDir) {
            if (!QDir().mkpath(to))
                return false;
            continue;
        }
        const QByteArray bytes = zip.fileData(file.filePath);
        if (bytes.size() != file.size || QFileInfo::exists(to) || !QDir().mkpath(QFileInfo(to).path()) || !write(to, bytes))
            return false;
        const QFile::Permissions runs = file.permissions & QFile::ExeOwner ? QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther : QFile::Permissions();
        if (!QFile::setPermissions(to, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther | runs))
            return false;
    }
    return zip.status() == QZipReader::NoError;
}
#else
std::optional<QByteArray> tar(const QStringList &arguments, const std::function<bool()> &stops) {
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.start(QStandardPaths::findExecutable(QStringLiteral("tar")), arguments);
    while (!process.waitForFinished(Look))
        if (process.state() == QProcess::NotRunning || stops()) {
            process.kill();
            process.waitForFinished();
            return {};
        }
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 ? std::optional(process.readAllStandardOutput()) : std::nullopt;
}

// Every Linux has a tar, but not all the same one: the lists of all of them begin with a letter for the kind of file.
bool unpackTar(const QString &archive, const QString &folder, const std::function<bool()> &stops) {
    const std::optional<QByteArray> names = tar({QStringLiteral("-tzf"), archive}, stops), kinds = names ? tar({QStringLiteral("-tvzf"), archive}, stops) : std::nullopt;
    if (!names || !kinds || names->count('\n') > MostFiles || names->count('\n') != kinds->count('\n'))
        return false;
    for (const QByteArray &name : names->trimmed().split('\n'))
        if (const QString path = QString::fromUtf8(name); !installed::isPlainPath(path.endsWith(u'/') ? path.chopped(1) : path))
            return false;
    for (const QByteArray &line : kinds->trimmed().split('\n'))
        if (!line.startsWith('-') && !line.startsWith('d'))
            return false;
    return tar({QStringLiteral("-xzf"), archive, QStringLiteral("--no-same-owner"), QStringLiteral("-C"), folder}, stops).has_value();
}
#endif

// What really lies there now, whatever the archive said
bool isPlainFolder(const QString &folder) {
    qint64 all = 0;
    for (QDirIterator files(folder, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories); files.hasNext();) {
        const QFileInfo file = files.nextFileInfo();
        all += file.isDir() ? 0 : file.size();
        if (file.isSymLink() || (!file.isDir() && !file.isFile()) || all > LargestVersion)
            return false;
    }
    return true;
}

#ifndef Q_OS_MACOS
// Folders that are the player's, whatever lies in them
bool isSharedFolder(const QString &folder) {
    for (const auto kind : {QStandardPaths::HomeLocation, QStandardPaths::DesktopLocation, QStandardPaths::DownloadLocation, QStandardPaths::DocumentsLocation, QStandardPaths::MoviesLocation,
                            QStandardPaths::ApplicationsLocation})
        for (const QString &path : QStandardPaths::standardLocations(kind))
            if (QDir(path) == QDir(folder) || path.startsWith(folder + u'/'))
                return true;
    return QDir(folder).isRoot();
}
#endif
}

namespace installed {
bool isPlainPath(const QString &path) {
    static const QRegularExpression name(QStringLiteral("\\A[A-Za-z0-9_+-][A-Za-z0-9 ._+()-]*(?<![ .])\\z")), device(QStringLiteral("\\A(con|prn|aux|nul|com\\d|lpt\\d)(\\..*)?\\z"), QRegularExpression::CaseInsensitiveOption);
    for (const QString &part : path.split(u'/'))
        if (!name.match(part).hasMatch() || device.match(part).hasMatch())
            return false;
    return path.size() < 300;
}

std::optional<Place> place() {
    const QFileInfo launcher(QCoreApplication::applicationFilePath());
#ifdef Q_OS_MACOS
    const QString root = QDir::cleanPath(launcher.path() + QStringLiteral("/../.."));
    if (!root.endsWith(QLatin1String(".app")))
        return {};
#else
    const QString root = launcher.path();
    if (isSharedFolder(root) || listOfFiles(root).isEmpty())
        return {};
#endif
    const QFileInfo folder(root), around(folder.path());
    const Place place{root, launcher.filePath().mid(root.size() + 1), folder.path() + QStringLiteral("/.") + folder.fileName() + QStringLiteral(".update")};
    const bool can = QFileInfo(swapIn(root, place.program)).isFile() && !folder.isSymLink() && folder.isWritable() && around.isWritable() && !root.contains(u'\n');
    return can ? std::optional(place) : std::nullopt;
}

// Something of the player's can be left in there when the disk failed in the middle of an exchange. Then it stays.
static bool isOnlyOurs(const Place &place) {
    if (QFileInfo::exists(place.work + QStringLiteral("/aside")))
        return false;
#ifndef Q_OS_MACOS
    if (const QString app = place.work + QStringLiteral("/app"); QFileInfo::exists(app))
        return !listOfFiles(app).isEmpty() && notInList(app, listOfFiles(app)).isEmpty();
#endif
    return true;
}

bool makeWorkFolder(const Place &place) {
    return (!QFileInfo::exists(place.work) || (isOnlyOurs(place) && QDir(place.work).removeRecursively())) && QDir().mkdir(place.work);
}

bool unpack(const Place &place, const std::function<bool()> &stops) {
    const QString folder = place.work + QStringLiteral("/unpacked"), archive = place.work + QStringLiteral("/download"), app = place.work + QStringLiteral("/app");
#ifdef Q_OS_LINUX
    const bool isUnpacked = QDir().mkdir(folder) && unpackTar(archive, folder, stops);
#else
    const bool isUnpacked = QDir().mkdir(folder) && unpackZip(archive, folder, stops);
#endif
    if (!isUnpacked || !isPlainFolder(folder))
        return false;
    // One folder with everything; on a Mac the app, and beside it a file that the program does not need
#ifdef Q_OS_MACOS
    const QStringList found = QDir(folder).entryList({QStringLiteral("*.app")}, QDir::Dirs | QDir::NoDotAndDotDot);
#else
    const QStringList found = QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
#endif
    if (found.size() != 1 || !QDir().rename(folder + u'/' + found.first(), app))
        return false;
    for (const QString &file : {app + u'/' + place.program, swapIn(app, place.program)})
        if (!QFileInfo(file).isFile() || !QFileInfo(file).isExecutable())
            return false;
#ifndef Q_OS_MACOS
    const QStringList files = listOfFiles(app);
    if (files.isEmpty() || !notInList(app, files).isEmpty() || std::any_of(files.begin(), files.end(), [&app](const QString &file) { return !QFileInfo(app + u'/' + file).isFile(); }))
        return false;
#endif
    return QDir(folder).removeRecursively() && QFile::remove(archive);
}

QStringList listOfFiles(const QString &folder) {
    QFile file(folder + QStringLiteral("/files.txt"));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1'000'000)
        return {};
    QStringList files = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
    for (QString &path : files) {
        path = path.trimmed();
        if (!isPlainPath(path))
            return {};
    }
    return files;
}

QStringList notInList(const QString &folder, const QStringList &files) {
    QSet<QString> ours(files.begin(), files.end()), folders;
    for (const QString &file : files)
        for (qsizetype slash = file.lastIndexOf(u'/'); slash > 0; slash = file.lastIndexOf(u'/', slash - 1))
            folders << file.first(slash);
    QStringList others, waiting{QString()};
    while (!waiting.isEmpty()) {
        const QString in = waiting.takeFirst();
        for (const QFileInfo &entry : QDir(folder + u'/' + in).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
            const QString path = in + entry.fileName();
            if (entry.isDir() && !entry.isSymLink() && folders.contains(path))
                waiting << path + u'/';
            else if (!ours.contains(path))
                others << path;
        }
    }
    return others;
}

std::optional<QStringList> playersOwn([[maybe_unused]] const Place &place) {
#ifdef Q_OS_MACOS
    return QStringList();                     // nobody keeps things inside an app
#else
    const QStringList others = notInList(place.root, listOfFiles(place.root));
    for (const QString &path : others) {
        const QFileInfo to(place.work + QStringLiteral("/app/") + path);
        if (path.contains(u'\n') || to.exists() || to.isSymLink() || !QFileInfo(to.path()).isDir())
            return {};
    }
    return others;
#endif
}

bool beginSwap(const Place &place, const QStringList &playersOwn, const QStringList &options) {
    // The small program is this version's own, which has been tried; it cannot stay in the folder that it moves
    const QString program = place.work + u'/' + Swap;
    if (!QFile::copy(swapIn(place.root, place.program), program))
        return false;
    QStringList plan{QStringLiteral("wait %1").arg(QCoreApplication::applicationPid()), QStringLiteral("place ") + place.root, QStringLiteral("program ") + place.program};
    for (const QString &path : playersOwn)
        plan << QStringLiteral("keep ") + path;
    for (const QString &option : options) {
        if (option.contains(u'\n'))
            return false;
        plan << QStringLiteral("option ") + option;
    }
    if (!write(place.work + QStringLiteral("/plan"), plan.join(u'\n').toUtf8() + '\n'))
        return false;
    QProcess process;
    withoutAConsole(process);
    process.setProgram(program);
    process.setWorkingDirectory(place.work);
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    return process.startDetached();
}

void tellStarted(const Place &place) {
    if (QFileInfo::exists(place.work + QStringLiteral("/plan")))
        write(place.work + QStringLiteral("/started"), {});
}

void clearAway(const Place &place) {
    const QFileInfo plan(place.work + QStringLiteral("/plan"));
    const QString done = place.work + QStringLiteral("/done");
    const auto isFree = [&] { return !plan.exists() || QFileInfo::exists(done) || plan.lastModified().secsTo(QDateTime::currentDateTime()) > ForgottenAfter; };
    for (int waited = 0; waited < ClearFor && QFileInfo::exists(place.work); waited += Look) {
        if (isFree() && (!isOnlyOurs(place) || QDir(place.work).removeRecursively()))
            return;
        QThread::msleep(Look);                // the small program is about to end
    }
}
}
