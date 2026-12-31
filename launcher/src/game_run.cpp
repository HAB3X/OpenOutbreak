#include "game_run.h"

#include "console.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSysInfo>

namespace {
enum { FirstLines = 40, LastLines = 300 };
// The game ends with 0, or with 3 when it was closed before all of its start was over. Both are a player who has finished.
constexpr int ClosedEarly = 3;

// The game draws with Vulkan, except on a Mac. Why it could not is in its log (drawing/renderer.c, drawing/vulkan_start.c), or SDL says it when the window is opened.
QString reasonIn(const QStringList &log) {
    static const QRegularExpression noVulkan(QStringLiteral("driver with vulkan|could not open a window: .*vulkan|vulkan (could not|has no)"), QRegularExpression::CaseInsensitiveOption);
    return !log.filter(noVulkan).isEmpty() ? QStringLiteral("Vulkan is required. Update your graphics driver.") : QString();
}

QString didNotStart(int file) { return QStringLiteral("File\u00a0%1 Couldn\u2019t Start").arg(file); }
}

QString withoutTheHomeFolder(QString text) { return text.replace(QDir::homePath(), QStringLiteral("~")); }

GameRun::GameRun(QObject *parent) : QObject(parent) {
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    withoutAConsole(m_process);
    connect(&m_process, &QProcess::readyRead, this, &GameRun::read);
    connect(&m_process, &QProcess::started, this, &GameRun::started);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(didNotStart(m_options.file), {});
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        read();
        if (!m_rest.isEmpty())
            m_lines << QString::fromUtf8(m_rest);
        if (status == QProcess::NormalExit && (code == 0 || code == ClosedEarly))
            finish({}, {});
        else if (m_began.secsTo(QDateTime::currentDateTime()) < 30)
            finish(didNotStart(m_options.file), reasonIn(m_lines));
        else
            finish(QStringLiteral("File\u00a0%1 Stopped Unexpectedly").arg(m_options.file), {});
    });
}

GameRun::~GameRun() {
    // Closing the launcher never ends a game that somebody plays
    m_process.disconnect(this);
    if (isRunning())
        m_process.waitForFinished(-1);
}

void GameRun::start(const GameOptions &options) {
    m_options = options;
    m_lines.clear();
    m_rest.clear();
    m_leftOut = 0;
    m_wrong = m_missing = false;
    m_happened = m_reason = QString();
    m_began = QDateTime::currentDateTime();
    QStringList arguments{QStringLiteral("--disc"), options.disc, QStringLiteral("--card"), options.home + QStringLiteral("/saves"),
                          QStringLiteral("--settings"), options.home + QStringLiteral("/settings.txt"),
                          QStringLiteral("--controls"), options.home + QStringLiteral("/controls.txt")};
    if (options.originalOnce)
        arguments << QStringLiteral("--original");
    else if (!options.original && !options.mods.isEmpty())
        arguments << QStringLiteral("--mods") << options.mods;
    QDir().mkpath(options.home);
    if (!QFileInfo(options.program).isFile()) {
        m_missing = true;
        finish(QStringLiteral("Game Files Missing"), QStringLiteral("Reinstall OpenOutbreak."));
        return;
    }
    m_process.setWorkingDirectory(options.home);
    m_process.start(options.program, arguments + options.more);
}

void GameRun::read() {
    m_rest += m_process.readAll();
    for (qsizetype end; (end = m_rest.indexOf('\n')) >= 0; m_rest.remove(0, end + 1)) {
        m_lines << QString::fromUtf8(m_rest.first(end)).trimmed();
        if (m_lines.size() > FirstLines + LastLines) {
            m_lines.removeAt(FirstLines);
            m_leftOut++;
        }
    }
}

void GameRun::finish(const QString &happened, const QString &reason) {
    m_wrong = !happened.isEmpty();
    m_happened = happened;
    m_reason = reason;
    emit ended();
}

QString GameRun::report(bool isWhole) const {
    if (!m_began.isValid())
        return {};
    const QString ending = m_missing ? QStringLiteral("Missing")
                           : m_process.error() == QProcess::FailedToStart ? m_process.errorString()
                           : m_process.exitStatus() == QProcess::CrashExit ? QStringLiteral("Signal %1").arg(m_process.exitCode())
                                                                         : QStringLiteral("Error code %1").arg(m_process.exitCode());
    const auto moment = [](const QDateTime &when) { return QLocale(QLocale::English, QLocale::UnitedStates).toString(when, QStringLiteral("MMM d, yyyy, h:mm AP")); };
    const QFileInfo program(m_options.program);
    QStringList text{QStringLiteral("OpenOutbreak %1").arg(QCoreApplication::applicationVersion()),
                     moment(m_began),
                     QStringLiteral("System: %1, %2").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture()),
                     QStringLiteral("Disc: %1, %2").arg(m_options.serial, QFileInfo(m_options.disc).fileName()),
                     QStringLiteral("Original Mode: %1").arg(m_options.original || m_options.originalOnce ? QStringLiteral("On") : QStringLiteral("Off")),
                     QStringLiteral("Game Build: %1").arg(m_missing ? QStringLiteral("Missing") : moment(program.lastModified()))};
    if (!isWhole)
        return withoutTheHomeFolder(text.join(u'\n'));
    text << QStringLiteral("Result: %1").arg(ending) << QString() << QStringLiteral("Log:");
    text += m_lines.first(std::min<qsizetype>(FirstLines, m_lines.size()));
    if (m_leftOut)
        text << QStringLiteral("[%1 lines omitted]").arg(m_leftOut);
    text += m_lines.mid(FirstLines);
    return withoutTheHomeFolder(text.join(u'\n')) + u'\n';
}
