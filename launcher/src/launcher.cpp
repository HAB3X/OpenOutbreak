#include "launcher.h"

#include "dates.h"
#include "file_window.h"
#include "game_settings.h"
#include "shortcut.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QUrl>

#include <algorithm>
#include <optional>
#include <utility>

namespace {
const QString BeingAdded = QStringLiteral("mods/beingAdded");        // names, in launcher.ini
const char *const codes[] = {"BISLPM-65428", "BISLPM-65692"};        // what each game's saves are called on a card

bool isCard(const QString &path) { return path.endsWith(QLatin1String(".ps2"), Qt::CaseInsensitive); }

}

Launcher::Launcher(const LauncherOptions &options, QSettings *store, QObject *parent) : QObject(parent), m_options(options), m_store(store), m_profiles(options.data) {
    const QList<Profile> all = m_profiles.all();
    m_profile = all.first().folder;
    const QString last = m_store->value(QStringLiteral("profile")).toString();
    if (std::any_of(all.begin(), all.end(), [&last](const Profile &one) { return one.folder == last; }))
        m_profile = last;
    connect(&m_run, &GameRun::started, this, &Launcher::runningChanged);
    connect(&m_run, &GameRun::ended, this, &Launcher::gameEnded);
}

// ---- Screens

void Launcher::begin() {
    m_file = m_store->value(QStringLiteral("file")).toInt() == 2 ? 2 : 1;
    if (discPath(m_file).isEmpty() && !discPath(3 - m_file).isEmpty())
        m_file = 3 - m_file;
    m_screen = hasGames() ? QStringLiteral("home") : QStringLiteral("first");
    emit screenChanged();
    // Mods that were still being added when the launcher was closed
    Mods(m_options.data).clearUnfinished();
    if (const QStringList cutOff = m_store->value(BeingAdded).toStringList(); !cutOff.isEmpty())
        say(cutOff.size() == 1 ? QStringLiteral("%1: Not Added. Add it again.").arg(cutOff.first()) : QStringLiteral("%1 Mods Not Added. Add them again.").arg(cutOff.size()));
    m_store->remove(BeingAdded);
    // A check that never came to its end, because the launcher was closed, goes on by itself
    for (int file = 1; file <= 2; file++)
        if (const QVariantMap disc = discs().value(file - 1).toMap(); disc.value(QStringLiteral("there")).toBool() && disc.value(QStringLiteral("state")).toString().isEmpty())
            if (const DiscVerdict verdict = identifyDisc(discPath(file)); verdict.kind == DiscVerdict::Plays)
                check(file, verdict.serial);
}

void Launcher::go(const QString &screen) {
    if (screen == m_screen)
        return;
    say({});
    // The way back leads over places. Questions, answers and lists of files that have done their work are none.
    static const QStringList passing{QStringLiteral("first"), QStringLiteral("checking"), QStringLiteral("error"), QStringLiteral("replace"),
                                     QStringLiteral("restore"), QStringLiteral("unsafe"), QStringLiteral("remove"), QStringLiteral("delete"), QStringLiteral("busy"),
                                     QStringLiteral("closing"), QStringLiteral("twin")};
    static const QStringList lists{QStringLiteral("scan"), QStringLiteral("browse")};
    const bool isChosen = lists.contains(m_screen) && screen != QLatin1String("error") && screen != QLatin1String("browse") && screen != QLatin1String("scan");
    if (!passing.contains(m_screen) && !isChosen)
        m_before << m_screen;
    if (screen == QLatin1String("home"))
        m_before.clear();
    else if (const qsizetype earlier = m_before.indexOf(screen); earlier >= 0)
        m_before.resize(earlier);
    m_screen = screen;
    m_cameBack = false;
    if (screen == QLatin1String("saves"))
        emit savesChanged();
    emit screenChanged();
    askAboutTwins();
}

void Launcher::back() {
    if (m_screen == QLatin1String("home") || (m_screen == QLatin1String("first") && !hasGames()))
        return;
    if (m_screen == QLatin1String("browse") && m_folder != QDir::homePath() && !QDir(m_folder).isRoot()) {
        m_folder = QFileInfo(m_folder).path();
        emit folderChanged();
        return;
    }
    if (m_screen == QLatin1String("twin") && m_whenYes) {                    // left without an answer: it is not added
        QDir(m_twins.first().folder).removeRecursively();
        m_twins.removeFirst();
    }
    const bool any = hasGames();
    const QString to = m_before.isEmpty() ? (any ? QStringLiteral("home") : QStringLiteral("first")) : m_before.takeLast();
    m_screen = any && to == QLatin1String("first") ? QStringLiteral("home") : to;
    m_cameBack = true;
    say({});
    emit screenChanged();
    askAboutTwins();
}

void Launcher::say(const QString &notice) {
    m_notice = notice;
    emit noticeChanged();
}

// ---- Which game

void Launcher::setFile(int file) {
    if (file == m_file || file < 1 || file > 2)
        return;
    m_file = file;
    m_store->setValue(QStringLiteral("file"), file);
    emit fileChanged();
    emit languageChanged();
    emit originalChanged();
    emit checkChanged();
}

// ---- Discs

QString Launcher::discPath(int file) const { return m_store->value(QStringLiteral("disc%1/path").arg(file)).toString(); }

QString Launcher::markOf(const QString &path) const {
    const QFileInfo info(path);
    return QStringLiteral("%1 %2").arg(info.size()).arg(info.lastModified().toSecsSinceEpoch());
}

QVariantList Launcher::discs() const {
    QVariantList both;
    for (int file = 1; file <= 2; file++) {
        const QString path = discPath(file), part = QStringLiteral("disc%1/").arg(file);
        const bool isKnown = m_store->value(part + QStringLiteral("mark")).toString() == markOf(path);
        const bool isReading = checkOf(file).thread && checkOf(file).thread->isRunning();
        const QString result = isReading ? QStringLiteral("reading") : isKnown ? m_store->value(part + QStringLiteral("result")).toString() : QString();
        both << QVariantMap{{QStringLiteral("path"), path},
                            {QStringLiteral("name"), QFileInfo(path).fileName()},
                            {QStringLiteral("there"), QFileInfo::exists(path)},
                            {QStringLiteral("state"), result},
                            {QStringLiteral("original"), originalOf(file)},
                            {QStringLiteral("language"), languageOf(file)}};
    }
    return both;
}

void Launcher::refuse(const DiscVerdict &verdict) {
    m_refusal = verdict;
    emit refused();
    go(QStringLiteral("error"));
}

bool Launcher::takeFile(const QString &path) {
    if (path.isEmpty() || running())
        return false;
    // Until a disc is there nothing can be told to belong to it
    if (hasMods() && hasGames() && ModAdder::isMeant(path)) {
        begunAdding(path);
        go(QStringLiteral("mods"));
        addMods();
        return true;
    }
    if (isCard(path)) {
        bringIn(path);
        return true;
    }
    const DiscVerdict verdict = identifyDisc(path);
    if (verdict.kind != DiscVerdict::Plays) {
        refuse(verdict);
        return false;
    }
    rememberDisc(m_store, path, verdict);
    check(verdict.file, verdict.serial);
    setFile(verdict.file);
    emit discsChanged();
    go(QStringLiteral("checking"));
    return true;
}

void Launcher::takeDiscs(const QStringList &paths) {
    if (paths.size() < 2 || running()) {
        takeFile(paths.value(0));
        return;
    }
    bool isTaken[2] = {};
    std::optional<DiscVerdict> refused;
    for (const QString &path : paths) {
        const DiscVerdict verdict = identifyDisc(path);
        if (verdict.kind != DiscVerdict::Plays) {
            refused = refused.value_or(verdict);
        } else if (!isTaken[verdict.file - 1]) {
            isTaken[verdict.file - 1] = true;
            rememberDisc(m_store, path, verdict);
            check(verdict.file, verdict.serial);
        }
    }
    if (isTaken[0] || isTaken[1]) {
        setFile(isTaken[0] ? 1 : 2);
        emit discsChanged();
        go(isTaken[0] && isTaken[1] ? QStringLiteral("home") : QStringLiteral("checking"));
    }
    if (refused)
        refuse(*refused);
}

void Launcher::checkAgain(int file) {
    if (QFileInfo::exists(discPath(file)))
        takeFile(discPath(file));
    else
        go(QStringLiteral("disc images"));
}

void Launcher::check(int file, const QString &serial) {
    Check &one = m_checks[file - 1];
    one.thread = std::make_unique<DiscCheck>(discPath(file), serial);
    one.done = one.all = 0;
    one.state = QStringLiteral("reading");
    connect(one.thread.get(), &DiscCheck::progressed, this, [this, &one](qint64 done, qint64 all) {
        one.done = done;
        one.all = all;
        emit checkChanged();
    });
    connect(one.thread.get(), &DiscCheck::finished, this, [this, file] { checkEnded(file); });
    emit checkChanged();
    one.thread->start();                   // at a lower priority a busy computer would never let it finish
    emit discsChanged();
}

void Launcher::checkEnded(int file) {
    Check &one = m_checks[file - 1];
    if (sender() != one.thread.get() || one.thread->result() == DiscCheck::Stopped)
        return;
    one.state = one.thread->result() == DiscCheck::Whole ? QStringLiteral("whole") : one.thread->result() == DiscCheck::Different ? QStringLiteral("different") : QStringLiteral("unreadable");
    m_store->setValue(QStringLiteral("disc%1/mark").arg(file), markOf(discPath(file)));
    m_store->setValue(QStringLiteral("disc%1/result").arg(file), one.state);
    emit checkChanged();
    emit discsChanged();
}

void Launcher::scan() {
    m_found.clear();
    m_games = 0;
    m_finder = std::make_unique<Finder>(m_options.searchFolders);
    connect(m_finder.get(), &Finder::found, this, [this](const QString &path) {
        const DiscVerdict verdict = identifyDisc(path);
        const bool isGame = verdict.kind == DiscVerdict::Plays;
        const QVariantMap entry{{QStringLiteral("path"), path}, {QStringLiteral("name"), QFileInfo(path).fileName()}, {QStringLiteral("isGame"), isGame}, {QStringLiteral("file"), isGame ? verdict.file : 0},
                                {QStringLiteral("what"), isGame ? QStringLiteral("File\u00a0%1").arg(verdict.file) : verdict.title}};
        m_found.insert(isGame ? m_games++ : m_found.size(), entry);             // what cannot be used comes last, with the reason
        emit foundChanged();
    });
    connect(m_finder.get(), &Finder::finished, this, &Launcher::foundChanged);
    m_finder->start(QThread::LowPriority);
    emit foundChanged();
    go(QStringLiteral("scan"));
}

void Launcher::takeUrls(const QList<QUrl> &urls) {
    const bool isAnyMod = hasMods() && hasGames() && std::any_of(urls.begin(), urls.end(), [](const QUrl &url) { return ModAdder::isMeant(url.toLocalFile()); });
    if (!isAnyMod) {
        QStringList paths;
        for (const QUrl &url : urls)
            paths << url.toLocalFile();
        std::any_of(paths.begin(), paths.end(), isCard) ? void(takeFile(paths.first())) : takeDiscs(paths);
        return;
    }
    // What else was dropped with mods is taken for one, so that the message names it
    for (const QUrl &url : urls)
        begunAdding(url.toLocalFile());
    go(QStringLiteral("mods"));
    addMods();
}

void Launcher::choose(const QString &kind) {
    const FileKind wanted = kind == QLatin1String("card") ? FileKind::Card : FileKind::Disc;
    showFileWindow(wanted, this, [this, kind](const QStringList &paths, const QString &fault) {
        if (!fault.isEmpty()) {
            qWarning("the system's window for files does not open, so our own list does: %s", qPrintable(fault));
            browse(kind);
        }
        takeDiscs(paths);
    });
}

void Launcher::browse(const QString &kind) {
    m_wanted = kind;
    m_folder = m_store->value(QStringLiteral("browse/") + kind).toString();                 // where the last one was
    if (m_folder.isEmpty() || !QFileInfo(m_folder).isDir())
        m_folder = QDir::homePath();
    emit folderChanged();
    go(QStringLiteral("browse"));
}

QString Launcher::folder() const {
    const QString name = QFileInfo(m_folder).fileName();
    return m_folder == QDir::homePath() ? QStringLiteral("Home") : name.isEmpty() ? m_folder : name;
}

QVariantList Launcher::entries() const {
    QVariantList entries;
    const QDir folder(m_folder);
    const auto isWanted = [this](const QFileInfo &file) {
        return m_wanted == QLatin1String("card") ? isCard(file.fileName()) : m_wanted == QLatin1String("mod") ? ModAdder::isWholeMod(file.filePath()) : Finder::mayBeADisc(file.fileName());
    };
    if (m_wanted == QLatin1String("mod") && m_folder != QDir::homePath() && !folder.isRoot())
        entries << QVariantMap{{QStringLiteral("name"), QStringLiteral("Add This Folder")}, {QStringLiteral("path"), m_folder}, {QStringLiteral("isFolder"), true}, {QStringLiteral("isThis"), true}};
    if (!folder.isRoot())
        entries << QVariantMap{{QStringLiteral("name"), QStringLiteral("Parent Folder")}, {QStringLiteral("path"), QFileInfo(m_folder).path()}, {QStringLiteral("isFolder"), true}};
    for (const QFileInfo &entry : folder.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::DirsFirst | QDir::Name | QDir::IgnoreCase))
        if ((entry.isDir() && !entry.isBundle()) || (!entry.isDir() && isWanted(entry)))
            entries << QVariantMap{{QStringLiteral("name"), entry.fileName()}, {QStringLiteral("path"), entry.filePath()}, {QStringLiteral("isFolder"), entry.isDir()}};
    return entries;
}

void Launcher::open(const QString &path) {
    if (!QFileInfo(path).isDir() || path == m_folder) {
        m_store->setValue(QStringLiteral("browse/") + m_wanted, path == m_folder ? QFileInfo(path).path() : m_folder);
        takeFile(path);
        return;
    }
    m_folder = path;
    emit folderChanged();
}

// ---- The game

bool Launcher::originalOf(int file) const { return gameSetting(settingsFile(file), QStringLiteral("original_mode"), QStringLiteral("off")) == QLatin1String("on"); }

void Launcher::setOriginal(bool on) {
    if (on != original() && !setGameSetting(settingsFile(m_file), QStringLiteral("original_mode"), on ? QStringLiteral("on") : QStringLiteral("off")))
        say(QStringLiteral("Couldn\u2019t Save Settings."));
    emit originalChanged();
    emit discsChanged();
}

QString Launcher::settingsFile(int file) const { return home(file) + QStringLiteral("/settings.txt"); }

QString Launcher::languageOf(int file) const { return gameSetting(settingsFile(file), QStringLiteral("language"), QStringLiteral("english")); }

void Launcher::setLanguage(const QString &language) {
    if (language == this->language())
        return;
    if (!setGameSetting(settingsFile(m_file), QStringLiteral("language"), language))
        say(QStringLiteral("Couldn\u2019t Save Settings."));
    emit languageChanged();
    emit discsChanged();
}

void Launcher::play(bool originalOnce) {
    if (running())
        return;
    if (adding())
        ask(QStringLiteral("busy"), QStringLiteral("Still Adding Mods"), {}, [this, originalOnce] { back(); playNow(originalOnce); });
    else
        playNow(originalOnce);
}

void Launcher::playNow(bool originalOnce) {
    m_originalOnce = originalOnce;
    const DiscVerdict verdict = identifyDisc(discPath(m_file));
    if (verdict.kind != DiscVerdict::Plays) {
        refuse(verdict);
        return;
    }
    if (savesOf(m_file).backUpAroundGame().isEmpty())
        startGame(verdict.serial);
    else
        ask(QStringLiteral("unsafe"), QStringLiteral("Couldn\u2019t Create Backup"), QStringLiteral("Check disk space and folder permissions."),
            [this, serial = verdict.serial] { back(); startGame(serial); });
}

void Launcher::playDisc(int file, const QString &path) {
    if (!path.isEmpty() && path != discPath(file)) {
        const DiscVerdict verdict = identifyDisc(path);
        if (verdict.kind != DiscVerdict::Plays) {
            refuse(verdict);
            return;
        }
        rememberDisc(m_store, path, verdict);
        file = verdict.file;
        emit discsChanged();
    }
    setFile(file);
    play(false);
}

void Launcher::startGame(const QString &serial) {
    const QString mods = hasMods() ? Mods(m_options.data).writeList(m_file) : QString();
    m_open = std::make_unique<QLockFile>(openMark(m_file));
    m_open->setStaleLockTime(0);                           // however long it is played
    m_open->tryLock();
    m_run.start({m_file, m_options.games.value(m_file - 1), discPath(m_file), home(m_file), serial, original(), m_originalOnce, mods, m_options.gameArguments});
}

bool Launcher::mayRestart() const {
    if (running() || adding() || !m_twins.isEmpty())
        return false;
    for (int file = 1; file <= 2; file++) {
        QLockFile open(openMark(file));
        open.setStaleLockTime(0);
        if (!open.tryLock() && open.error() == QLockFile::LockFailedError)
            return false;
    }
    return true;
}

void Launcher::gameEnded() {
    m_open.reset();
    // DATA CONVERT of one game can have written into the other's save
    QString fault;
    for (int file = 1; file <= 2; file++)
        if (const QString wrong = savesOf(file).state().there ? savesOf(file).backUpAroundGame() : QString(); !wrong.isEmpty())
            fault = wrong;
    if (!fault.isEmpty())
        say(fault);
    emit runningChanged();
    emit savesChanged();
    emit languageChanged();
    emit originalChanged();                                // the game has a row for it as well
    emit discsChanged();
    if (m_run.wentWrong())
        go(QStringLiteral("stopped"));
    else if (m_screen != QLatin1String("home"))
        go(QStringLiteral("home"));
}

void Launcher::saveReport() {
    const QString path = m_options.desktop + QStringLiteral("/OpenOutbreak Report %1.txt").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss")));
    QFile file(path);
    const bool good = file.open(QIODevice::WriteOnly) && file.write(m_run.report(true).toUtf8()) >= 0 && file.flush();
    say(good ? QStringLiteral("Report Saved to Desktop") : QStringLiteral("Couldn\u2019t Save Report."));
}

void Launcher::copyReport() {
    QGuiApplication::clipboard()->setText(m_run.report(true));
    say(QStringLiteral("Copied to Clipboard"));
}

void Launcher::makeShortcut(int file) {
    QString fault;
    const QString path = ::makeShortcut(m_options.desktop, file, m_options.forShortcuts, &fault);
    say(path.isEmpty() ? fault : QStringLiteral("Shortcut Created"));
}

// ---- Profiles

QString Launcher::profile() const {
    const QList<Profile> all = m_profiles.all();
    const auto found = std::find_if(all.begin(), all.end(), [this](const Profile &one) { return one.folder == m_profile; });
    return found == all.end() ? all.first().name : found->name;
}

void Launcher::setProfile(const QString &folder, bool isKept) {
    m_profile = folder;
    if (isKept)
        m_store->setValue(QStringLiteral("profile"), folder);
    emit profileChanged();
    emit savesChanged();
    emit languageChanged();
    emit originalChanged();
    emit discsChanged();
}

bool Launcher::useProfile(const QString &name) {
    for (const Profile &one : m_profiles.all())
        if (one.name.compare(name.simplified().normalized(QString::NormalizationForm_C), Qt::CaseInsensitive) == 0) {
            setProfile(one.folder, false);
            return true;
        }
    return false;
}

void Launcher::changeProfile(int by) {
    const QList<Profile> all = m_profiles.all();
    qsizetype at = 0;
    while (at < all.size() - 1 && all[at].folder != m_profile)
        at++;
    say({});
    setProfile(all[(at + (by < 0 ? all.size() - 1 : 1)) % all.size()].folder, true);
}

bool Launcher::newProfile() {
    QString folder;
    const QString fault = m_profiles.add(m_profiles.freeName(), &folder);
    say(fault);
    if (fault.isEmpty())
        setProfile(folder, true);
    return fault.isEmpty();
}

void Launcher::renameProfile(const QString &name) {
    say(m_profiles.rename(m_profile, name));
    emit profileChanged();
}

void Launcher::deleteProfile() {
    ask(QStringLiteral("delete"), QStringLiteral("Delete %1?").arg(profile()), QStringLiteral("A backup stays in the folder Deleted Profiles."), [this] {
        const QString fault = m_profiles.remove(m_profile);
        if (fault.isEmpty())
            setProfile(m_profiles.all().first().folder, true);
        go(QStringLiteral("saves"));
        say(fault.isEmpty() ? QStringLiteral("Profile Deleted") : fault);
    });
}

// ---- Saves

Saves Launcher::savesOf(int file) const { return Saves(home(file), QLatin1String(codes[file - 1])); }

static QString nameOf(int file) { return QStringLiteral("File\u00a0%1").arg(file); }

QVariantList Launcher::saves() const {
    QVariantList all;
    for (int file = 1; file <= 2; file++) {
        const SaveState state = savesOf(file).state();
        if (!state.there && savesOf(file).backUps().isEmpty() && (file == 1 ? discPath(1).isEmpty() && !discPath(2).isEmpty() : discPath(2).isEmpty()))
            continue;
        const QString size = QStringLiteral("%1 KB").arg((state.size + 1023) / 1024), date = dateInWords(state.changed);
        all << QVariantMap{{QStringLiteral("file"), file}, {QStringLiteral("name"), nameOf(file)}, {QStringLiteral("there"), state.there},
                           {QStringLiteral("words"), date.isEmpty() ? size : date + QStringLiteral(" \u00b7 ") + size}};
    }
    return all;
}

QStringList Launcher::backUpWords(int file) const {
    QList<QDateTime> dates;
    for (const BackUp &backUp : savesOf(file).backUps())
        dates << backUp.when;
    return datesInWords(dates);
}

QVariantList Launcher::backUps() const {
    QVariantList all;
    const bool isOfBoth = saves().size() > 1;
    for (int file = 1; file <= 2; file++) {
        const QList<BackUp> backUps = savesOf(file).backUps();
        const QStringList words = backUpWords(file);
        for (qsizetype i = 0; i < backUps.size(); i++) {
            QStringList kind;
            if (isOfBoth)
                kind << nameOf(file);
            if (!backUps[i].isPlayers)
                kind << QStringLiteral("Automatic");
            all << QVariantMap{{QStringLiteral("file"), file}, {QStringLiteral("when"), backUps[i].when}, {QStringLiteral("words"), words[i]},
                               {QStringLiteral("kind"), kind.join(QStringLiteral(" \u00b7 "))}};
        }
    }
    return all;
}

void Launcher::backUp(int file) {
    bool isNew = false;
    const QString fault = savesOf(file).backUpForPlayer(&isNew);
    say(!fault.isEmpty() ? fault : isNew ? QStringLiteral("Backup Complete") : QStringLiteral("Already Backed Up"));
    emit savesChanged();
}

void Launcher::ask(const QString &screen, const QString &title, const QString &words, std::function<void()> whenYes, std::function<void()> whenNo) {
    m_questionTitle = title;
    m_questionWords = words;
    m_whenYes = std::move(whenYes);
    m_whenNo = std::move(whenNo);
    go(screen);
}

void Launcher::answerYes() {
    m_whenNo = nullptr;
    if (const auto goOn = std::exchange(m_whenYes, nullptr))
        goOn();
}

void Launcher::answerNo() {
    const auto goOn = std::exchange(m_whenNo, nullptr);
    if (goOn) {
        m_whenYes = nullptr;
        goOn();
    } else {
        back();
    }
}

bool Launcher::mayClose() {
    if ((!adding() && m_twins.isEmpty()) || m_screen == QLatin1String("closing"))
        return true;
    ask(QStringLiteral("closing"), QStringLiteral("Still Adding Mods"), {}, [] { QCoreApplication::quit(); });
    return false;
}

void Launcher::putBack(int file, const QDateTime &when) {
    if (!savesOf(file).state().there) {
        takeBackUp(file, when);
        return;
    }
    const QList<BackUp> all = savesOf(file).backUps();
    const auto chosen = std::find_if(all.begin(), all.end(), [&when](const BackUp &backUp) { return backUp.when == when; });
    if (chosen == all.end())
        return;
    ask(QStringLiteral("restore"), QStringLiteral("Restore %1 Save?").arg(nameOf(file)),
        QStringLiteral("Backup from %1. Your current save will be backed up.").arg(backUpWords(file)[chosen - all.begin()]), [this, file, when] { takeBackUp(file, when); });
}

void Launcher::takeBackUp(int file, const QDateTime &when) {
    const QString fault = savesOf(file).putBack(when);
    if (m_screen == QLatin1String("restore"))
        back();                                            // to the line that was chosen
    say(fault.isEmpty() ? QStringLiteral("Save Restored") : fault);
    emit savesChanged();
}

void Launcher::bringIn(const QString &cardImage) {
    QList<int> replaced;
    for (int file = 1; file <= 2; file++) {
        int found = 0;
        if (savesOf(file).look(cardImage, &found).isEmpty() && found && savesOf(file).state().there)
            replaced << file;
    }
    if (replaced.isEmpty()) {
        takeCard(cardImage);
        return;
    }
    const QString date = dateInWords(savesOf(replaced.first()).state().changed);
    const bool isOne = replaced.size() == 1;
    ask(QStringLiteral("replace"), isOne ? QStringLiteral("Replace %1 Save?").arg(nameOf(replaced.first())) : QStringLiteral("Replace File\u00a01 and File\u00a02 Saves?"),
        !isOne ? QStringLiteral("Your current saves will be backed up.") : date.isEmpty() ? QStringLiteral("Your current save will be backed up.")
                                                                                : QStringLiteral("Your save from %1 will be backed up.").arg(date),
        [this, cardImage] { takeCard(cardImage); });
}

void Launcher::takeCard(const QString &cardImage) {
    // A damaged save of one game keeps the other's out as well: nothing comes from a card that cannot be trusted
    QString fault;
    QStringList brought;
    for (int file = 1, found = 0; file <= 2 && fault.isEmpty(); file++)
        fault = savesOf(file).look(cardImage, &found);
    for (int file = 1; file <= 2 && fault.isEmpty(); file++) {
        int count = 0;
        fault = savesOf(file).bringIn(cardImage, &count);
        if (count)
            brought << nameOf(file);
    }
    go(QStringLiteral("saves"));
    say(!fault.isEmpty() ? fault : brought.isEmpty() ? QStringLiteral("No Biohazard Outbreak Save Found")
        : brought.size() > 1 ? QStringLiteral("File\u00a01 and File\u00a02 Saves Imported") : QStringLiteral("%1 Save Imported").arg(brought.first()));
    emit savesChanged();
}

void Launcher::openSavesFolder() {
    const bool isBoth = saves().size() > 1;                // then the folder with both in it
    if (!isBoth)
        QDir().mkpath(savesOf(m_file).folder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(isBoth ? m_profiles.homeOf(m_profile) : home(m_file)));
}

// ---- Mods

namespace {
const QString other = QStringLiteral("Other");

QString nameOfCharacter(const QString &file) {
    static const char *const names[] = {"Kevin", "Mark", "Jim", "George", "David", "Alyssa", "Yoko", "Cindy"};
    const int who = file.mid(1, 2).toInt();
    return file.startsWith(u'P') && who < int(std::size(names)) ? QLatin1String(names[who]) : other;
}

int outfitOf(const QString &file) { return file.mid(4, 2).toInt() + 1; }
QString numberOf(const QString &file) { return file.section(u'.', 0, 0); }       // N86: other people have no names on the disc

QString replacedBy(const ModModel &model) {
    const QString person = nameOfCharacter(model.replaces);
    return person == other ? numberOf(model.replaces) : QStringLiteral("%1, Outfit %2").arg(person).arg(outfitOf(model.replaces));
}

QString hiddenWords(const QList<Mod> &all, const QString &id) {
    const Mods::Hidden hidden = Mods::hidden(all, id);
    if (hidden.by.isEmpty())
        return {};
    const QString words = hidden.isWhole ? QStringLiteral("Overridden by %1") : QStringLiteral("Partly Overridden by %1");
    return words.arg(hidden.by.size() == 1 ? hidden.by.first() : QStringLiteral("%1 and %2 more").arg(hidden.by.first()).arg(hidden.by.size() - 1));
}

QString sizeInWords(qint64 bytes) {
    if (bytes < 1'000'000)
        return QStringLiteral("%1 KB").arg((bytes + 999) / 1000);
    const bool isLarge = bytes >= 1'000'000'000;
    const double size = double(bytes) / (isLarge ? 1e9 : 1e6);
    return (isLarge ? QStringLiteral("%1 GB") : QStringLiteral("%1 MB")).arg(size, 0, 'f', size < 10 ? 1 : 0);
}

QString wordsOf(const Mod &mod) {
    QStringList words;
    if (!mod.textures.isEmpty())
        words << QStringLiteral("Textures");
    if (!mod.models.isEmpty())
        words << QStringLiteral("Character");
    for (qsizetype i = 0; i < std::min<qsizetype>(2, mod.models.size()); i++)
        words << replacedBy(mod.models[i]);
    if (mod.models.size() > 2)
        words << QStringLiteral("%1 more").arg(mod.models.size() - 2);
    for (const int game : {1, 2})
        if (mod.games.contains(game))
            words << nameOf(game);
    return (words << sizeInWords(mod.size)).join(QStringLiteral(" \u00b7 "));
}
}

// The files that a step in one of the two rows goes through. Row person: one for each of the eight that it fits, and one for all others. The other row: that
// person's outfits, or the other people.
static QStringList choicesOf(const ModModel &model, const QString &row) {
    QStringList files, seen;
    const QString now = nameOfCharacter(model.replaces);
    for (const QString &file : model.canReplace) {
        const QString person = nameOfCharacter(file);
        if (row != QLatin1String("person")) {
            if (person == now)
                files << file;
        } else if (person == now ? file == model.replaces : !seen.contains(person) && person != now) {
            files << file;
            seen << person;
        }
    }
    return files;
}

QVariantList Launcher::mods() const {
    const Mods store(m_options.data);
    const QList<Mod> all = store.all();
    QVariantList rows;
    for (const Mod &mod : all) {
        const QString preview = store.folderOf(mod.id) + QStringLiteral("/preview.png");
        rows << QVariantMap{{QStringLiteral("id"), mod.id}, {QStringLiteral("name"), mod.name}, {QStringLiteral("on"), mod.isOn},
                            {QStringLiteral("words"), wordsOf(mod)}, {QStringLiteral("hidden"), hiddenWords(all, mod.id)},
                            {QStringLiteral("preview"), QFileInfo::exists(preview) ? QUrl::fromLocalFile(preview) : QUrl()}};
    }
    return rows;
}

QVariantMap Launcher::mod() const {
    const QList<Mod> all = Mods(m_options.data).all();
    const auto found = std::find_if(all.begin(), all.end(), [this](const Mod &mod) { return mod.id == m_modId; });
    if (found == all.end())
        return {};
    const QLocale numbers(QLocale::English);
    QVariantMap mod{{QStringLiteral("name"), found->name}, {QStringLiteral("on"), found->isOn}, {QStringLiteral("words"), wordsOf(*found)},
                    {QStringLiteral("first"), found == all.begin()}, {QStringLiteral("last"), found + 1 == all.end()}, {QStringLiteral("hidden"), hiddenWords(all, m_modId)},
                    {QStringLiteral("textures"), found->textures.size() == found->texturesSeen ? QString() : QStringLiteral("%1 of %2 textures fit this game").arg(numbers.toString(found->textures.size()), numbers.toString(found->texturesSeen))}};
    if (found->models.size() != 1)
        return mod;
    const ModModel &model = found->models.first();
    const QString person = nameOfCharacter(model.replaces);
    mod.insert(QStringLiteral("person"), person);
    mod.insert(QStringLiteral("canPerson"), choicesOf(model, QStringLiteral("person")).size() > 1);
    if (person == other)
        mod.insert(QStringLiteral("other"), numberOf(model.replaces));
    else
        mod.insert(QStringLiteral("outfit"), QString::number(outfitOf(model.replaces)));
    mod.insert(QStringLiteral("canRest"), choicesOf(model, QStringLiteral("rest")).size() > 1);
    return mod;
}

void Launcher::begunAdding(const QString &path) {
    m_modsToAdd << path;
    m_store->setValue(BeingAdded, m_store->value(BeingAdded).toStringList() << ModAdder::nameOf(path));
}

void Launcher::addMods() {
    if (adding() || m_modsToAdd.isEmpty())
        return;
    QList<DiscToMatch> all;
    for (int file = 1; file <= 2; file++)
        if (const QString path = discPath(file); QFileInfo::exists(path)) {
            all << DiscToMatch{file, path, markOf(path), m_options.data + QStringLiteral("/disc%1.contents").arg(file)};
        }
    if (!m_added.count && m_added.notes.isEmpty())
        say({});
    m_addingPart = 0;
    m_adder = std::make_unique<ModAdder>(m_modsToAdd.takeFirst(), m_options.data, all);
    connect(m_adder.get(), &ModAdder::progressed, this, [this](double part) { m_addingPart = part; emit addingChanged(); });
    connect(m_adder.get(), &ModAdder::finished, this, &Launcher::modAdded);
    m_adder->start();
    emit addingChanged();
}

void Launcher::modAdded() {
    if (!m_adder || sender() != m_adder.get())
        return;
    const Mod mod = m_adder->mod();
    const Mods store(m_options.data);
    if (!m_adder->title().isEmpty()) {
        m_added.notes << QStringLiteral("%1: %2").arg(mod.source, m_adder->words().isEmpty() ? m_adder->title() : m_adder->title() + QStringLiteral(". ") + m_adder->words());
    } else if (!Mods::twinOf(store.all(), mod).isEmpty()) {
        m_twins << ReadyMod{mod, m_adder->ready()};
    } else {
        m_twins.prepend({mod, m_adder->ready()});
        addReady({});
    }
    if (m_adder->title().isEmpty() ? m_twins.isEmpty() || m_twins.last().mod.id != mod.id : true) {        // one that waits for an answer is not done
        QStringList names = m_store->value(BeingAdded).toStringList();
        names.removeOne(mod.source);
        m_store->setValue(BeingAdded, names);
    }
    emit addingChanged();
    addMods();
    if (!adding())
        tellAdded();
}

void Launcher::addReady(const QString &instead) {
    const ReadyMod ready = m_twins.takeFirst();
    const Mod &mod = ready.mod;
    if (!Mods(m_options.data).add(mod, ready.folder, instead)) {
        QDir(ready.folder).removeRecursively();
        m_added.notes << QStringLiteral("%1: Couldn\u2019t Add Mod. Check disk space and folder permissions.").arg(mod.source);
    } else if (mod.textures.size() < mod.texturesSeen) {
        const QLocale numbers(QLocale::English);
        m_added.count++;
        m_added.notes << QStringLiteral("%1: %2 of %3 textures fit this game").arg(mod.name, numbers.toString(mod.textures.size()), numbers.toString(mod.texturesSeen));
    } else {
        m_added.count++;
        if (m_added.count == 1 && m_added.notes.isEmpty())
            m_added.only = mod.name;
    }
    emit modsChanged();
}

// One message for all that came in together. A single one can say more
void Launcher::tellAdded() {
    if (!m_twins.isEmpty()) {
        askAboutTwins();
        if (m_screen != QLatin1String("twin"))
            say(QStringLiteral("%1: Already Added").arg(m_twins.first().mod.source));
        return;
    }
    const auto [count, notes, only] = std::exchange(m_added, {});
    m_store->remove(BeingAdded);
    if (count + notes.size() == 0)
        return;
    if (count == 1 && notes.isEmpty()) {
        say(QStringLiteral("%1 Added").arg(only));
    } else if (notes.size() == 1 && count <= 1) {
        say(notes.first());
    } else {
        QStringList lines;
        if (count)
            lines << QStringLiteral("%1 added").arg(count);
        for (const QString &note : notes)
            lines << note.section(QStringLiteral(". "), 0, 0);                // what to do about each would be too much here
        say(lines.join(QStringLiteral(". ")));
    }
}

// Only on the page Mods: elsewhere the player is busy with something else
void Launcher::askAboutTwins() {
    if (m_twins.isEmpty() || adding() || running() || m_screen != QLatin1String("mods"))
        return;
    const QString old = Mods::twinOf(Mods(m_options.data).all(), m_twins.first().mod);
    if (old.isEmpty()) {                                       // it has been removed since
        addReady({});
        tellAdded();
        return;
    }
    const auto go_on = [this](const QString &instead) {
        if (instead.isEmpty())
            m_twins.first().mod.name += QStringLiteral(" (2)");
        addReady(instead);
        back();
        tellAdded();
    };
    ask(QStringLiteral("twin"), QStringLiteral("Already Added"), m_twins.first().mod.source, [go_on, old] { go_on(old); }, [go_on] { go_on({}); });
}

void Launcher::changeMod(const std::function<void(QList<Mod> &, qsizetype)> &change) {
    const Mods store(m_options.data);
    QList<Mod> all = store.all();
    for (qsizetype i = 0; i < all.size(); i++)
        if (all[i].id == m_modId) {
            change(all, i);
            if (!store.keep(all))
                say(QStringLiteral("Couldn\u2019t Save Settings."));
            break;
        }
    emit modsChanged();
}

void Launcher::turnMod(const QString &id) {
    m_modId = id;
    changeMod([](QList<Mod> &all, qsizetype at) { all[at].isOn = !all[at].isOn; });
}

void Launcher::placeMod(const QString &id, int place) {
    m_modId = id;
    changeMod([place](QList<Mod> &all, qsizetype at) { all.move(at, std::clamp<qsizetype>(place, 0, all.size() - 1)); });
}

void Launcher::openMod(const QString &id) {
    m_modId = id;
    emit modsChanged();
    go(QStringLiteral("mod"));
}

void Launcher::renameMod(const QString &name) {
    if (const QString wanted = name.simplified().left(60); !wanted.isEmpty())
        changeMod([&wanted](QList<Mod> &all, qsizetype at) { all[at].name = wanted; });
}

void Launcher::moveMod(int by) {
    changeMod([by](QList<Mod> &all, qsizetype at) {
        if (at + by >= 0 && at + by < all.size())
            all.move(at, at + by);
    });
}

void Launcher::changeReplaced(const QString &row, int by) {
    changeMod([&row, by](QList<Mod> &all, qsizetype at) {
        if (all[at].models.size() != 1)
            return;
        ModModel &model = all[at].models.first();
        const QStringList files = choicesOf(model, row);
        const qsizetype count = files.size();
        const QString next = count ? files[(files.indexOf(model.replaces) + (by < 0 ? count - 1 : 1)) % count] : model.replaces;
        // The same outfit of the next person, when there is one
        const QString same = next.left(4) + model.replaces.mid(4);
        model.replaces = row == QLatin1String("person") && next.startsWith(u'P') && model.canReplace.contains(same) ? same : next;
    });
}

void Launcher::openModFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(Mods(m_options.data).folderOf(m_modId))); }

void Launcher::removeMod() {
    const QString name = mod().value(QStringLiteral("name")).toString();
    ask(QStringLiteral("remove"), QStringLiteral("Remove %1?").arg(name), QStringLiteral("Your download stays."), [this, name] {
        const bool isGone = Mods(m_options.data).remove(m_modId);
        go(QStringLiteral("mods"));
        say(isGone ? QStringLiteral("%1 Removed").arg(name) : QStringLiteral("%1: Couldn\u2019t Remove Mod").arg(name));
        emit modsChanged();
    });
}
