#include "windowless.h"

#include "disc.h"
#include "layout.h"
#include "programs.h"
#include "starter.h"
#include "store.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QLockFile>
#include <QProcess>
#include <QProgressDialog>

#include <cstdio>
#include <cstring>
#include <memory>

namespace
{
constexpr int PythonTimeoutMs = 60000;

void Print(const QString& line)
{
    std::fprintf(stdout, "%s\n", line.toUtf8().constData());
    std::fflush(stdout);
}

int Fail(const QString& reason)
{
    Print(reason);
    return 1;
}

void PrintProgress(double fraction, const QString& text)
{
    Print(QStringLiteral("progress %1 %2").arg(fraction, 0, 'f', 2).arg(text));
}

// The disc checked as the wizard checks it: by the launcher, then by the game, which writes its keys' defaults (the patch's
// key caps are drawn from them) and says its settings folder. Empty when it's good; otherwise why not, with `wrongDisc` set
// when it's the disc's fault (not the game's program that didn't run)
QString CheckDisc(const GamePrograms& programs, const GivenDisc& disc, Installation& installation, bool& wrongDisc)
{
    wrongDisc = true;
    const DiscVerdict verdict = IdentifyDisc(disc.path);
    if (!verdict.supported)
    {
        return verdict.text;
    }
    if (verdict.game != disc.game)
    {
        return QStringLiteral("This is %1 Choose your disc image of %2 (%3).")
            .arg(verdict.text, QLatin1String(Info(disc.game).title), QLatin1String(Info(disc.game).code));
    }
    wrongDisc = false;
    installation.disc = disc.path;
    QString error;
    return programs.CheckDisc(disc.game, disc.path, installation.settingsFolder, error) ? QString() : error;
}

// One patch builder at a time in a settings folder. The lock is the system's, so one left by a run that was stopped holds
// nobody up
std::unique_ptr<QLockFile> LockPatch(const Installation& installation)
{
    auto lock = std::make_unique<QLockFile>(QDir(installation.settingsFolder).filePath(QStringLiteral("english-patch.lock")));
    if (!lock->tryLock())
    {
        return nullptr;
    }
    // What a stopped run left half made
    QFile::remove(GameStarter::EnglishPatchPath(installation) + QStringLiteral(".new"));
    return lock;
}

// Whether the Python that makes the patch has what it needs: on Linux it's the system's
bool PythonReady(const Layout& layout)
{
    QProcessEnvironment environment = layout.pythonEnvironment;
    environment.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));
    QProcess python;
    python.setProcessEnvironment(environment);
    python.start(layout.python, layout.pythonOptions + QStringList{QStringLiteral("-c"), QStringLiteral("import PIL, numpy")});
    if (!python.waitForFinished(PythonTimeoutMs))
    {
        python.kill();
        python.waitForFinished();
        return false;
    }
    return python.exitStatus() == QProcess::NormalExit && python.exitCode() == 0;
}

// The game's own Language setting (its Language tab) is Japanese: it's played without the patch
bool PlayedInJapanese(const GamePrograms& programs, Game game)
{
    GameMenu menu(programs, game);
    QString error;
    const MenuPage* page = menu.Load(error) ? menu.Page(QStringLiteral("Language")) : nullptr;
    if (page != nullptr)
    {
        for (const MenuRow& row : page->rows)
        {
            if (row.label == QLatin1String("Language"))
            {
                return row.value == 1;
            }
        }
    }
    return false;
}

const char* const Busy = "The English patch is already being made. Wait for it to finish, then try again.";
}

WindowlessMode WindowlessModeOf(int argc, char** argv)
{
    for (int i = 1; i < argc && std::strcmp(argv[i], "--") != 0; i++)
    {
        if (std::strcmp(argv[i], "--prepare") == 0)
        {
            return WindowlessMode::Prepare;
        }
        if (std::strcmp(argv[i], "--play") == 0)
        {
            return WindowlessMode::Play;
        }
    }
    return WindowlessMode::None;
}

QList<GivenDisc> TakeDiscs(QStringList& arguments)
{
    QList<GivenDisc> discs;
    QStringList others;
    for (int i = 0; i < arguments.size(); i++)
    {
        const QString& a = arguments[i];
        if (a == QLatin1String("--"))
        {
            others += arguments.mid(i);
            break;
        }
        bool taken = a == QLatin1String("--prepare") || a == QLatin1String("--play");
        for (const GameInfo& info : AllGames())
        {
            const QString option = QStringLiteral("--%1=").arg(QLatin1String(info.id));
            if (a.startsWith(option))
            {
                taken = true;
                if (a.size() > option.size())
                {
                    discs << GivenDisc{info.game, a.mid(option.size())};
                }
            }
        }
        if (!taken)
        {
            others << a;
        }
    }
    arguments = others;
    return discs;
}

int RunPrepare(int argc, char** argv)
{
    QCoreApplication application(argc, argv);
    QStringList arguments = QCoreApplication::arguments();
    const QList<GivenDisc> discs = TakeDiscs(arguments);
    Layout layout;
    QString error;
    if (!LayoutFromArguments(arguments, layout, error))
    {
        Print(error);
        return 2;
    }
    if (discs.isEmpty())
    {
        Print(QStringLiteral("No disc image was given: --file1=DISC or --file2=DISC."));
        return 2;
    }
    const GamePrograms programs(layout);
    Store store(layout.launcherFolder);
    QDir(layout.launcherFolder).mkpath(QStringLiteral("Packs")); // where the games look for content packs
    bool made = false;
    for (int i = 0; i < discs.size(); i++)
    {
        const GameInfo& info = Info(discs[i].game);
        const auto progress = [&](double fraction, const QString& step) {
            PrintProgress((i + fraction) / discs.size(), step);
        };
        if (!layout.HasProgram(discs[i].game))
        {
            return Fail(QStringLiteral("%1's program isn't in %2.")
                            .arg(QLatin1String(info.title), QDir::toNativeSeparators(layout.gamesFolder)));
        }
        progress(0, QStringLiteral("Checking your disc image"));
        Installation installation = store.Installed(discs[i].game).value_or(Installation());
        bool wrongDisc = false;
        if (const QString problem = CheckDisc(programs, discs[i], installation, wrongDisc); !problem.isEmpty())
        {
            return Fail(wrongDisc ? QStringLiteral("wrong-input %1 %2").arg(QLatin1String(info.id), problem.simplified())
                                  : problem);
        }
        const std::unique_ptr<QLockFile> lock = LockPatch(installation);
        if (!lock)
        {
            return Fail(QLatin1String(Busy));
        }
        if (GameStarter::EnglishPatchDue(layout, installation))
        {
            if (!PythonReady(layout))
            {
                return Fail(QStringLiteral("The English patch is made with Python 3, Pillow and NumPy, and %1 can't start or "
                                           "doesn't have them.\nInstall them, then set the game up again (Debian and Ubuntu: "
                                           "sudo apt install python3 python3-pil python3-numpy).")
                                .arg(layout.python));
            }
            GameStarter starter(layout, programs);
            QEventLoop loop;
            QString failure, last;
            QObject::connect(&starter, &GameStarter::Progress, &loop, [&](double fraction, const QString& step) {
                const QString now = QString::number(fraction) + step;
                if (now != last)
                {
                    last = now;
                    progress(fraction, step);
                }
            });
            QObject::connect(&starter, &GameStarter::PatchReady, &loop, &QEventLoop::quit);
            QObject::connect(&starter, &GameStarter::Failed, &loop, [&](const QString& message) {
                failure = message;
                loop.exit(1);
            });
            // (queued: a failure at once must find the loop running)
            QMetaObject::invokeMethod(
                &starter, [&] { starter.MakeEnglishPatch(discs[i].game, installation); }, Qt::QueuedConnection);
            if (loop.exec() != 0)
            {
                return Fail(failure);
            }
            made = true;
        }
        store.SetInstalled(discs[i].game, installation);
        store.SetLastGame(discs[i].game);
    }
    PrintProgress(1, made ? QStringLiteral("Ready to play") : QStringLiteral("Already built"));
    return 0;
}

int RunPlay(int argc, char** argv)
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("OpenOutbreak"));
    QStringList arguments = QApplication::arguments();
    const QList<GivenDisc> discs = TakeDiscs(arguments);
    Layout layout;
    QString error;
    if (!LayoutFromArguments(arguments, layout, error))
    {
        Print(error);
        return 2;
    }
    if (discs.size() != 1)
    {
        Print(QStringLiteral("--play starts one game: give --file1=DISC or --file2=DISC."));
        return 2;
    }
    const Game game = discs[0].game;
    const GamePrograms programs(layout);
    const Store store(layout.launcherFolder);
    Installation installation;
    bool wrongDisc = false;
    if (const QString problem = CheckDisc(programs, discs[0], installation, wrongDisc); !problem.isEmpty())
    {
        return Fail(problem);
    }
    std::unique_ptr<QLockFile> lock;
    std::unique_ptr<QProgressDialog> dialog;
    if (GameStarter::EnglishPatchDue(layout, installation))
    {
        if (PlayedInJapanese(programs, game))
        {
            installation.language = Language::Japanese;
        }
        else
        {
            // New keys, usually: the patch's pictures show them. It takes up to a minute, so it's shown
            lock = LockPatch(installation);
            if (!lock)
            {
                return Fail(QLatin1String(Busy));
            }
            dialog = std::make_unique<QProgressDialog>(QStringLiteral("Making the English patch from your disc image…"),
                                                       QString(), 0, 100);
            dialog->setWindowTitle(QLatin1String(Info(game).title));
            dialog->setAutoReset(false);
            dialog->setMinimumDuration(0);
            dialog->setValue(0);
        }
    }
    QApplication::setQuitOnLastWindowClosed(false);
    GameStarter starter(layout, programs);
    QObject::connect(&starter, &GameStarter::Progress, &application, [&](double fraction, const QString& step) {
        if (dialog)
        {
            dialog->setLabelText(step + QStringLiteral("…"));
            dialog->setValue(static_cast<int>(fraction * 100));
        }
    });
    QObject::connect(&starter, &GameStarter::Warning, &application, [](const QString& message) { Print(message); });
    QObject::connect(&starter, &GameStarter::GameStarted, &application, [&] {
        dialog.reset();
        lock.reset();
    });
    QObject::connect(&starter, &GameStarter::Failed, &application, [](const QString& message) {
        QCoreApplication::exit(Fail(message));
    });
    QObject::connect(&starter, &GameStarter::GameFinished, &application, [](int status) {
        QCoreApplication::exit(status < 0 ? 1 : status);
    });
    QMetaObject::invokeMethod(
        &starter, [&] { starter.Play(game, installation, store.Dns()); }, Qt::QueuedConnection);
    return QApplication::exec();
}
