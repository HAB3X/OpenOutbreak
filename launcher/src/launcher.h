// What the launcher knows and does: the player's discs, which screen is up, and starting the game. The screens in launcher/qml show it.
#pragma once

#include "disc_check.h"
#include "finder.h"
#include "file_window.h"
#include "game_run.h"
#include "known_disc.h"
#include "mod_adder.h"
#include "profiles.h"
#include "saves.h"

#include <QLockFile>
#include <QSettings>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>

struct LauncherOptions {
    QString data;                 // the folder of settings, saves and back-ups
    QStringList games;            // the programs of File 1 and File 2
    QStringList gameArguments;    // for tests
    QStringList searchFolders;
    QString desktop;              // where shortcuts and reports go
    QStringList forShortcuts;     // options that a shortcut has to pass on
};

class Launcher : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    // first, checking, error, home, scan, browse, saves, replace, restore, unsafe, mods, mod, remove, delete, busy, closing, twin, settings, appearance, disc images, troubleshooting, update or
    // stopped: each has a file in launcher/qml
    Q_PROPERTY(QString screen READ screen NOTIFY screenChanged)
    Q_PROPERTY(bool cameBack READ cameBack NOTIFY screenChanged)                   // the screen was there before, and Back led to it
    Q_PROPERTY(QVariantList discs READ discs NOTIFY discsChanged)                 // two of {path, name, state, there, original, language}; state: whole, different, unreadable, reading or nothing
    Q_PROPERTY(int file READ file WRITE setFile NOTIFY fileChanged)               // the game that all below is about: the one with the focus, or chosen last
    Q_PROPERTY(QString profile READ profile NOTIFY profileChanged)                // the name of the one in use: whose saves, settings and controls all this is
    Q_PROPERTY(int profileCount READ profileCount NOTIFY profileChanged)
    Q_PROPERTY(bool hasGames READ hasGames NOTIFY discsChanged)                   // at least one disc has been added
    Q_PROPERTY(bool original READ original WRITE setOriginal NOTIFY originalChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)     // english or japanese
    Q_PROPERTY(QString refusalTitle READ refusalTitle NOTIFY refused)
    Q_PROPERTY(QString refusalWords READ refusalWords NOTIFY refused)
    Q_PROPERTY(qint64 checkDone READ checkDone NOTIFY checkChanged)
    Q_PROPERTY(qint64 checkAll READ checkAll NOTIFY checkChanged)
    Q_PROPERTY(QString checkState READ checkState NOTIFY checkChanged)            // reading, whole, different or unreadable
    Q_PROPERTY(bool searching READ searching NOTIFY foundChanged)
    Q_PROPERTY(QVariantList found READ found NOTIFY foundChanged)                 // of {path, name, what, isGame}
    Q_PROPERTY(bool hasMods READ hasMods CONSTANT)                                // whether this build knows mods: LAUNCHER_MODS in CMakeLists.txt
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString happened READ happened NOTIFY runningChanged)
    Q_PROPERTY(QString reason READ reason NOTIFY runningChanged)
    Q_PROPERTY(QString summary READ summary NOTIFY runningChanged)                // the report without what only its reader needs
    Q_PROPERTY(QVariantList saves READ saves NOTIFY savesChanged)                 // of {file, name, there, words}: File 1, and File 2 when it has any
    Q_PROPERTY(QVariantList backUps READ backUps NOTIFY savesChanged)             // of {file, when, words, kind}
    Q_PROPERTY(QVariantList mods READ mods NOTIFY modsChanged)                    // of {id, name, on, words, preview}, the uppermost first
    Q_PROPERTY(QVariantMap mod READ mod NOTIFY modsChanged)                       // the one of the screen mod: also {first, last, textures, hidden, and for a character
                                                                                   // person, outfit, other, each with a can... of its own}
    Q_PROPERTY(bool adding READ adding NOTIFY addingChanged)
    Q_PROPERTY(double addingPart READ addingPart NOTIFY addingChanged)            // 0 to 1
    Q_PROPERTY(QString questionTitle READ questionTitle NOTIFY screenChanged)     // of the screens replace and restore
    Q_PROPERTY(QString questionWords READ questionWords NOTIFY screenChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)                   // what the last thing done has led to
public:
    explicit Launcher(const LauncherOptions &options, QSettings *store, QObject *parent = nullptr);

    QString screen() const { return m_screen; }
    bool cameBack() const { return m_cameBack; }
    QVariantList discs() const;
    bool hasGames() const { return !discPath(1).isEmpty() || !discPath(2).isEmpty(); }
    static constexpr bool hasMods() { return LAUNCHER_MODS; }
    int file() const { return m_file; }
    void setFile(int file);
    bool original() const { return originalOf(m_file); }
    void setOriginal(bool on);
    QString language() const { return languageOf(m_file); }
    void setLanguage(const QString &language);
    QString refusalTitle() const { return m_refusal.title; }
    QString refusalWords() const { return m_refusal.words; }
    qint64 checkDone() const { return checkOf(m_file).done; }
    qint64 checkAll() const { return checkOf(m_file).all; }
    QString checkState() const { return checkOf(m_file).state; }
    bool searching() const { return m_finder && m_finder->isRunning(); }
    QVariantList found() const { return m_found; }
    bool running() const { return m_run.isRunning(); }
    QString happened() const { return m_run.whatHappened(); }
    QString reason() const { return m_run.reason(); }
    QString summary() const { return m_run.report(false); }
    QVariantList saves() const;
    QVariantList backUps() const;
    QVariantList mods() const;
    QVariantMap mod() const;
    bool adding() const { return m_adder && m_adder->isRunning(); }
    double addingPart() const { return m_addingPart; }
    QString questionTitle() const { return m_questionTitle; }
    QString questionWords() const { return m_questionWords; }
    QString notice() const { return m_notice; }

    void begin();                                          // decides the first screen
    void say(const QString &notice);
    bool mayRestart() const;                               // no game is open, not one of another launcher either, and nothing would be cut off
    Q_INVOKABLE void go(const QString &screen);
    Q_INVOKABLE void back();
    Q_INVOKABLE bool takeFile(const QString &path);        // a disc image, or a memory card, that was dropped or chosen
    Q_INVOKABLE void takeDiscs(const QStringList &paths);  // disc images of both games at once: the first of each
    Q_INVOKABLE void takeUrls(const QList<QUrl> &urls);    // all of them when they are mods or disc images, or else the first
    Q_INVOKABLE void checkAgain(int file);                       // leads to the disc images when there is none to check
    Q_INVOKABLE void scan();
    Q_INVOKABLE void choose(const QString &kind);          // a disc or a card, in the system's window for files
    // Our own list of files, for a player with a controller, and for mods
    Q_INVOKABLE void browse(const QString &kind);          // disc, card or mod
    Q_INVOKABLE void play(bool originalOnce);              // in original mode this time, whatever is set
    void playDisc(int file, const QString &path);          // with no path, the disc that has been added
    Q_INVOKABLE void playAgain() { play(m_originalOnce); }
    QString profile() const;
    int profileCount() const { return int(m_profiles.all().size()); }
    bool useProfile(const QString &name);                  // for this time only; false when there is none of the name
    Q_INVOKABLE void changeProfile(int by);                // the next one, or the one before
    Q_INVOKABLE bool newProfile();                         // Player 2, to be renamed
    Q_INVOKABLE void renameProfile(const QString &name);
    Q_INVOKABLE void deleteProfile();                      // asks first
    Q_INVOKABLE void backUp(int file);
    // Both ask first, on a screen of their own, when a save would be replaced; answerYes goes on
    Q_INVOKABLE void putBack(int file, const QDateTime &when);
    Q_INVOKABLE void bringIn(const QString &cardImage);
    Q_INVOKABLE void answerYes();
    Q_INVOKABLE void answerNo();                           // what the other button does, when it is more than going back
    Q_INVOKABLE bool mayClose();                                       // false, and a question is up, when that would cut something off; not a second time
    Q_INVOKABLE void openSavesFolder();
    Q_INVOKABLE void turnMod(const QString &id);           // on or off
    Q_INVOKABLE void placeMod(const QString &id, int place);     // where it was dragged to; 0 is the uppermost
    Q_INVOKABLE void openMod(const QString &id);           // its screen; the next five are for the mod shown there
    Q_INVOKABLE void renameMod(const QString &name);
    Q_INVOKABLE void moveMod(int by);                      // -1 up, 1 down
    Q_INVOKABLE void changeReplaced(const QString &row, int by);      // the next person, outfit or other person that it could replace
    Q_INVOKABLE void openModFolder();
    Q_INVOKABLE void removeMod();                          // asks first
    Q_INVOKABLE void makeShortcut(int file);
    Q_INVOKABLE void saveReport();
    Q_INVOKABLE void copyReport();

    // The files screen: a folder's folders and the files that would do.
    Q_PROPERTY(QString folder READ folder NOTIFY folderChanged)
    Q_PROPERTY(QString wanted READ wanted NOTIFY folderChanged)                   // disc, card or mod
    QString wanted() const { return m_wanted; }
    Q_PROPERTY(QVariantList entries READ entries NOTIFY folderChanged)            // of {name, path, isFolder, isThis}; isThis: the folder itself can be added
    QString folder() const;                                // its name
    QVariantList entries() const;
    Q_INVOKABLE void open(const QString &path);

signals:
    void profileChanged();
    void fileChanged();
    void screenChanged();
    void discsChanged();
    void originalChanged();
    void languageChanged();
    void refused();
    void checkChanged();
    void foundChanged();
    void runningChanged();
    void savesChanged();
    void modsChanged();
    void addingChanged();
    void noticeChanged();
    void folderChanged();

private:
    QString home(int file) const { return m_profiles.homeOf(m_profile) + QStringLiteral("/file%1").arg(file); }
    void setProfile(const QString &folder, bool isKept);
    QString settingsFile(int file) const;
    Saves savesOf(int file) const;
    QString discPath(int file) const;
    QString markOf(const QString &path) const;             // changes when the image does
    void refuse(const DiscVerdict &verdict);
    struct Check {
        std::unique_ptr<DiscCheck> thread;
        qint64 done = 0, all = 0;
        QString state;
    };
    const Check &checkOf(int file) const { return m_checks[file - 1]; }
    void check(int file, const QString &serial);
    void checkEnded(int file);
    bool originalOf(int file) const;
    QString languageOf(int file) const;
    void gameEnded();
    void begunAdding(const QString &path);
    void addMods();
    void addReady(const QString &instead);                 // the one that has been asked about, or was finished last
    void askAboutTwins();
    void tellAdded();
    void playNow(bool originalOnce);
    void modAdded();
    void changeMod(const std::function<void(QList<Mod> &, qsizetype)> &change);
    void takeCard(const QString &cardImage);
    void takeBackUp(int file, const QDateTime &when);
    void ask(const QString &screen, const QString &title, const QString &words, std::function<void()> whenYes, std::function<void()> whenNo = {});
    void startGame(const QString &serial);
    QStringList backUpWords(int file) const;
    QString openMark(int file) const { return m_options.data + QStringLiteral("/file%1.open").arg(file); }

    const LauncherOptions m_options;
    QSettings *m_store;
    QString m_screen;
    QStringList m_before;                                  // the screens that Back goes to
    DiscVerdict m_refusal;
    QString m_wanted = QStringLiteral("disc"), m_modId;
    std::unique_ptr<ModAdder> m_adder;
    QStringList m_modsToAdd;                               // dropped while another was being added
    double m_addingPart = 0;
    struct ReadyMod { Mod mod; QString folder; };
    QList<ReadyMod> m_twins;                               // added before: they wait until the player says what to do
    struct Added { int count = 0; QStringList notes; QString only; } m_added;       // since the bar came up, for one message about all of them
    QString m_notice, m_folder, m_questionTitle, m_questionWords;
    std::function<void()> m_whenYes, m_whenNo;             // what waits for the answer
    int m_file = 1;
    const Profiles m_profiles;
    QString m_profile;                                     // its folder
    Check m_checks[2];                                     // both discs can be read at once
    std::unique_ptr<Finder> m_finder;
    QVariantList m_found;
    qsizetype m_games = 0;                                 // in it, that can be used
    bool m_cameBack = false, m_originalOnce = false;
    GameRun m_run;
    std::unique_ptr<QLockFile> m_open;                      // for other launchers: this game is open
};
