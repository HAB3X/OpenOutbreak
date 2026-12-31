// Starts the game, a program of its own beside this one, and keeps what it says for the report.
#pragma once

#include <QDateTime>
#include <QProcess>
#include <QStringList>

QString withoutTheHomeFolder(QString text);       // ~ for it: it holds the player's name

struct GameOptions {
    int file = 1;                             // or 2
    QString program, disc, home;              // home holds saves/, settings.txt and controls.txt
    QString serial;
    bool original = false;                    // settings.txt says so: for the report, and no mods then
    bool originalOnce = false;                // for this start alone
    QString mods;                 // the list of them, or nothing
    QStringList more;                         // for tests: what follows -- on the launcher's own command line
};

class GameRun : public QObject {
    Q_OBJECT
public:
    explicit GameRun(QObject *parent = nullptr);
    ~GameRun() override;

    void start(const GameOptions &options);
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }

    // After it has ended:
    bool wentWrong() const { return m_wrong; }
    QString whatHappened() const { return m_happened; }     // for the player
    QString reason() const { return m_reason; }
    // All that would help to find a fault; nothing before the first start. The player's own folder is written as ~, so that no name is in it.
    QString report(bool isWhole) const;                    // whole: with the exit status and what the game wrote

signals:
    void started();
    void ended();

private:
    void read();
    void finish(const QString &happened, const QString &reason);

    QProcess m_process;
    GameOptions m_options;
    QStringList m_lines;                      // the first few and the last few hundred that the game said
    int m_leftOut = 0;
    QByteArray m_rest;
    QDateTime m_began;
    QString m_happened, m_reason;
    bool m_wrong = false, m_missing = false;
};
