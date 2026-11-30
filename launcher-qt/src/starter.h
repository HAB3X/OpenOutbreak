// Making the English patch and starting a game, as the Mac app's tools/app_launcher.sh and the Windows folder's
// tools/windows_play.py do: the patch built from the player's disc into the game's settings folder when it's due (none yet,
// the disc or the builder changed, or bindings.txt is newer: the patch's key caps show the keys bound), the character mods'
// patch made when characters.txt switches any on, then the game started with the patches laid in that order after the edited
// rooms (rooms.patch). Each Python tool runs as its own process, its output in a log in the settings folder.
#pragma once

#include "layout.h"
#include "programs.h"
#include "store.h"

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <memory>

class GameStarter : public QObject
{
    Q_OBJECT

public:
    GameStarter(const Layout& layout, const GamePrograms& programs, QObject* parent = nullptr);
    ~GameStarter() override;

    static bool EnglishPatchDue(const Layout& layout, const Installation& installation);
    static QString EnglishPatchPath(const Installation& installation);

    // The English patch made now, whether due or not (the wizard): Progress, then PatchReady or Failed
    void MakeEnglishPatch(Game game, const Installation& installation);
    // Play: the patches made if due, then the game started: Progress, GameStarted, GameFinished; or Failed
    void Play(Game game, const Installation& installation, const QString& dns);
    // The tool running stopped (the game, once started, is the player's: it's never stopped from here)
    void Cancel();
    bool PreparingOrRunning() const;

signals:
    void Progress(double fraction, const QString& step);
    void Failed(const QString& message);
    void PatchReady();
    void Warning(const QString& message);
    void GameStarted();
    void GameFinished(int exitCode);

private:
    enum class Step
    {
        Idle,
        EnglishPatch,
        CharacterPatch,
        Game,
    };

    void StartEnglishPatch();
    void EnglishPatchDone(bool ok);
    void StartCharacterPatchOrGame();
    void CharacterPatchDone(bool ok);
    void StartGame();
    void StartTool(const QString& script, const QStringList& arguments, const QString& log);
    void ReadProgress();
    QString LastLines(const QString& log, int count) const;

    const Layout& m_layout;
    const GamePrograms& m_programs;
    Step m_step = Step::Idle;
    bool m_playAfterPatch = false;
    Game m_game = Game::File1;
    Installation m_installation;
    QString m_dns;
    QString m_characterPatch;
    std::unique_ptr<QProcess> m_tool;
    std::unique_ptr<QProcess> m_running;
    QTimer m_progressTimer;
    QString m_progressFile;
};
