#include "start_options.h"

#include "known_disc.h"

#include <QDir>
#include <QStandardPaths>

#include <cstdio>

StartOptions readStart(const QStringList &arguments) {
    StartOptions start;
    bool isNamed = false;                                  // --play file1, without a disc: the one that has been added
    for (qsizetype i = 0; i < arguments.size(); i++) {
        const QString &word = arguments[i];
        if (word == QLatin1String("--")) {
            start.others += arguments.mid(i);
            break;
        }
        if (word == QLatin1String("--prepare")) {
            start.what = StartOptions::Prepare;
        } else if (word == QLatin1String("--play")) {
            start.what = StartOptions::Play;
            if (i + 1 < arguments.size() && !arguments[i + 1].startsWith(u'-')) {
                const QString game = arguments[++i];
                start.file = game == QLatin1String("file1") ? 1 : game == QLatin1String("file2") ? 2 : 0;
                isNamed = true;
            }
        } else if (word.startsWith(QLatin1String("--file1=")) || word.startsWith(QLatin1String("--file2="))) {
            start.discs[word[6] == u'2'] = word.mid(8);    // nothing after the = when the player has no such disc
        } else {
            start.others << word;
        }
    }
    if (start.what == StartOptions::Play && !isNamed)
        start.file = start.discs[0].isEmpty() == start.discs[1].isEmpty() ? 0 : start.discs[0].isEmpty() ? 2 : 1;
    if (start.what == StartOptions::Play && !start.file)
        start.fault = QStringLiteral("--play starts one game: file1, file2, --file1=DISC or --file2=DISC");
    if (start.what == StartOptions::Prepare && start.discs[0].isEmpty() && start.discs[1].isEmpty())
        start.fault = QStringLiteral("--prepare needs a disc image: --file1=DISC or --file2=DISC");
    return start;
}

bool isFolderGiven() { return !qEnvironmentVariableIsEmpty("RECOMPLAUNCHER_DATA"); }

QString playersFolder() {
    if (isFolderGiven())
        return QDir::fromNativeSeparators(qEnvironmentVariable("RECOMPLAUNCHER_DATA"));
#ifdef Q_OS_WINDOWS
    // Qt's own answer is a folder that does not follow the player to another computer of the same network
    if (const QString roaming = qEnvironmentVariable("APPDATA"); !roaming.isEmpty())
        return QDir::fromNativeSeparators(roaming) + QStringLiteral("/OpenOutbreak");
#endif
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/OpenOutbreak");
}

int prepare(const StartOptions &start, QSettings *store) {
    const auto say = [](const QString &line) {
        std::printf("%s\n", line.toUtf8().constData());
        std::fflush(stdout);
    };
    const int all = !start.discs[0].isEmpty() + !start.discs[1].isEmpty();
    int done = 0;
    for (int file = 1; file <= 2; file++) {
        if (start.discs[file - 1].isEmpty())
            continue;
        say(QStringLiteral("progress %1 Checking the disc image of File %2").arg(double(done++) / all, 0, 'f', 2).arg(file));
        const QString path = QDir::current().absoluteFilePath(start.discs[file - 1]);
        const DiscVerdict verdict = identifyDisc(path);
        const QString wrong = verdict.kind != DiscVerdict::Plays ? verdict.title + QStringLiteral(". ") + verdict.words
                              : verdict.file != file             ? QStringLiteral("This is the disc of File %1.").arg(verdict.file)
                                                                 : QString();
        if (!wrong.isEmpty()) {
            say(QStringLiteral("wrong-input file%1 %2").arg(file).arg(wrong.simplified()));
            return 1;
        }
        rememberDisc(store, path, verdict);
    }
    store->sync();
    if (store->status() != QSettings::NoError) {
        say(QStringLiteral("The settings can't be written: %1").arg(store->fileName()));
        return 1;
    }
    say(QStringLiteral("progress 1.00 Ready to play"));
    return 0;
}
