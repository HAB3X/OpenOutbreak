// The parts of the launcher that work without a window. Small disc images are made here; what needs a real disc or a real memory card takes
// the player's own (OUTBREAK_IMAGE, OUTBREAK_IMAGE_2, OUTBREAK_PS2_CARD) and is skipped without one.
#include "archive.h"
#include "card_image.h"
#include "dates.h"
#include "disc_check.h"
#include "finder.h"
#include "game_settings.h"
#include "game_run.h"
#include "installed.h"
#include "known_disc.h"
#include "disc_contents.h"
#include "disc_image.h"
#include "made_discs.h"
#include "model_check.h"
#include "mods.h"
#include "made_saves.h"
#include "save_check.h"
#include "profiles.h"
#include "release.h"
#include "saves.h"
#include "shortcut.h"
#include "start_options.h"
#include "web.h"

#include <QDirIterator>

#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {
QString write(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() ? path : QString();
}

QByteArray contents(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(none)");
}
}

class LauncherTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_folder;
    QString at(const char *name) const { return m_folder.filePath(QLatin1String(name)); }

private slots:
    void discsAreToldApart_data() {
        QTest::addColumn<QByteArray>("image");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("file");
        QTest::addColumn<QString>("title");
        using V = DiscVerdict;
        QTest::newRow("American 1") << gameDisc("SLUS_207.65") << int(V::KnownNotYet) << 1 << "Unsupported Region";
        QTest::newRow("American 2") << gameDisc("SLUS_209.84") << int(V::KnownNotYet) << 2 << "Unsupported Region";
        QTest::newRow("European 1") << gameDisc("SLES_515.89") << int(V::KnownNotYet) << 1 << "Unsupported Region";
        QTest::newRow("European 2") << gameDisc("SLES_533.19") << int(V::KnownNotYet) << 2 << "Unsupported Region";
        QTest::newRow("changed 1") << gameDisc("SLPM_654.28") << int(V::Changed) << 1 << "Disc Image Modified";
        QTest::newRow("another game") << gameDisc("SLPM_123.45") << int(V::OtherGame) << 0 << "Unsupported Disc";
        QTest::newRow("no game") << discOf({{"README.TXT;1", "hello"}}) << int(V::OtherGame) << 0 << "Unsupported Disc";
        QTest::newRow("no disc") << QByteArray(100000, 'x') << int(V::NotAnImage) << 0 << "Unsupported Format";
        QTest::newRow("empty") << QByteArray() << int(V::NotAnImage) << 0 << "Unsupported Format";
        QTest::newRow("cut off") << gameDisc("SLPM_654.28").chopped(Sector) << int(V::NotComplete) << 1 << "Incomplete Disc Image";
        QTest::newRow("like a CD") << QByteArray::fromHex("00ffffffffffffffffffff00") + QByteArray(100000, '\0') << int(V::NotAnImage) << 0 << "Unsupported Format";
    }
    void discsAreToldApart() {
        QFETCH(QByteArray, image);
        QFETCH(QString, title);
        const DiscVerdict verdict = identifyDisc(write(at("some.iso"), image));
        QCOMPARE(QString(verdict.title).replace(QChar::Nbsp, u' '), title);
        QTEST(int(verdict.kind), "kind");
        QTEST(verdict.file, "file");
        QVERIFY(!verdict.words.isEmpty());
        QVERIFY(!verdict.words.contains(QLatin1String("download"), Qt::CaseInsensitive));
    }
    void aCueStandsForItsBin() {
        write(at("a disc.bin"), gameDisc("SLUS_207.65"));
        QCOMPARE(identifyDisc(write(at("a.cue"), "FILE \"a disc.bin\" BINARY\r\n  TRACK 01 MODE1/2048\r\n")).kind, DiscVerdict::KnownNotYet);
        QCOMPARE(identifyDisc(write(at("b.cue"), "FILE \"gone.bin\" BINARY\r\n")).title, QStringLiteral("Missing BIN File"));
        QCOMPARE(identifyDisc(at("gone.iso")).kind, DiscVerdict::Gone);
        QCOMPARE(identifyDisc(m_folder.path()).words, QStringLiteral("Folders aren\u2019t supported. Select an ISO or BIN/CUE file."));
        const QString words = identifyDisc(QDir::homePath() + QStringLiteral("/a folder/with many/more folders below/and more/of them/gone.iso")).words;
        QVERIFY(words.startsWith(QStringLiteral("Last location: ~/a folder/")) && words.endsWith(QStringLiteral("/of them/gone.iso")) && words.contains(u'\u2026'));
    }
    // A damaged image may say anything of itself; every byte of its description is tried with the worst values
    void damagedImagesAreRefused() {
        const QByteArray good = gameDisc("SLPM_654.28");
        for (const qsizetype start : {qsizetype(16 * Sector), qsizetype(17 * Sector)})
            for (qsizetype i = start; i < start + 200; i++)
                for (const char value : {'\xff', '\x7f', '\0', '\1'}) {
                    QByteArray bad = good;
                    bad[i] = value;
                    QVERIFY(identifyDisc(write(at("bad.iso"), bad)).kind != DiscVerdict::Plays);
                }
    }
    void membersOfArchivesAreFound() {
        QByteArray inner = "AFS" + QByteArray(1, '\0') + QByteArray(2 * Sector - 4, '\0');
        put(inner, 4, 1);
        put(inner, 8, Sector);
        put(inner, 12, 5);
        put(inner, 16, Sector + 100);
        inner.replace(Sector, 5, "movie");
        inner.replace(Sector + 100, 5, "a.sfd");
        write(at("archive.iso"), discOf({{"BIG.DAT;1", inner}}));
        DiscImage image(at("archive.iso"));
        const auto member = image.find(QStringLiteral("BIG.DAT/a.sfd"));
        QVERIFY(member);
        QCOMPARE(image.read(*member), "movie");
        QVERIFY(!image.find(QStringLiteral("BIG.DAT/b.sfd")));
        QVERIFY(!image.find(QStringLiteral("BIG.DAT/a.sfd/c")));
    }
    void theRealDiscs_data() {
        QTest::addColumn<QString>("image");
        QTest::addColumn<int>("file");
        QTest::newRow("File 1") << qEnvironmentVariable("OUTBREAK_IMAGE") << 1;
        QTest::newRow("File 2") << qEnvironmentVariable("OUTBREAK_IMAGE_2") << 2;
    }
    void theRealDiscs() {
        QFETCH(QString, image);
        QFETCH(int, file);
        if (image.isEmpty())
            QSKIP("no image of this disc was named");
        const DiscVerdict verdict = identifyDisc(image);
        QCOMPARE(verdict.kind, DiscVerdict::Plays);
        QCOMPARE(verdict.file, file);
        DiscCheck check(image, verdict.serial);
        QSignalSpy progress(&check, &DiscCheck::progressed);
        check.start();
        QVERIFY(check.wait(600'000));
        QCOMPARE(check.differing(), QStringList());
        QCOMPARE(check.result(), DiscCheck::Whole);
        QVERIFY(DiscImage(image).find(QStringLiteral("NETBIO01.DAT/adxsnd.afs/PS2select.sfd")));
    }
    void aChangedFileIsNamed() {
        write(at("changed.iso"), gameDisc("SLPM_654.28"));
        DiscCheck check(at("changed.iso"), QStringLiteral("SLPM-65428"));
        check.start();
        QVERIFY(check.wait(10'000));
        QCOMPARE(check.result(), DiscCheck::Different);
        QVERIFY(check.differing().contains(QStringLiteral("SLPM_654.28")));
        QVERIFY(check.differing().contains(QStringLiteral("NETBIO00.DAT")));
    }

    void savesAreBackedUpAndPutBack() {
        const QString home = at("home"), save = home + QStringLiteral("/saves/BISLPM-65428NETBIO/data");
        Saves saves(home, QStringLiteral("BISLPM-65428"));
        bool isNew = false;
        QVERIFY(!saves.state().there);
        QCOMPARE(saves.backUpForPlayer(&isNew), QString());
        QVERIFY(!isNew && saves.backUps().isEmpty());
        write(save, "one");
        QCOMPARE(saves.backUpForPlayer(&isNew), QString());
        QVERIFY(isNew);
        QCOMPARE(saves.backUpForPlayer(&isNew), QString());
        QVERIFY(!isNew);
        QCOMPARE(saves.backUps().size(), 1);
        write(save, "two");
        const QDateTime one = saves.backUps().first().when;
        QCOMPARE(saves.putBack(one), QString());
        QCOMPARE(contents(save), "one");
        QCOMPARE(saves.backUps().size(), 2);              // "two" was kept before
        const QDateTime two = saves.backUps().first().when;
        // To and fro, as a double click did: nothing new is stored, and nothing goes
        for (int i = 0; i < 20; i++)
            QCOMPARE(saves.putBack(i % 2 ? one : two), QString());
        QCOMPARE(saves.backUps().size(), 2);
        QVERIFY(!saves.putBack(QDateTime::currentDateTime().addYears(-1)).isEmpty());
        QCOMPARE(contents(save), "one");
        QCOMPARE(QDir(home).entryList(QDir::Dirs | QDir::NoDotAndDotDot), (QStringList{QStringLiteral("backups"), QStringLiteral("saves")}));
    }
    void onlyAutomaticBackUpsGo() {
        const QString home = at("many"), save = home + QStringLiteral("/saves/BISLPM-65428NETBIO/data");
        Saves saves(home, QStringLiteral("BISLPM-65428"));
        bool isNew = false;
        const auto players = [&saves] {
            const QList<BackUp> all = saves.backUps();
            return std::count_if(all.begin(), all.end(), [](const BackUp &backUp) { return backUp.isPlayers; });
        };
        write(save, "turned");
        QCOMPARE(saves.backUpAroundGame(), QString());
        QCOMPARE(players(), 0);
        QCOMPARE(saves.backUpForPlayer(&isNew), QString());       // the player asks for one that is there: from now on it is theirs
        QCOMPARE(players(), 1);
        for (int i = 0; i < 12; i++) {
            write(save, "mine" + QByteArray::number(i));
            QCOMPARE(saves.backUpForPlayer(&isNew), QString());
        }
        for (int i = 0; i < 15; i++) {
            write(save, "game" + QByteArray::number(i));
            QCOMPARE(saves.backUpAroundGame(), QString());
        }
        QCOMPARE(players(), 13);
        QCOMPARE(saves.backUps().size(), 13 + int(Saves::MostAutomatic));
        // To restore never pushes one out
        const QDateTime oldest = saves.backUps().last().when;
        write(save, "new");
        QCOMPARE(saves.putBack(oldest), QString());
        QCOMPARE(contents(save), "turned");
        QCOMPARE(saves.backUps().size(), 14 + int(Saves::MostAutomatic));
    }
    // Nothing is lost when no copy can be made
    void savesStayWhenTheDiskRefuses() {
        const QString home = at("locked"), save = home + QStringLiteral("/saves/BISLPM-65428NETBIO/data");
        write(save, "mine");
        QDir().mkpath(home + QStringLiteral("/backups"));
        QFile(home + QStringLiteral("/backups")).setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        Saves saves(home, QStringLiteral("BISLPM-65428"));
        bool isNew = false;
        const QString fault = saves.backUpForPlayer(&isNew);
        int count = 0;
        const QString card = qEnvironmentVariable("OUTBREAK_PS2_CARD");
        const QString second = card.isEmpty() ? fault : saves.bringIn(card, &count);
        QFile(home + QStringLiteral("/backups")).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!fault.isEmpty());
        QVERIFY(!second.isEmpty());
        QCOMPARE(contents(save), "mine");
    }
    void aMemoryCardIsRead() {
        const QString path = qEnvironmentVariable("OUTBREAK_PS2_CARD"), code = QStringLiteral("BISLPM-65428");
        if (path.isEmpty())
            QSKIP("no memory card was named");
        const auto all = CardImage(path).saves(code);
        QVERIFY(all && all->size() == 1);
        const QString home = at("card"), present = home + QStringLiteral("/saves/BISLPM-65428NETBIO/BISLPM-65428NETBIO");
        write(present, "older");
        Saves saves(home, code);
        int count = 0;
        QCOMPARE(saves.look(path, &count), QString());
        QCOMPARE(count, 1);
        QCOMPARE(contents(present), "older");                    // to look changes nothing
        QCOMPARE(saves.bringIn(path, &count), QString());
        QCOMPARE(count, 1);
        QCOMPARE(saves.backUps().size(), 1);
        QCOMPARE(saves.putBack(saves.backUps().first().when), QString());            // the older save was kept, whole
        QCOMPARE(contents(present), "older");
        QCOMPARE(saves.bringIn(path, &count), QString());
        for (const CardFile &file : all->first().files)
            QCOMPARE(contents(saves.folder() + u'/' + all->first().name + u'/' + file.name), file.bytes);
        QVERIFY(contents(saves.folder() + QStringLiteral("/BISLPM-65428NETBIO/icon.sys")).startsWith("PS2D"));

        // The same card without the checks after each page, as some programs write it
        const QByteArray whole = contents(path);
        QByteArray plain;
        for (qsizetype page = 0; page < whole.size(); page += 528)
            plain += whole.mid(page, 512);
        const auto again = CardImage(write(at("plain.ps2"), plain)).saves(code);
        QVERIFY(again && again->size() == 1);
        QCOMPARE(again->first().files.last().bytes, all->first().files.last().bytes);

        // Damaged in the tables: whatever comes, it ends
        for (int seed = 0; seed < 60; seed++) {
            QByteArray bad = plain;
            for (int i = 0; i < 40; i++)
                bad[(seed * 7919 + i * 104729) % (90 * 1024) + 0x50] = char(seed * 37 + i * 11);
            CardImage(write(at("bad.ps2"), bad)).saves(code);
        }
    }
    // Bits, bytes turned inside out, pages blanked, copied and exchanged, in all that a save takes up on the card: no damage comes in
    void aDamagedCardIsRefused() {
        const QString path = qEnvironmentVariable("OUTBREAK_PS2_CARD"), code = QStringLiteral("BISLPM-65428");
        if (path.isEmpty())
            QSKIP("no memory card was named");
        const QByteArray whole = contents(path);
        const auto good = CardImage(path).saves(code);
        constexpr int Page = 528, Data = 512;
        QList<qsizetype> pages;                                   // of the files, to their last byte
        for (const CardFile &file : good->first().files)
            for (qsizetype at = 0; at + Data <= file.bytes.size(); at += Data)
                if (const qsizetype place = whole.indexOf(file.bytes.mid(at, Data)); place >= 0 && place % Page == 0)
                    pages << place;
        QVERIFY(pages.size() > 800);
        const QString home = at("spoiled");
        Saves saves(home, code);
        QRandomGenerator random(8);
        int refused = 0;
        for (int round = 0; round < 400; round++) {
            QByteArray bad = whole;
            const qsizetype page = pages[random.bounded(pages.size())], other = pages[random.bounded(pages.size())], place = page + random.bounded(Data);
            switch (round % 5) {
            case 0: bad[place] = char(bad[place] ^ (1 << random.bounded(8))); break;
            case 1: bad[place] = char(~bad[place]); break;
            case 2: bad.replace(page, Page, QByteArray(Page, '\xff')); break;
            case 3: bad.replace(page, Page, whole.mid(other, Page)); break;
            case 4: bad[place] = char(random.bounded(256)); break;
            }
            int count = 0;
            const bool isSame = CardImage(write(at("spoiled.ps2"), bad)).saves(code) && CardImage(at("spoiled.ps2")).saves(code)->first().files.first().bytes == good->first().files.first().bytes;
            const QString fault = saves.bringIn(at("spoiled.ps2"), &count);
            if (bad == whole || whole.mid(page, Data) == whole.mid(other, Data) || (whole.mid(page, Page) == bad.mid(page, Page)))
                continue;                                         // a page of zeros for another
            if (fault != QStringLiteral("Memory Card Damaged"))
                qWarning("round %d, page %lld, byte %lld, main file %s", round, qint64(page), qint64(place - page), isSame ? "the same" : "changed");
            QCOMPARE(fault, QStringLiteral("Memory Card Damaged"));
            QVERIFY(!saves.state().there);
            refused++;
        }
        QVERIFY(refused > 300);
        QCOMPARE(CardImage(write(at("half.ps2"), whole.first(whole.size() / 2))).saves(code).has_value(), false);
    }
    void savesAreJudgedByTheirSum() {
        CardSave save{QStringLiteral("BISLPM-65692OB2"), {{QStringLiteral("BISLPM-65692OB2"), {}, savedFile2()}, {QStringLiteral("icon.sys"), {}, "PS2D"}}};
        QCOMPARE(judge(save), SaveVerdict::Sound);
        for (const qsizetype place : {0x40, 0x2040, 0x5000}) {
            CardSave bad = save;
            bad.files.first().bytes[place] = char(~bad.files.first().bytes[place]);
            QCOMPARE(judge(bad), SaveVerdict::Damaged);
        }
        save.files.first().bytes.clear();
        QCOMPARE(judge(save), SaveVerdict::Damaged);
        save.files.removeFirst();
        QCOMPARE(judge(save), SaveVerdict::NotASave);             // only its icons
    }
    void otherFilesAreNoCards() {
        int count = 0;
        QVERIFY(!Saves(at("none"), QStringLiteral("BISLPM-65428")).bringIn(write(at("text.ps2"), "hello"), &count).isEmpty());
        QVERIFY(!Saves(at("none"), QStringLiteral("BISLPM-65428")).bringIn(write(at("head.ps2"), "Sony PS2 Memory Card Format 1.2.0.0"), &count).isEmpty());
        QVERIFY(!QDir(at("none")).exists());
    }

    void datesTellThemselvesApart() {
        const QDateTime noon(QDate::currentDate(), QTime(12, 0, 5));
        const QDateTime old(QDate(2024, 12, 26), QTime(21, 14, 30));
        QCOMPARE(datesInWords({noon, old}), (QStringList{QStringLiteral("Today, 12:00\u202fPM").replace(QChar(0x202f), u' '), QStringLiteral("Dec 26, 2024")}));
        QCOMPARE(datesInWords({old, old.addSecs(3600)}), (QStringList{QStringLiteral("Dec 26, 2024, 9:14 PM"), QStringLiteral("Dec 26, 2024, 10:14 PM")}));
        QCOMPARE(datesInWords({noon, noon.addSecs(7)}), (QStringList{QStringLiteral("Today, 12:00:05 PM"), QStringLiteral("Today, 12:00:12 PM")}));
        QCOMPARE(dateInWords(QDateTime(QDate(2004, 1, 1), QTime(1, 0))), QString());
        QCOMPARE(dateInWords(QDateTime::currentDateTime().addDays(2)), QString());
    }
    void onlyOneSettingChanges() {
        const QString file = at("settings/settings.txt");
        QCOMPARE(gameSetting(file, QStringLiteral("language"), QStringLiteral("english")), QStringLiteral("english"));
        QVERIFY(setGameSetting(file, QStringLiteral("language"), QStringLiteral("japanese")));
        QCOMPARE(gameSetting(file, QStringLiteral("language"), QStringLiteral("english")), QStringLiteral("japanese"));
        write(file, "# mine\nlook = original\nlanguage = japanese\nprompts = keys");
        QVERIFY(setGameSetting(file, QStringLiteral("language"), QStringLiteral("english")));
        QCOMPARE(contents(file), "# mine\nlook = original\nlanguage = english\nprompts = keys");
        write(file, "look = original");
        QVERIFY(setGameSetting(file, QStringLiteral("language"), QStringLiteral("japanese")));
        QCOMPARE(contents(file), "look = original\nlanguage = japanese\n");
        write(file, "resolution = 1920x1080\nshape = 16:10\nOriginal_Mode = ON   # by the game\n");
        QCOMPARE(gameSetting(file, QStringLiteral("original_mode"), QStringLiteral("off")), QStringLiteral("on"));
        QVERIFY(setGameSetting(file, QStringLiteral("original_mode"), QStringLiteral("off")));
        QCOMPARE(contents(file), "resolution = 1920x1080\nshape = 16:10\noriginal_mode = off\n");
    }

    void theEndOfAGameIsUnderstood_data() {
        QTest::addColumn<QByteArray>("program");
        QTest::addColumn<bool>("wrong");
        QTest::newRow("ends well") << QByteArray("exit 0") << false;
        QTest::newRow("closed early") << QByteArray("exit 3") << false;
        QTest::newRow("a fault") << QByteArray("echo it broke in $HOME; exit 1") << true;
        QTest::newRow("stopped by the system") << QByteArray("kill -SEGV $$") << true;
        QTest::newRow("much to say") << QByteArray("i=0; while [ $i -lt 2000 ]; do echo line $i; i=$((i+1)); done; exit 1") << true;
        QTest::newRow("not there") << QByteArray() << true;
    }
    void theEndOfAGameIsUnderstood() {
        QFETCH(QByteArray, program);
        QFETCH(bool, wrong);
        const QString path = at("game.sh");
        QFile::remove(path);
        if (!program.isEmpty())
            QFile(write(path, "#!/bin/sh\necho started with \"$@\"\n" + program + "\n")).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        GameRun run;
        QSignalSpy ended(&run, &GameRun::ended);
        run.start({1, path, QStringLiteral("/discs/one.iso"), at("run"), QStringLiteral("SLPM-65428"), true, false, {}, {}});
        QVERIFY(!ended.isEmpty() || ended.wait(20'000));
        QCOMPARE(run.wentWrong(), wrong);
        QCOMPARE(run.whatHappened().isEmpty(), !wrong);
        const QString report = run.report(true), summary = run.report(false);
        QVERIFY(!report.contains(QDir::homePath()));
        QVERIFY(report.size() < 40'000);
        QVERIFY(report.startsWith(summary) && !summary.contains(QStringLiteral("Log")) && !summary.contains(QStringLiteral("code")) && !summary.contains(QStringLiteral("started with")));
        if (!program.isEmpty())
            QVERIFY(report.contains(QStringLiteral("--disc /discs/one.iso")) && report.contains(QStringLiteral("Original Mode: On")));
    }

    void gameFilesAreUnpacked() {
        const QByteArray plain = QByteArray("TIM2").repeated(37) + "x\0";
        for (const qsizetype size : {0, 2, 30, 32, 34, 64, 150})
            QCOMPARE(unpackGameFile(packGameFile(plain.first(size))).value(), plain.first(size));
        // Two plain words, then "4 words from 2 back", then the end
        const QByteArray packed = QByteArray::fromHex("003061626364022000000000");
        QCOMPARE(unpackGameFile(packed).value(), QByteArray("abcdabcdabcd"));
        QVERIFY(!unpackGameFile(packed.first(8)));                                  // cut off
        bool hasEnd = true;
        QCOMPARE(unpackGameFile(packed.first(8), 1 << 20, &hasEnd).value(), QByteArray("abcdabcdabcd"));
        QVERIFY(!hasEnd);
        QVERIFY(!unpackGameFile(QByteArray::fromHex("0080ff0f00000000")));          // from before the start
        QVERIFY(!unpackGameFile(packed, 8));                                        // more than allowed
    }
    void charactersAreCheckedToTheLastCorner() {
        const QString image = qEnvironmentVariable("OUTBREAK_IMAGE");
        if (image.isEmpty())
            QSKIP("no disc image was named");
        DiscImage disc(image);
        QRandomGenerator random(3);
        int checked = 0;
        for (const DiscFile &file : disc.membersOfAll()) {
            const QString name = file.path.section(u'/', -1).toUpper();
            if (!name.startsWith(u'P') || !name.endsWith(QStringLiteral(".NBD")))
                continue;
            const QByteArray bytes = disc.read(file), skeleton = readBundle(bytes).skeleton;
            QVERIFY2(isSoundCharacter(bytes) && fitsSkeleton(skeleton, skeleton), qPrintable(name));
            QVERIFY2(isSoundCharacter(withEnds(bytes)), qPrintable(name));
            QCOMPARE(readBundle(withEnds(bytes)).textures, readBundle(bytes).textures);
            for (int i = 0; i < 4; i++)
                QVERIFY(!isSoundCharacter(bytes.first(random.bounded(int(bytes.size() * 9 / 10)))));
            checked++;
        }
        QCOMPARE(checked, 19);
    }
    void theUpperModCounts() {
        const Mods store(at("mod-home"));
        const auto made = [&](const char *id, const QStringList &textures) {
            Mod mod;
            mod.id = mod.name = mod.source = QLatin1String(id);
            mod.content = id;
            mod.games = {1};
            mod.textures = textures;
            QDir().mkpath(at("ready"));
            return store.add(mod, at("ready"), {});
        };
        QVERIFY(made("lower", {QStringLiteral("a-b-1"), QStringLiteral("c-d-1")}) && made("upper", {QStringLiteral("a-b-1")}));
        QCOMPARE(store.all().first().id, QStringLiteral("upper"));                  // a new one comes first
        const Mods::Hidden hidden = Mods::hidden(store.all(), QStringLiteral("lower"));
        QVERIFY(hidden.by == QStringList{QStringLiteral("upper")} && !hidden.isWhole && Mods::hidden(store.all(), QStringLiteral("upper")).by.isEmpty());
        Mod again = store.all().last();
        QCOMPARE(Mods::twinOf(store.all(), again), QStringLiteral("lower"));
        again.content = "changed";                                                   // a newer one of the same name, for the same textures
        QCOMPARE(Mods::twinOf(store.all(), again), QStringLiteral("lower"));
        again.source = QStringLiteral("another");
        QVERIFY(Mods::twinOf(store.all(), again).isEmpty());
        const QByteArray list = contents(store.writeList(1));
        QCOMPARE(list.count('\n'), 3);
        QVERIFY(list.indexOf("upper/textures/a-b-1.dds") < list.indexOf("lower/textures/a-b-1.dds"));
        QVERIFY(store.writeList(2).isEmpty());
        QList<Mod> all = store.all();
        all[0].isOn = all[1].isOn = false;
        QVERIFY(store.keep(all) && store.writeList(1).isEmpty());
        QVERIFY(store.remove(QStringLiteral("lower")) && !QDir(store.folderOf(QStringLiteral("lower"))).exists());
    }
    void archivesLeadNowhereElse() {
        QDir().mkpath(at("packed/inside"));
        write(at("packed/inside/a [1]*.dds"), "picture");
        write(at("packed/other.exe"), "program");
        QFile::link(QStringLiteral("/etc/hosts"), at("packed/inside/link.dds"));
        const QString archive = at("made.zip");
        QCOMPARE(QProcess::execute(QStringLiteral("/usr/bin/tar"), {"-a", "-c", "-P", "-f", archive, "-C", at("packed"), "inside", "other.exe", "-C", at("packed/inside"), "../other.exe"}), 0);
        bool isWhole = false;
        const auto files = listArchive(archive, &isWhole, [] { return false; });
        QVERIFY(files && isWhole);
        QStringList names;
        for (const ArchiveFile &file : *files)
            names << file.path;
        names.sort();
        QCOMPARE(names, QStringList({"inside/a [1]*.dds", "other.exe"}));                  // no link, and nothing with ".."
        QDir().mkpath(at("out"));
        QVERIFY(unpackArchive(archive, {files->at(files->at(0).path.endsWith(".exe") ? 1 : 0)}, at("out"), [](qint64) { return true; }));
        QCOMPARE(contents(at("out/inside/a [1]*.dds")), QByteArray("picture"));
        QVERIFY(!QFile::exists(at("out/other.exe")));
    }
    void profilesKeepEverything() {
        const QString home = at("players");
        write(home + "/file1/saves/a", "one");
        write(home + "/file2/settings.txt", "two");
        const Profiles store(home);
        QCOMPARE(store.all().size(), 1);
        QCOMPARE(store.all().first().name, QStringLiteral("Player 1"));
        QCOMPARE(store.homeOf({}), home);                      // what was there is the first, where it is
        QCOMPARE(store.freeName(), QStringLiteral("Player 2"));
        QStringList folders;
        for (const char *name : {"\u30d0\u30a4\u30aa", "Zo\u00eb", "a/b:c*?", "CON", "..", "Dot.", "\u0416\u0435\u043d\u044f \U0001F9DF"}) {
            QString folder;
            QCOMPARE(store.add(QString::fromUtf8(name), &folder), QString());
            QVERIFY2(QFileInfo(store.homeOf(folder)).isDir() && !folder.contains(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*]|[. ]$|^con$"), QRegularExpression::CaseInsensitiveOption)), name);
            folders << folder;
        }
        QCOMPARE(QSet<QString>(folders.begin(), folders.end()).size(), folders.size());
        QCOMPARE(store.all().size(), 8);
        QCOMPARE(store.all()[1].name, QStringLiteral("\u30d0\u30a4\u30aa"));
        QString none;
        QCOMPARE(store.add(QStringLiteral("ZO\u00cb"), &none), QStringLiteral("Name Already Used"));
        QCOMPARE(store.rename({}, QStringLiteral("  Anna  ")), QString());
        QCOMPARE(store.all().first().name, QStringLiteral("Anna"));
        QVERIFY(!store.rename(folders[0], QStringLiteral("anna")).isEmpty());
        QCOMPARE(contents(home + "/file1/saves/a"), "one");
        // Deleting moves: another one, then the first
        write(store.homeOf(folders[1]) + "/file1/saves/b", "three");
        QCOMPARE(store.remove(folders[1]), QString());
        QCOMPARE(store.remove({}), QString());
        QCOMPARE(store.all().size(), 6);
        QVERIFY(!store.all().first().folder.isEmpty() && !QFileInfo::exists(home + "/file1"));
        QByteArray kept;
        for (QDirIterator all(home + "/Deleted Profiles", QDir::Files, QDirIterator::Subdirectories); all.hasNext();)
            kept += contents(all.next()) + ' ';
        QVERIFY(kept.contains("one") && kept.contains("two") && kept.contains("three"));
        // A damaged list loses names, never a profile
        write(home + "/profiles.json", "{");
        QCOMPARE(store.all().size(), 7);
        for (const Profile &one : store.all().mid(1))
            store.remove(one.folder);
        QVERIFY(store.all().size() == 1 && !store.remove(store.all().first().folder).isEmpty());        // the last one stays
    }
    void aMissingVulkanIsNamed() {
        const QString program = at("without.sh");
        const auto reasonOf = [&](const QByteArray &line) {
            QFile(write(program, "#!/bin/sh\necho \"" + line + "\"; exit 1\n")).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            GameRun run;
            QSignalSpy ended(&run, &GameRun::ended);
            run.start({1, program, QStringLiteral("/discs/one.iso"), at("run"), QStringLiteral("SLPM-65428"), false, false, {}, {}});
            return !ended.isEmpty() || ended.wait(20'000) ? run.reason() : QString();
        };
        for (const char *line : {"[    0] OpenOutbreak needs a graphics driver with Vulkan, and found none it can use.",
                                 "[    0] SDL could not open a window: Installed Vulkan doesn't implement the VK_KHR_surface extension", "[    0] this computer's Vulkan has no vkQueueSubmit2"})
            QCOMPARE(reasonOf(line), QStringLiteral("Vulkan is required. Update your graphics driver."));
        QVERIFY(reasonOf("[    0] the disc image cannot be opened").isEmpty());
    }
    void whatOtherProgramsAskFor() {
        const auto read = [](const char *words) { return readStart(QString::fromUtf8(words).split(u' ')); };
        const StartOptions shortcut = read("launcher --data /a --play file2 -- --play file1");
        QCOMPARE(shortcut.what, StartOptions::Play);
        QCOMPARE(shortcut.file, 2);
        QCOMPARE(shortcut.others, QStringList({"launcher", "--data", "/a", "--", "--play", "file1"}));
        const StartOptions play = read("launcher --play --file2=/discs/\u30d0\u30a4\u30aa=2.iso");
        QCOMPARE(play.file, 2);
        QCOMPARE(play.discs[1], QStringLiteral("/discs/\u30d0\u30a4\u30aa=2.iso"));
        const StartOptions both = read("launcher --prepare --file1=/one.iso --file2=");
        QCOMPARE(both.what, StartOptions::Prepare);
        QCOMPARE(both.discs[0], QStringLiteral("/one.iso"));
        QVERIFY(both.discs[1].isEmpty() && both.fault.isEmpty());
        for (const char *wrong : {"launcher --play", "launcher --play file3", "launcher --prepare", "launcher --prepare --file1=", "launcher --play --file1=/a --file2=/b"})
            QVERIFY2(!read(wrong).fault.isEmpty(), wrong);
        QCOMPARE(read("launcher --data /a").what, StartOptions::Window);
    }
    void thePlayersFolderCanBeGiven() {
        qputenv("RECOMPLAUNCHER_DATA", "/given/folder");
        QCOMPARE(playersFolder(), QStringLiteral("/given/folder"));
        qunsetenv("RECOMPLAUNCHER_DATA");
        QVERIFY(playersFolder().endsWith(QStringLiteral("/OpenOutbreak")));
    }
    void aShortcutStartsTheLauncher() {
        QString fault;
        const QString path = makeShortcut(m_folder.path(), 1, {QStringLiteral("--data"), QStringLiteral("/a b/it's")}, &fault);
        QCOMPARE(fault, QString());
#ifdef Q_OS_LINUX
        QVERIFY(contents(path).contains("Name=Biohazard Outbreak File 1\n"));
#else
        QCOMPARE(QFileInfo(path).completeBaseName(), QStringLiteral("Biohazard Outbreak File 1"));
#endif
#ifdef Q_OS_MACOS
        const QByteArray script = contents(path + QStringLiteral("/Contents/MacOS/start"));
        QVERIFY(QFileInfo(path + QStringLiteral("/Contents/MacOS/start")).isExecutable());
#else
        const QByteArray script = contents(path);
#endif
        QVERIFY(script.contains("--play file1"));
#ifdef Q_OS_MACOS
        QVERIFY(script.contains("'--data' '/a b/it'\\''s' --play"));
#endif
        QVERIFY(script.contains(QCoreApplication::applicationFilePath().toUtf8()));
    }
    void onlyLargeImagesAreLookedFor() {
        write(at("search/small.iso"), gameDisc("SLUS_207.65"));
        QFile large(write(at("search/a/b/large.iso"), gameDisc("SLUS_207.65")));
        QVERIFY(large.resize(450'000'000));                                     // takes no room on the disk
        QFile deep(write(at("search/1/2/3/4/deep.iso"), gameDisc("SLUS_207.65")));
        QVERIFY(deep.resize(450'000'000));
        Finder finder({at("search")});
        QSignalSpy found(&finder, &Finder::found);
        finder.start();
        QVERIFY(finder.wait(10'000));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().first().toString(), at("search/a/b/large.iso"));
    }

    // ---- Updates

    void versionsAreOrdered_data() {
        QTest::addColumn<QString>("one");
        QTest::addColumn<QString>("other");
        QTest::addColumn<bool>("isNewer");
        QTest::newRow("higher") << "v0.5.1" << "v0.5.0" << true;
        QTest::newRow("a number, not a letter") << "v0.10.0" << "v0.9.9" << true;
        QTest::newRow("lower") << "v0.4.9" << "v0.5.0" << false;
        QTest::newRow("the same") << "v0.5.0" << "v0.5.0" << false;
        QTest::newRow("finished") << "v0.5.0" << "v0.5.0-beta" << true;
        QTest::newRow("back to a beta") << "v0.5.0-beta2" << "v0.5.0" << false;
        QTest::newRow("the next beta") << "v0.5.0-beta2" << "v0.5.0-beta" << true;
        QTest::newRow("another stage") << "v0.5.0-test9" << "v0.5.0-beta" << false;
    }
    void versionsAreOrdered() {
        QFETCH(QString, one);
        QFETCH(QString, other);
        QTEST(Version::read(one)->isNewerThan(*Version::read(other)), "isNewer");
    }

    void onlyRealVersionsCount() {
        for (const char *tag : {"0.5.1", "v0.5", "v0.5.1/../..", "v0.5.1-beta\n", "v99999.0.0", "v0.5.1-BETA", ""})
            QVERIFY2(!Version::read(QLatin1String(tag)), tag);
        QCOMPARE(Version::read("v0.5.1-beta2")->words(), "0.5.1 beta 2");
    }

    void theNewestReleaseIsTaken() {
        const auto one = [](const char *tag, const char *more, bool hasFile = true) {
            const QString file = hasFile ? systemsFile(QLatin1String(tag)) : QStringLiteral("other.zip");
            return QStringLiteral("{\"tag_name\":\"%1\",\"body\":\"## New\\r\\n- **One** [two](http://x)\\u202e\",\"assets\":[{\"name\":\"%2\",\"size\":1000}]%3}").arg(QLatin1String(tag), file, QLatin1String(more));
        };
        const QByteArray list = QStringLiteral("[%1]").arg(QStringList{one("v0.5.1", ""), one("v0.6.0", "", false), one("v0.7.0", ",\"draft\":true"), one("v0.5.3-beta", ",\"prerelease\":true"),
                                                                       one("v0.5.2", ""), one("v0.4.0", ""), one("v0.5.4", ",\"prerelease\":true")}.join(u',')).toUtf8();
        QCOMPARE(newestRelease(list, *Version::read("v0.5.0"))->tag, "v0.5.2");
        QCOMPARE(newestRelease(list, *Version::read("v0.5.0-beta"))->tag, "v0.5.4");
        QCOMPARE(newestRelease(list, *Version::read("v0.5.0"))->notes, QStringLiteral("New\n\u2022 One two"));
        QVERIFY(!newestRelease(list, *Version::read("v0.5.4")));
        for (const char *broken : {"", "{}", "[1,null,{}]", "[{\"tag_name\":5}]", "<html>"})
            QVERIFY(!newestRelease(broken, *Version::read("v0.5.0")));
        QVERIFY(!newestRelease(list.first(list.size() / 2), *Version::read("v0.5.0")));
    }

    void aSumIsFound() {
        const QByteArray sum(32, '\x5a'), list = QByteArray(64, '0') + "  other.zip\n" + sum.toHex() + "  mine.zip\n" + "zz\n";
        QCOMPARE(sumOf(list, "mine.zip").value_or(QByteArray()), sum);
        QVERIFY(!sumOf(list, "ine.zip"));
        QVERIFY(!sumOf(sum.toHex().first(60) + "  mine.zip", "mine.zip"));
    }

    void webAnswersAreRead_data() {
        QTest::addColumn<QByteArray>("answer");
        QTest::addColumn<int>("state");
        QTest::addColumn<QByteArray>("contents");
        const QByteArray good = "HTTP/1.1 200 OK\r\n";
        QTest::newRow("a length") << good + "Content-Length: 5\r\n\r\nhello" << int(WebAnswer::Whole) << QByteArray("hello");
        QTest::newRow("cut off") << good + "Content-Length: 6\r\n\r\nhello" << int(WebAnswer::Body) << QByteArray("hello");
        QTest::newRow("too large") << good + "Content-Length: 99\r\n\r\nhello" << int(WebAnswer::Broken) << QByteArray();
        QTest::newRow("no length") << good + "\r\nhello" << int(WebAnswer::Broken) << QByteArray();
        QTest::newRow("two lengths") << good + "Content-Length: 5\r\nContent-Length: 4\r\n\r\nhello" << int(WebAnswer::Broken) << QByteArray();
        QTest::newRow("pieces") << good + "Transfer-Encoding: chunked\r\n\r\n3\r\nhel\r\n2;a=b\r\nlo\r\n0\r\nX: y\r\n\r\n" << int(WebAnswer::Whole) << QByteArray("hello");
        QTest::newRow("pieces, cut off") << good + "Transfer-Encoding: chunked\r\n\r\n3\r\nhel\r\n" << int(WebAnswer::Body) << QByteArray("hel");
        QTest::newRow("pieces, too large") << good + "Transfer-Encoding: chunked\r\n\r\n6\r\nhello!\r\n6\r\nhello!\r\n0\r\n\r\n" << int(WebAnswer::Broken) << QByteArray("hello!");
        QTest::newRow("a piece below nothing") << good + "Transfer-Encoding: chunked\r\n\r\n-3\r\nhel\r\n" << int(WebAnswer::Broken) << QByteArray();
        QTest::newRow("moved") << QByteArray("HTTP/1.1 302 Found\r\nLocation: https://a\r\n\r\n") << int(WebAnswer::Broken) << QByteArray();
        QTest::newRow("not the web") << QByteArray("SSH-2.0-OpenSSH_9.9\r\n\r\n") << int(WebAnswer::Broken) << QByteArray();
    }
    void webAnswersAreRead() {
        QFETCH(QByteArray, answer);
        for (const qsizetype step : {qsizetype(1), answer.size()}) {
            WebAnswer reader(10);
            QByteArray got;
            for (qsizetype at = 0; at < answer.size(); at += step)
                reader.read(QByteArrayView(answer).sliced(at, step), [&got](QByteArrayView bytes) { got.append(bytes); return true; });
            QTEST(int(reader.state()), "state");
            QVERIFY(got.size() <= 10);
            if (reader.state() != WebAnswer::Broken)             // of a broken one nothing is kept
                QTEST(got, "contents");
        }
    }

    void onlyOurPlacesAreAsked() {
        QVERIFY(isOurPlace(QUrl("https://github.com/a")) && isOurPlace(QUrl("https://release-assets.githubusercontent.com/a?b")));
        for (const char *other : {"http://github.com/a", "https://github.com.example/a", "https://xgithubusercontent.com/", "https://github.com:8443/", "https://a@github.com/", "file:///etc/passwd"})
            QVERIFY2(!isOurPlace(QUrl(QLatin1String(other))), other);
    }

    void pathsStayInside() {
        for (const char *good : {"OpenOutbreak.app/Contents/MacOS/outbreak", "lib/libstdc++.so.6", "licenses/Qt/a b (1).txt"})
            QVERIFY2(installed::isPlainPath(QLatin1String(good)), good);
        for (const char *bad : {"", "/a", "a/../b", "..", "a//b", "a\\b", "C:/a", "a/.", "a/b.", "a/nul.txt", "a\nb", "-x/ ", ".hidden"})
            QVERIFY2(!installed::isPlainPath(QLatin1String(bad)), bad);
    }

    void thePlayersFilesAreFound() {
        const QString folder = at("program");
        for (const char *name : {"OpenOutbreak", "lib/a.so", "lib/mine.txt", "file1.iso", "saves/x/y"})
            write(folder + u'/' + QLatin1String(name), "x");
        write(folder + "/files.txt", "OpenOutbreak\nfiles.txt\nlib/a.so\n");
        QStringList others = installed::notInList(folder, installed::listOfFiles(folder));
        others.sort();
        QCOMPARE(others, QStringList({"file1.iso", "lib/mine.txt", "saves"}));
        write(folder + "/files.txt", "OpenOutbreak\n../../a\n");
        QVERIFY(installed::listOfFiles(folder).isEmpty());
    }
};

QTEST_GUILESS_MAIN(LauncherTest)
#include "launcher_test.moc"
