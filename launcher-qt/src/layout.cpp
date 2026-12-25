#include "layout.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace
{
QString ProgramSuffix()
{
#ifdef Q_OS_WIN
    return QStringLiteral(".exe");
#else
    return {};
#endif
}

// The shipped layouts' builder and Python, relative to the launcher's own program
void SetShippedDefaults(Layout& layout)
{
    const QDir here(QCoreApplication::applicationDirPath());
    layout.gamesFolder = here.path();
#if defined(Q_OS_MACOS)
    // The app: Contents/MacOS holds the launcher and the games; Contents/Resources the builder and Python (docs/adr/0001)
    layout.builderFolder = here.filePath(QStringLiteral("../Resources/english-patch"));
    const QString home = QDir::cleanPath(here.filePath(QStringLiteral("../Resources/python")));
    layout.python = home + QStringLiteral("/bin/python3");
    // Nothing of the player's Python (their PYTHONPATH, their site-packages): as tools/app_launcher.sh runs it
    QProcessEnvironment clean;
    clean.insert(QStringLiteral("PYTHONHOME"), home);
    clean.insert(QStringLiteral("PYTHONNOUSERSITE"), QStringLiteral("1"));
    clean.insert(QStringLiteral("PATH"), QStringLiteral("/usr/bin:/bin"));
    clean.insert(QStringLiteral("LANG"), QStringLiteral("en_US.UTF-8"));
    clean.insert(QStringLiteral("HOME"), QDir::homePath());
    layout.pythonEnvironment = clean;
#elif defined(Q_OS_WIN)
    // The folder: the embeddable Python in python\, isolated (-I) as english-patch\tools\windows_play.py ran it; a folder made
    // without one (a developer's) uses python.exe from the PATH
    layout.builderFolder = here.filePath(QStringLiteral("english-patch"));
    const QString own = here.filePath(QStringLiteral("python/python.exe"));
    layout.python = QFileInfo::exists(own) ? own : QStringLiteral("python");
    layout.pythonOptions = {QStringLiteral("-I")};
    layout.pythonEnvironment = QProcessEnvironment::systemEnvironment();
#else
    // Linux's folder: its own Python if it carries one, else the system's python3 (docs/launcher.md)
    layout.builderFolder = here.filePath(QStringLiteral("english-patch"));
    const QString own = here.filePath(QStringLiteral("python/bin/python3"));
    layout.python = QFileInfo::exists(own) ? own : QStringLiteral("python3");
    layout.pythonEnvironment = QProcessEnvironment::systemEnvironment();
#endif
    const QString portable = PortableRoot(here.path());
    if (const QString data = RecompLauncherData(); !data.isEmpty())
    {
        // Started by RecompLauncher: everything goes in the folder it gives, over portable mode
        layout.launcherFolder = DefaultLauncherFolder();
        layout.gameSettingsRoot = data;
    }
    else if (portable.isEmpty())
    {
        layout.launcherFolder = DefaultLauncherFolder();
    }
    else
    {
        layout.launcherFolder = QDir(portable).filePath(QStringLiteral("data/launcher"));
        layout.gameSettingsRoot = QDir(portable).filePath(QStringLiteral("data"));
    }
}
}

QString PortableRoot(const QString& applicationDir)
{
    QString folder = QDir::cleanPath(applicationDir);
#if defined(Q_OS_MACOS)
    // The launcher is Contents/MacOS/<name> inside the app: the file sits beside the .app
    const QString insideApp = QStringLiteral(".app/Contents/MacOS");
    if (folder.endsWith(insideApp))
    {
        folder = QFileInfo(folder.left(folder.size() - insideApp.size()) + QStringLiteral(".app")).absolutePath();
    }
#endif
    return QFileInfo::exists(QDir(folder).filePath(QStringLiteral("portable.txt"))) ? folder : QString();
}

bool UnderRecompLauncher() { return qEnvironmentVariable("RECOMPLAUNCHER") == QLatin1String("1"); }

QString RecompLauncherData()
{
    const QString data = qEnvironmentVariable("RECOMPLAUNCHER_DATA");
    return data.isEmpty() ? QString() : QDir::cleanPath(QDir(data).absolutePath());
}

// The launcher's settings folder: beside the games' own (the runtime's settings root), in a folder of its own
QString DefaultLauncherFolder()
{
    if (const QString data = RecompLauncherData(); !data.isEmpty())
    {
        return QDir(data).filePath(QStringLiteral("Biohazard Outbreak Launcher"));
    }
#if defined(Q_OS_WIN)
    const QString root = qEnvironmentVariable("APPDATA");
#elif defined(Q_OS_MACOS)
    const QString root = QDir::homePath() + QStringLiteral("/Library/Application Support");
#else
    const QString root = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
#endif
    return QDir(root).filePath(QStringLiteral("Biohazard Outbreak Launcher"));
}

QString Usage()
{
    return QStringLiteral(
        "usage: biohazard-launcher [--games DIR] [--builder DIR] [--python PROGRAM] [--config DIR]\n"
        "                          [--game-settings DIR] [-- GAME OPTIONS...]\n"
        "       biohazard-launcher --prepare|--play [--file1=DISC] [--file2=DISC] [the options above]\n"
        "  --games DIR          the folder with the games' programs (default: the launcher's own)\n"
        "  --builder DIR        the English patch builder's root: the repository, or the app's english-patch folder\n"
        "  --python PROGRAM     the Python that runs the builder (needs Pillow and NumPy)\n"
        "  --config DIR         the launcher's own settings folder\n"
        "  --game-settings DIR  each game's settings in DIR/file1 and DIR/file2 (tests)\n"
        "  -- OPTIONS...        passed on to the game when Play starts it\n"
        "  --prepare            makes the English patch of each disc given, with no window, if it's due\n"
        "  --play               starts the game of the one disc given, without the launcher's window\n");
}

bool LayoutFromArguments(const QStringList& arguments, Layout& layout, QString& error)
{
    SetShippedDefaults(layout);
    bool pythonGiven = false;
    for (int i = 1; i < arguments.size(); i++)
    {
        const QString& a = arguments[i];
        if (a == QLatin1String("--"))
        {
            layout.gameArguments = arguments.mid(i + 1);
            break;
        }
        if (a.startsWith(QLatin1String("-psn_")))
        {
            continue; // macOS's process serial number, given to apps opened from the Finder on older systems
        }
        const bool takesValue = a == QLatin1String("--games") || a == QLatin1String("--builder") ||
                                a == QLatin1String("--python") || a == QLatin1String("--config") ||
                                a == QLatin1String("--game-settings");
        if (!takesValue)
        {
            error = QStringLiteral("unknown option %1").arg(a);
            return false;
        }
        if (i + 1 >= arguments.size())
        {
            error = QStringLiteral("%1 needs a value").arg(a);
            return false;
        }
        const QString value = arguments[++i];
        if (a == QLatin1String("--games"))
        {
            layout.gamesFolder = QDir(value).absolutePath();
        }
        else if (a == QLatin1String("--builder"))
        {
            layout.builderFolder = QDir(value).absolutePath();
        }
        else if (a == QLatin1String("--python"))
        {
            layout.python = value;
            pythonGiven = true;
        }
        else if (a == QLatin1String("--config"))
        {
            layout.launcherFolder = QDir(value).absolutePath();
        }
        else
        {
            layout.gameSettingsRoot = QDir(value).absolutePath();
        }
    }
    if (pythonGiven)
    {
        // A Python named on the command line is the developer's own: it runs in their environment
        layout.pythonOptions.clear();
        layout.pythonEnvironment = QProcessEnvironment::systemEnvironment();
    }
    layout.builderFolder = QDir::cleanPath(layout.builderFolder);
    return true;
}

QString Layout::ProgramPath(Game game) const
{
    return QDir(gamesFolder).filePath(QLatin1String(Info(game).program) + ProgramSuffix());
}

bool Layout::HasProgram(Game game) const
{
    const QFileInfo program(ProgramPath(game));
    return program.isFile() && program.isExecutable();
}

QString Layout::BuilderVersion() const
{
    QFile file(QDir(builderFolder).filePath(QStringLiteral("VERSION")));
    if (!file.open(QIODevice::ReadOnly))
    {
        // A development builder (the repository) has no VERSION: its patch is made again only for a new disc or new keys
        return QStringLiteral("development");
    }
    return QString::fromUtf8(file.readAll()).trimmed();
}
