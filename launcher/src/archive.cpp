#include "archive.h"

#include "console.h"

#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace {
// Every Mac and Windows 10 have the tar that also reads zip, 7z and rar. On Linux that one is called bsdtar and may be missing; the usual one reads tar only.
QString tar() {
#if defined(Q_OS_WINDOWS)
    return qEnvironmentVariable("SystemRoot") + QStringLiteral("/System32/tar.exe");
#elif defined(Q_OS_LINUX)
    if (const QString able = QStandardPaths::findExecutable(QStringLiteral("bsdtar")); !able.isEmpty())
        return able;
#endif
    return QStringLiteral("/usr/bin/tar");
}
constexpr int Look = 200;                      // milliseconds between two looks at how far it is

bool staysInside(const QString &path) {
    const QStringList parts = path.split(u'/');
    return !path.isEmpty() && !path.startsWith(u'/') && !path.contains(u'\\') && !path.contains(QChar(0)) && !path.contains(u'\n') && !parts.contains(QStringLiteral(".."));
}

void begin(QProcess &process, const QStringList &arguments) {
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("en_US.UTF-8"));       // or it writes other letters as numbers
    process.setProcessEnvironment(environment);
    withoutAConsole(process);
    process.start(tar(), arguments);
}

qint64 bytesIn(const QString &folder) {
    qint64 all = 0;
    for (QDirIterator files(folder, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories); files.hasNext();)
        all += files.nextFileInfo().size();
    return all;
}
}

std::optional<QList<ArchiveFile>> listArchive(const QString &archive, bool *isWhole, const std::function<bool()> &stops) {
    QProcess process;
    begin(process, {QStringLiteral("-tvf"), archive});
    while (!process.waitForFinished(Look))
        if (process.state() == QProcess::NotRunning || stops()) {
            process.kill();
            process.waitForFinished();
            return {};
        }
    // -rw-r--r--  0 0      0     1398256 Apr 26  2024 folder/name.dds
    static const QRegularExpression line(QStringLiteral("^-\\S+\\s+\\d+\\s+\\S+\\s+\\S+\\s+(\\d+)\\s+\\S+\\s+\\S+\\s+\\S+ (.+)$"));
    QList<ArchiveFile> files;
    for (const QString &text : QString::fromUtf8(process.readAllStandardOutput()).split(u'\n'))
        if (const auto found = line.match(text); found.hasMatch() && staysInside(found.captured(2)))
            files << ArchiveFile{found.captured(2), found.captured(1).toLongLong()};
    *isWhole = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    return *isWhole || !files.isEmpty() ? std::optional(files) : std::nullopt;
}

bool unpackArchive(const QString &archive, const QList<ArchiveFile> &files, const QString &folder, const std::function<bool(qint64)> &progress) {
    QTemporaryFile names;
    qint64 promised = 0;
    if (!names.open())
        return false;
    static const QRegularExpression special(QStringLiteral("([\\\\*?\\[\\]])"));            // tar takes the names for patterns
    for (const ArchiveFile &file : files) {
        names.write(QString(file.path).replace(special, QStringLiteral("\\\\1")).toUtf8() + '\0');
        promised += file.size;
    }
    names.close();
    QProcess process;
    begin(process, {QStringLiteral("-x"), QStringLiteral("--no-same-owner"), QStringLiteral("--no-same-permissions"), QStringLiteral("-f"), archive, QStringLiteral("-C"), folder,
                    QStringLiteral("--null"), QStringLiteral("-T"), names.fileName()});
    while (!process.waitForFinished(Look)) {
        const qint64 written = bytesIn(folder);
        if (process.state() == QProcess::NotRunning || written > promised || !progress(written)) {
            process.kill();
            process.waitForFinished();
            return false;
        }
    }
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 && bytesIn(folder) == promised;
}
