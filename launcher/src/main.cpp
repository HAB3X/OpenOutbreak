// Starts the launcher: reads the options, puts the parts together and shows launcher/qml/Main.qml.
#include "backdrop.h"
#include "device.h"
#include "events.h"
#include "launcher.h"
#include "reading.h"
#include "start_options.h"
#include "updater.h"

#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

#include <cstdio>
#include <cstring>

namespace {
// Leaving the launcher while a game runs would end the game; it leaves by itself when the game has ended. While mods are being added it asks once.
class StaysForTheGame : public QObject {
public:
    explicit StaysForTheGame(Launcher *launcher) : m_launcher(launcher) {}
    bool eventFilter(QObject *, QEvent *event) override {
        const bool stays = event->type() == QEvent::Quit && (m_launcher->running() || !m_launcher->mayClose());
        if (stays)
            event->ignore();
        return stays;
    }

private:
    Launcher *m_launcher;
};
}

int main(int count, char **arguments) {
    QElapsedTimer clock;
    clock.start();
    bool isTest = false, isByCard = false, isPreparing = false;
    for (int i = 1; i < count; i++) {
        isTest |= std::strcmp(arguments[i], "--events") == 0;
        isByCard |= std::strcmp(arguments[i], "--graphics-card") == 0;
        isPreparing |= std::strcmp(arguments[i], "--prepare") == 0;
    }
    if (isTest && isByCard) {                               // the window is made and never shown; the Mac is not told of a new program
        qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
    } else if (isTest) {                                    // before there is a window that could be seen
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_QUICK_BACKEND", "software");
    } else if (isPreparing) {                               // it must also work where there is no screen
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(count, arguments);
    QGuiApplication::setApplicationName(QStringLiteral("OpenOutbreak"));
    QGuiApplication::setApplicationVersion(QStringLiteral(LAUNCHER_VERSION));
    QGuiApplication::setQuitOnLastWindowClosed(false);      // the window is away while the game runs

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption data(QStringLiteral("data"), QStringLiteral("Keep settings, saves and back-ups in FOLDER."), QStringLiteral("FOLDER"),
                                  playersFolder());
#ifdef Q_OS_WINDOWS
    const QString end = QStringLiteral(".exe");
#else
    const QString end;
#endif
    const QCommandLineOption game(QStringLiteral("game"), QStringLiteral("File 1's program; without this, the one beside the launcher."), QStringLiteral("FILE"),
                                  QGuiApplication::applicationDirPath() + QStringLiteral("/outbreak") + end);
    const QCommandLineOption game2(QStringLiteral("game2"), QStringLiteral("The same for File 2."), QStringLiteral("FILE"), QGuiApplication::applicationDirPath() + QStringLiteral("/outbreak2") + end);
    const QCommandLineOption play(QStringLiteral("play"), QStringLiteral("Start file1 or file2 at once, and show the launcher only when that does not work. Instead of GAME, --file1=DISC or --file2=DISC."), QStringLiteral("GAME"));
    const QCommandLineOption profile(QStringLiteral("profile"), QStringLiteral("Use the saves, settings and controls of this profile, this time."), QStringLiteral("NAME"));
    const QCommandLineOption prepared(QStringLiteral("prepare"), QStringLiteral("Remember --file1=DISC and --file2=DISC, and end, without a window."));
    const QCommandLineOption disc1(QStringLiteral("file1"), QStringLiteral("For --play and --prepare: a disc image of File 1."), QStringLiteral("DISC"));
    const QCommandLineOption disc2(QStringLiteral("file2"), QStringLiteral("The same of File 2."), QStringLiteral("DISC"));
    const QCommandLineOption events(QStringLiteral("events"), QStringLiteral("Play a list of events without a window: docs/TESTING_LAUNCHER.md."), QStringLiteral("FILE"));
    const QCommandLineOption pictures(QStringLiteral("pictures"), QStringLiteral("Where the pictures of --events go."), QStringLiteral("FOLDER"), QStringLiteral("."));
    const QCommandLineOption card(QStringLiteral("graphics-card"), QStringLiteral("With --events: draw the pictures as a player's graphics card does."));
    const QCommandLineOption search(QStringLiteral("search"), QStringLiteral("Look for discs in FOLDER, not in the usual places."), QStringLiteral("FOLDER"));
    const QCommandLineOption desktop(QStringLiteral("desktop"), QStringLiteral("Put shortcuts and reports in FOLDER."), QStringLiteral("FOLDER"),
                                     QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
    const QCommandLineOption time(QStringLiteral("time"), QStringLiteral("Say how long the first picture took, and end."));
    const QCommandLineOption updated(QStringLiteral("updated"), QStringLiteral("The first start of a new version.")), notUpdated(QStringLiteral("not-updated"), QStringLiteral("The new version did not start, and this one is back."));
    parser.addOptions({updated, notUpdated, data, game, game2, play, profile, prepared, disc1, disc2, events, pictures, card, search, desktop, time});
    parser.addPositionalArgument(QStringLiteral("game-options"), QStringLiteral("After --: passed on to the game."), QStringLiteral("[-- OPTION...]"));
    const StartOptions start = readStart(QGuiApplication::arguments());
    parser.process(start.others);
    if (!start.fault.isEmpty()) {
        std::fprintf(stderr, "%s\n", start.fault.toUtf8().constData());
        return 2;
    }
    const bool isForGame = start.what == StartOptions::Play;

    // The game runs in a folder of its own, so a path must not depend on the present one
    const auto path = [&parser](const QCommandLineOption &option) { return QDir::current().absoluteFilePath(parser.value(option)); };
    QDir().mkpath(path(data));
    QStringList forShortcuts;
    for (const QCommandLineOption &option : {data, game, game2})
        if (parser.isSet(option) || (option.names() == data.names() && isFolderGiven()))
            forShortcuts << QStringLiteral("--") + option.names().first() << path(option);
    QSettings store(path(data) + QStringLiteral("/launcher.ini"), QSettings::IniFormat);
    if (start.what == StartOptions::Prepare)
        return prepare(start, &store);
    Launcher launcher({path(data), {path(game), path(game2)}, parser.positionalArguments(), parser.isSet(search) ? parser.values(search) : Finder::usualFolders(), path(desktop), forShortcuts}, &store);
    if (parser.isSet(profile) && !launcher.useProfile(parser.value(profile))) {
        std::fprintf(stderr, "there is no profile %s\n", parser.value(profile).toUtf8().constData());
        return 2;
    }
    // What stands before the options is for tests: the list that the next version plays
    QStringList forNextStart = forShortcuts;
#if LAUNCHER_TEST_UPDATES
    forNextStart = qEnvironmentVariable("OPENOUTBREAK_TEST_NEXT").split(u'|', Qt::SkipEmptyParts) + forNextStart;
#endif
    const std::optional<Version> own = Version::read(QStringLiteral("v" LAUNCHER_VERSION) + (*LAUNCHER_STAGE ? QStringLiteral("-" LAUNCHER_STAGE) : QString()));
    // A list plays without the network, but in a build that only asks the stand-in; whoever starts one game, or has the launcher from RecompLauncher, is not asked
    const bool looks = own && !isForGame && !parser.isSet(time) && !isFolderGiven() && (LAUNCHER_TEST_UPDATES || !isTest);
    Updater updater(own.value_or(Version()), {looks, forNextStart, [&launcher] { return !launcher.mayRestart(); }, [] { QGuiApplication::exit(0); }, [isTest](const QUrl &page) {
        if (isTest)
            std::printf("a page would open: %s\n", qPrintable(page.toString()));
        else
            QDesktopServices::openUrl(page);
    }}, &store);
    Reading reading(&store);
    Backdrop backdrop(&store);
    Device device;
    StaysForTheGame stays(&launcher);
    app.installEventFilter(&stays);
    for (const char *font : {"ArchivoNarrow-Variable", "BarlowCondensed-Bold"})
        if (QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/%1.ttf").arg(QLatin1String(font))) < 0)
            qFatal("the font %s is damaged", font);
    QGuiApplication::setFont(QFont(QStringLiteral("Archivo Narrow")));
    launcher.begin();
    if (isForGame)
        launcher.playDisc(start.file, start.discs[start.file - 1].isEmpty() ? QString() : QDir::current().absoluteFilePath(start.discs[start.file - 1]));

    Events player;
    if (isTest && !player.open(parser.value(events), parser.value(pictures)))
        return 2;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("launcher"), QVariant::fromValue(&launcher)}, {QStringLiteral("reading"), QVariant::fromValue(&reading)},
                                 {QStringLiteral("backdrop"), QVariant::fromValue(&backdrop)}, {QStringLiteral("device"), QVariant::fromValue(&device)}, {QStringLiteral("updater"), QVariant::fromValue(&updater)}, {QStringLiteral("ownFileList"), isTest}, {QStringLiteral("isNeverShown"), isTest && isByCard}, {QStringLiteral("isForGameOnly"), isForGame}});
    engine.loadFromModule("OpenOutbreak", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    device.setWindow(window);
    for (const auto change : {&Launcher::screenChanged, &Launcher::savesChanged, &Launcher::foundChanged, &Launcher::folderChanged, &Launcher::noticeChanged, &Launcher::discsChanged})
        QObject::connect(&launcher, change, &device, &Device::settle);
    QObject::connect(&reading, &Reading::changed, &device, &Device::settle);
    if (isForGame)
        QObject::connect(&launcher, &Launcher::runningChanged, &app, [&launcher] {
            if (!launcher.running() && launcher.happened().isEmpty())
                QGuiApplication::quit();
        });
    if (parser.isSet(updated)) {
        launcher.say(QStringLiteral("Updated to %1").arg(own.value_or(Version()).words()));
        QObject::connect(window, &QQuickWindow::frameSwapped, &updater, &Updater::cameUp, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    } else if (parser.isSet(notUpdated)) {
        launcher.say(QStringLiteral("Couldn\u2019t Update OpenOutbreak."));
        updater.notUpdated();
    }
    if (!isForGame && !parser.isSet(time))
        updater.begin(parser.isSet(updated));
    if (parser.isSet(time))
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&clock] {
            std::printf("first picture after %lld ms\n", clock.elapsed());
            QGuiApplication::exit(0);
        }, Qt::QueuedConnection);
    if (isTest) {
        device.setListensAlways();
        device.begin();
        player.begin(window, &launcher, &device);
    } else {
        QTimer::singleShot(0, &device, &Device::begin);
    }
    const int status = QGuiApplication::exec();
    if (isTest && !player.isFinished() && status == 0) {
        std::fprintf(stderr, "the launcher ended before the list did\n");
        return 1;
    }
    return status;
}
