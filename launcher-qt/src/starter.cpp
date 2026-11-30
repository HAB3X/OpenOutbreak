#include "starter.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

namespace
{
// A tool run as its __main__ with its folder first on the path: isolated mode (-I) and the embeddable Python's ._pth file
// both leave the script's own folder off it, and the tools import each other (as tools/windows_play.py runs them)
const char* const RunTool = "import runpy, sys; sys.path.insert(0, sys.argv[1]); sys.argv = sys.argv[2:]; "
                            "runpy.run_path(sys.argv[0], run_name='__main__')";

QString SettingsFile(const Installation& installation, const char* name)
{
    return QDir(installation.settingsFolder).filePath(QLatin1String(name));
}

QString MadeFrom(const Layout& layout, const Installation& installation)
{
    // The same two lines tools/app_launcher.sh and tools/windows_play.py write, so a patch they made is recognised
    return layout.BuilderVersion() + QLatin1Char('\n') + installation.disc + QLatin1Char('\n');
}

bool CharactersSwitchedOn(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return false;
    }
    QTextStream in(&file);
    while (!in.atEnd())
    {
        const QString line = in.readLine();
        if (!line.trimmed().isEmpty() && !line.startsWith(QLatin1Char('#')))
        {
            return true;
        }
    }
    return false;
}
}

GameStarter::GameStarter(const Layout& layout, const GamePrograms& programs, QObject* parent)
    : QObject(parent), m_layout(layout), m_programs(programs)
{
    m_progressTimer.setInterval(200);
    connect(&m_progressTimer, &QTimer::timeout, this, &GameStarter::ReadProgress);
}

GameStarter::~GameStarter()
{
    Cancel();
    if (m_running)
    {
        // The game outlives the launcher: its process object is let go without stopping it
        m_running->disconnect(this);
        (void)m_running.release();
    }
}

QString GameStarter::EnglishPatchPath(const Installation& installation)
{
    return SettingsFile(installation, "english.patch");
}

bool GameStarter::EnglishPatchDue(const Layout& layout, const Installation& installation)
{
    const QFileInfo patch(EnglishPatchPath(installation));
    if (!patch.exists())
    {
        return true;
    }
    QFile madeFrom(SettingsFile(installation, "english.patch.made-from"));
    if (!madeFrom.open(QIODevice::ReadOnly) || QString::fromUtf8(madeFrom.readAll()) != MadeFrom(layout, installation))
    {
        return true;
    }
    const QFileInfo bindings(SettingsFile(installation, "bindings.txt"));
    return bindings.exists() && bindings.lastModified() > patch.lastModified();
}

void GameStarter::MakeEnglishPatch(Game game, const Installation& installation)
{
    m_game = game;
    m_installation = installation;
    m_playAfterPatch = false;
    StartEnglishPatch();
}

void GameStarter::Play(Game game, const Installation& installation, const QString& dns)
{
    m_game = game;
    m_installation = installation;
    m_dns = dns;
    m_playAfterPatch = true;
    if (!QFileInfo::exists(installation.disc))
    {
        emit Failed(QStringLiteral("The disc image isn't there any more:\n%1\n\nPut it back, or run the install wizard "
                                   "again to choose it.")
                        .arg(installation.disc));
        return;
    }
    if (installation.language == Language::English && EnglishPatchDue(m_layout, installation))
    {
        StartEnglishPatch();
        return;
    }
    StartCharacterPatchOrGame();
}

void GameStarter::Cancel()
{
    m_progressTimer.stop();
    if (m_tool)
    {
        m_tool->disconnect(this);
        m_tool->kill();
        m_tool->waitForFinished();
        m_tool.reset();
    }
    if (m_step != Step::Game)
    {
        m_step = Step::Idle;
    }
}

bool GameStarter::PreparingOrRunning() const { return m_step != Step::Idle; }

void GameStarter::StartEnglishPatch()
{
    m_step = Step::EnglishPatch;
    const QString log = SettingsFile(m_installation, "english-patch.log");
    m_progressFile = SettingsFile(m_installation, "english-patch.progress");
    QFile::remove(m_progressFile);
    emit Progress(0, QStringLiteral("Starting the English patch builder"));
    m_progressTimer.start();
    StartTool(QStringLiteral("bh_build_patch.py"),
              {QLatin1String(Info(m_game).id), EnglishPatchPath(m_installation) + QStringLiteral(".new")}, log);
}

void GameStarter::EnglishPatchDone(bool ok)
{
    m_progressTimer.stop();
    QFile::remove(m_progressFile);
    const QString patch = EnglishPatchPath(m_installation);
    const QString log = SettingsFile(m_installation, "english-patch.log");
    if (!ok)
    {
        QFile::remove(patch + QStringLiteral(".new"));
        m_step = Step::Idle;
        emit Failed(QStringLiteral("The English patch couldn't be made:\n%1\n\nThe whole report is in %2: please include "
                                   "it with a bug report.")
                        .arg(LastLines(log, 3), QDir::toNativeSeparators(log)));
        return;
    }
    QFile::remove(patch);
    QFile madeFrom(SettingsFile(m_installation, "english.patch.made-from"));
    if (!QFile::rename(patch + QStringLiteral(".new"), patch) || !madeFrom.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        madeFrom.write(MadeFrom(m_layout, m_installation).toUtf8()) < 0)
    {
        m_step = Step::Idle;
        emit Failed(QStringLiteral("The English patch was made but couldn't be saved in %1.")
                        .arg(QDir::toNativeSeparators(m_installation.settingsFolder)));
        return;
    }
    madeFrom.close();
    emit Progress(1, QStringLiteral("The English patch is made"));
    if (!m_playAfterPatch)
    {
        m_step = Step::Idle;
        emit PatchReady();
        return;
    }
    StartCharacterPatchOrGame();
}

void GameStarter::StartCharacterPatchOrGame()
{
    m_characterPatch.clear();
    const QString characters = SettingsFile(m_installation, "characters.txt");
    if (!CharactersSwitchedOn(characters))
    {
        StartGame();
        return;
    }
    m_step = Step::CharacterPatch;
    m_progressFile.clear();
    emit Progress(0, QStringLiteral("Putting in the character mods"));
    StartTool(QStringLiteral("bh_character_patch.py"),
              {QLatin1String(Info(m_game).id), characters, SettingsFile(m_installation, "characters.patch")},
              SettingsFile(m_installation, "characters-patch.log"));
}

void GameStarter::CharacterPatchDone(bool ok)
{
    if (ok)
    {
        m_characterPatch = SettingsFile(m_installation, "characters.patch");
    }
    else
    {
        emit Warning(QStringLiteral("The character mods couldn't be put in:\n%1\n\nThe game starts without them.")
                         .arg(LastLines(SettingsFile(m_installation, "characters-patch.log"), 2)));
    }
    StartGame();
}

void GameStarter::StartGame()
{
    QStringList arguments = m_programs.SettingsOption(m_game);
    arguments << QStringLiteral("--disc") << m_installation.disc;
    // Laid in this order, as tools/app_launcher.sh and tools/windows_play.py lay them: the English, the rooms edited with
    // tools/bh_rdt_edit.py, the character mods
    if (m_installation.language == Language::English)
    {
        arguments << QStringLiteral("--patch") << EnglishPatchPath(m_installation);
    }
    const QString rooms = SettingsFile(m_installation, "rooms.patch");
    if (QFileInfo::exists(rooms))
    {
        arguments << QStringLiteral("--patch") << rooms;
    }
    if (!m_characterPatch.isEmpty())
    {
        arguments << QStringLiteral("--patch") << m_characterPatch;
    }
    if (!m_dns.isEmpty())
    {
        arguments << QStringLiteral("--dns") << m_dns;
    }
    arguments << m_layout.gameArguments;

    m_step = Step::Game;
    m_running = std::make_unique<QProcess>();
    // The game logs to its settings folder's logs/latest.log itself; what it prints goes to a file too, so a full pipe
    // can never stall it
    m_running->setProcessChannelMode(QProcess::MergedChannels);
    m_running->setStandardOutputFile(SettingsFile(m_installation, "launcher-game-output.log"));
    connect(m_running.get(), &QProcess::started, this, &GameStarter::GameStarted);
    connect(m_running.get(), &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
        {
            m_step = Step::Idle;
            emit Failed(QStringLiteral("The game didn't start: %1").arg(m_running->errorString()));
        }
    });
    connect(m_running.get(), &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        m_step = Step::Idle;
        emit GameFinished(status == QProcess::NormalExit ? exitCode : -1);
    });
    m_running->start(m_layout.ProgramPath(m_game), arguments);
}

void GameStarter::StartTool(const QString& script, const QStringList& arguments, const QString& log)
{
    const QString tools = QDir(m_layout.builderFolder).filePath(QStringLiteral("tools"));
    QProcessEnvironment environment = m_layout.pythonEnvironment;
    environment.insert(QStringLiteral("PS2_RUNTIME_DIR"),
                       QDir(m_layout.builderFolder).filePath(QStringLiteral("ps2-native-runtime")));
    environment.insert(QString::fromLatin1(Info(m_game).id).toUpper() + QStringLiteral("_DISC"), m_installation.disc);
    environment.insert(QStringLiteral("BH_SETTINGS"), m_installation.settingsFolder);
    environment.insert(QStringLiteral("BH_PROGRESS"), m_progressFile);
    environment.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));

    m_tool = std::make_unique<QProcess>();
    m_tool->setProcessEnvironment(environment);
    m_tool->setProcessChannelMode(QProcess::MergedChannels);
    m_tool->setStandardOutputFile(log);
    const Step step = m_step;
    connect(m_tool.get(), &QProcess::finished, this, [this, step](int exitCode, QProcess::ExitStatus status) {
        const bool ok = status == QProcess::NormalExit && exitCode == 0;
        m_tool.release()->deleteLater(); // (not deleted inside its own signal)
        if (step == Step::EnglishPatch)
        {
            EnglishPatchDone(ok);
        }
        else
        {
            CharacterPatchDone(ok);
        }
    });
    connect(m_tool.get(), &QProcess::errorOccurred, this, [this, step, log](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
        {
            return;
        }
        QFile out(log);
        if (out.open(QIODevice::WriteOnly | QIODevice::Append))
        {
            out.write(QStringLiteral("The Python that makes the patches didn't start (%1): %2\n")
                          .arg(m_layout.python, m_tool->errorString())
                          .toUtf8());
        }
        m_tool.release()->deleteLater();
        if (step == Step::EnglishPatch)
        {
            EnglishPatchDone(false);
        }
        else
        {
            CharacterPatchDone(false);
        }
    });
    m_tool->start(m_layout.python, m_layout.pythonOptions + QStringList{QStringLiteral("-c"), QLatin1String(RunTool), tools,
                                                                         QDir(tools).filePath(script)} +
                                       arguments);
}

void GameStarter::ReadProgress()
{
    QFile file(m_progressFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return;
    }
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (lines.isEmpty())
    {
        return;
    }
    const QStringList parts = lines.last().split(QLatin1Char('\t'));
    bool number = false;
    const double fraction = parts.value(0).toDouble(&number);
    if (parts.size() == 2 && number)
    {
        emit Progress(fraction, parts[1]);
    }
}

QString GameStarter::LastLines(const QString& log, int count) const
{
    QFile file(log);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return QStringLiteral("(no report was written: %1)").arg(QDir::toNativeSeparators(log));
    }
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    return lines.mid(std::max<qsizetype>(0, lines.size() - count)).join(QLatin1Char('\n'));
}
