#include "finder.h"

#include "known_disc.h"

#include <QDir>
#include <QStandardPaths>

namespace {
constexpr int DeepestFolder = 3;
constexpr qint64 SmallestDisc = 400'000'000;
}

Finder::~Finder() {
    requestInterruption();
    wait();
}

QStringList Finder::usualFolders() {
    QStringList folders;
    for (const auto place : {QStandardPaths::DownloadLocation, QStandardPaths::DocumentsLocation, QStandardPaths::DesktopLocation, QStandardPaths::MoviesLocation})
        folders << QStandardPaths::writableLocation(place);
    folders << QDir::homePath() + QStringLiteral("/Games");
    folders.removeDuplicates();
    return folders;
}

bool Finder::mayBeADisc(const QString &name) {
    for (const char *end : {".iso", ".img", ".bin", ".cue"})
        if (name.endsWith(QLatin1String(end), Qt::CaseInsensitive))
            return true;
    return false;
}

void Finder::run() {
    QStringList folders = m_folders;
    for (int depth = 0; depth <= DeepestFolder; depth++) {
        QStringList below;
        for (const QString &folder : std::as_const(folders))
            for (const QFileInfo &entry : QDir(folder).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
                if (isInterruptionRequested())
                    return;
                if (entry.isDir()) {
                    if (!entry.isSymLink())            // it could lead back up
                        below << entry.filePath();
                } else if (mayBeADisc(entry.fileName()) && entry.size() >= SmallestDisc && identifyDisc(entry.filePath()).file) {
                    emit found(entry.filePath());
                }
            }
        folders = below;
    }
}
