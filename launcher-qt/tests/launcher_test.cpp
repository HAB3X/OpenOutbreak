// The launcher driven as a player would: the disc checks, then the install wizard clicked through with a real disc image
// (the English patch made), each launcher page shown, Original mode switched on and off, and Play pressed (the game run with
// the options given, headless). Pictures of each wizard page and launcher page go to $BH_TEST_EVIDENCE when it's set.
// Run it with QT_QPA_PLATFORM=offscreen; what it needs comes from the environment (docs/launcher.md, "Testing"):
//   BH_TEST_GAMES      the folder with the games' programs     BH_TEST_BUILDER  the repository (or an english-patch folder)
//   BH_TEST_PYTHON     the Python with Pillow and NumPy        BH_TEST_WORK     an empty folder for the settings
//   BH_TEST_FILE1_DISC File 1's disc image                     BH_TEST_FAN_DISC a fan-translated File 2 image (optional)
//   BH_TEST_FILE2_DISC File 2's original disc image (optional: checked as supported)
//   BH_TEST_LANGUAGE   english (default) or japanese           BH_TEST_GAME_ARGS the game's options for Play, e.g.
//                                                               "--headless --mute --run-seconds 40"
#include "cardimport.h"
#include "disc.h"
#include "launcherwindow.h"
#include "layout.h"
#include "programs.h"
#include "store.h"
#include "update.h"
#include "windowless.h"
#include "wizard.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QRadioButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

namespace
{
QString Env(const char* name) { return qEnvironmentVariable(name); }

// A message box that would stop the test (it waits for a click): its text kept and the box closed
class MessageWatcher : public QObject
{
public:
    MessageWatcher()
    {
        connect(&m_timer, &QTimer::timeout, this, [this] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
            {
                m_seen << box->text();
                box->done(QMessageBox::Ok);
            }
        });
        m_timer.start(300);
    }
    QStringList m_seen;

private:
    QTimer m_timer;
};
}

class LauncherTest : public QObject
{
    Q_OBJECT

private:
    void Picture(QWidget* widget, const QString& name)
    {
        const QString folder = Env("BH_TEST_EVIDENCE");
        if (folder.isEmpty())
        {
            return;
        }
        QDir().mkpath(folder);
        QApplication::processEvents();
        QVERIFY2(widget->grab().save(QDir(folder).filePath(name + QStringLiteral(".png"))), qPrintable(name));
    }

private slots:
    // Disc images lying about are found by their kind and size: an .iso or .img over the size, a .cue whose .bin is, a .bin
    // with no .cue; smaller files and other kinds are left out, and so are folders deeper than asked
    void FindingDiscImages()
    {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const auto make = [&](const QString& relative, qint64 size) {
            const QString path = QDir(work.path()).filePath(relative);
            QVERIFY(QDir().mkpath(QFileInfo(path).path()));
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.resize(size));
        };
        make(QStringLiteral("a.iso"), 5000);
        make(QStringLiteral("small.iso"), 10);
        make(QStringLiteral("b.cue"), 40);
        make(QStringLiteral("b.bin"), 6000);
        make(QStringLiteral("c.bin"), 7000);
        make(QStringLiteral("notes.txt"), 9000);
        make(QStringLiteral("one/two/d.img"), 8000);
        make(QStringLiteral("one/two/three/four/e.iso"), 8000);
        QStringList found = FindDiscImages({work.path()}, 2, 1000);
        for (QString& f : found)
        {
            f = QDir(work.path()).relativeFilePath(f);
        }
        found.sort();
        QCOMPARE(found, (QStringList{QStringLiteral("a.iso"), QStringLiteral("b.cue"), QStringLiteral("c.bin"),
                                     QStringLiteral("one/two/d.img")}));
    }

    // The wizard's choices lead to the right pages: a welcome, then how to find the game, then the disc page (a file chosen),
    // the found list (images looked for) or the page for a player with no disc image, which ends the wizard
    void WizardRoutes()
    {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        Layout layout;
        QString error;
        QVERIFY2(LayoutFromArguments({QStringLiteral("launcher"), QStringLiteral("--games"), work.path(),
                                      QStringLiteral("--config"), work.path() + QStringLiteral("/launcher")},
                                     layout, error),
                 qPrintable(error));
        Store store(layout.launcherFolder);
        const GamePrograms programs(layout);
        const auto pickMethod = [](InstallWizard& wizard, const char* name) {
            auto* radio = wizard.currentPage()->findChild<QRadioButton*>(QLatin1String(name));
            QVERIFY(radio);
            QTest::mouseClick(radio, Qt::LeftButton, {}, QPoint(8, radio->height() / 2));
        };
        const char* const methods[] = {"methodChoose", "methodNone", "methodFind"};
        const int pages[] = {int(InstallWizard::DiscPageId), int(InstallWizard::NoDiscPageId), int(InstallWizard::FoundPageId)};
        for (int i = 0; i < 3; i++)
        {
            InstallWizard wizard(layout, store, programs, std::nullopt);
            wizard.show();
            QVERIFY(QTest::qWaitForWindowExposed(&wizard));
            QCOMPARE(wizard.currentId(), int(InstallWizard::IntroPageId));
            QTest::mouseClick(wizard.button(QWizard::NextButton), Qt::LeftButton);
            QCOMPARE(wizard.currentId(), int(InstallWizard::MethodPageId));
            Picture(&wizard, QStringLiteral("wizard-method"));
            pickMethod(wizard, methods[i]);
            QTest::mouseClick(wizard.button(QWizard::NextButton), Qt::LeftButton);
            QCOMPARE(wizard.currentId(), pages[i]);
            if (pages[i] == int(InstallWizard::NoDiscPageId))
            {
                // Nothing to go on to: Finish ends the wizard without setting anything up
                QVERIFY(wizard.button(QWizard::FinishButton)->isVisible());
                QVERIFY(!wizard.button(QWizard::NextButton)->isVisible());
                Picture(&wizard, QStringLiteral("wizard-no-disc"));
            }
            else if (pages[i] == int(InstallWizard::FoundPageId))
            {
                // The search of this computer's usual folders ends, whatever it finds
                auto* status = wizard.currentPage()->findChild<QLabel*>(QStringLiteral("foundStatus"));
                QVERIFY(status);
                QTRY_VERIFY_WITH_TIMEOUT(!status->text().startsWith(QLatin1String("Looking")), 120000);
                Picture(&wizard, QStringLiteral("wizard-found"));
            }
        }
        QVERIFY(!store.AnyInstalled());
    }

    // The disc images found: the first of each game is ticked, so both can be set up at once; a second image of the same game
    // takes the tick from the first; one that can't be used has no tick at all
    void FoundDiscsTicked()
    {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        Layout layout;
        QString error;
        QVERIFY(LayoutFromArguments({QStringLiteral("launcher"), QStringLiteral("--games"), work.path(),
                                     QStringLiteral("--config"), work.path() + QStringLiteral("/launcher")},
                                    layout, error));
        Store store(layout.launcherFolder);
        const GamePrograms programs(layout);
        const auto fill = [](InstallWizard& wizard) {
            auto* page = qobject_cast<FoundPage*>(wizard.page(InstallWizard::FoundPageId));
            page->Add(QStringLiteral("/discs/fan.iso"), false, Game::File2, QStringLiteral("a fan translation"));
            page->Add(QStringLiteral("/discs/one.iso"), true, Game::File1, QStringLiteral("✓ Biohazard Outbreak"));
            page->Add(QStringLiteral("/discs/two.iso"), true, Game::File2, QStringLiteral("✓ Biohazard Outbreak File 2"));
            page->Add(QStringLiteral("/discs/two-again.iso"), true, Game::File2, QStringLiteral("✓ Biohazard Outbreak File 2"));
            page->Add(QStringLiteral("/discs/one.iso"), true, Game::File1, QStringLiteral("found twice"));
            return page;
        };
        const auto ticks = [](FoundPage* page) {
            QStringList ticked;
            auto* list = page->findChild<QListWidget*>(QStringLiteral("foundDiscs"));
            for (int i = 0; i < list->count(); i++)
            {
                if (list->item(i)->checkState() == Qt::Checked)
                {
                    ticked << list->item(i)->data(Qt::UserRole).toString();
                }
            }
            return ticked;
        };
        {
            InstallWizard wizard(layout, store, programs, std::nullopt);
            FoundPage* page = fill(wizard);
            auto* list = page->findChild<QListWidget*>(QStringLiteral("foundDiscs"));
            QCOMPARE(list->count(), 4);
            QCOMPARE(ticks(page), (QStringList{QStringLiteral("/discs/one.iso"), QStringLiteral("/discs/two.iso")}));
            QVERIFY(page->isComplete());
            // A click on a row's words ticks it, and the game's other image loses its tick
            page->resize(600, 400);
            page->show();
            Picture(page, QStringLiteral("found-both"));
            const auto click = [&](int row) {
                const QRect box = list->visualItemRect(list->item(row));
                QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, box.center());
            };
            click(3);
            QCOMPARE(ticks(page), (QStringList{QStringLiteral("/discs/one.iso"), QStringLiteral("/discs/two-again.iso")}));
            // A click on the small box itself ticks once, not twice
            const QRect row = list->visualItemRect(list->item(3));
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, QPoint(row.left() + 10, row.center().y()));
            QCOMPARE(ticks(page), QStringList{QStringLiteral("/discs/one.iso")});
            click(0); // (can't be used)
            QCOMPARE(ticks(page), QStringList{QStringLiteral("/discs/one.iso")});
            click(1);
            QVERIFY(ticks(page).isEmpty());
            QVERIFY(!page->isComplete());
        }
        // Adding the other game later: only the one asked for is ticked, or, asked for none, only the one not set up
        store.SetInstalled(Game::File1, {QStringLiteral("/discs/one.iso"), Language::English, work.path()});
        {
            InstallWizard wizard(layout, store, programs, std::nullopt);
            QCOMPARE(ticks(fill(wizard)), QStringList{QStringLiteral("/discs/two.iso")});
        }
        {
            InstallWizard wizard(layout, store, programs, Game::File1);
            QCOMPARE(ticks(fill(wizard)), QStringList{QStringLiteral("/discs/one.iso")});
        }
    }

    // Versions compare as numbers (0.10 is newer than 0.9), a test build is older than its release, and only a newer,
    // published release is offered: drafts never, test builds only when asked for
    void UpdateVersions()
    {
        QVERIFY(CompareVersions(QStringLiteral("0.10.0"), QStringLiteral("0.9.9")) > 0);
        QVERIFY(CompareVersions(QStringLiteral("v0.2.0"), QStringLiteral("0.2")) == 0);
        QVERIFY(CompareVersions(QStringLiteral("0.3.0-rc1"), QStringLiteral("0.3.0")) < 0);
        QVERIFY(CompareVersions(QStringLiteral("0.3.0-rc1"), QStringLiteral("0.2.9")) > 0);
        QVERIFY(CompareVersions(QStringLiteral("0.3.0-rc2"), QStringLiteral("0.3.0-rc10")) > 0 ||
                CompareVersions(QStringLiteral("0.3.0-rc2"), QStringLiteral("0.3.0-rc10")) < 0);

        const auto release = [](const QString& tag, const QString& name, bool draft, bool pre, const QString& notes) {
            QJsonObject object;
            object.insert(QStringLiteral("tag_name"), tag);
            object.insert(QStringLiteral("name"), name);
            object.insert(QStringLiteral("draft"), draft);
            object.insert(QStringLiteral("prerelease"), pre);
            object.insert(QStringLiteral("html_url"), QStringLiteral("https://example.test/") + tag);
            object.insert(QStringLiteral("body"), notes);
            return object;
        };
        QJsonArray array;
        array.append(release(QStringLiteral("v0.4.0"), QStringLiteral("Draft"), true, false, QString()));
        array.append(release(QStringLiteral("v0.3.0-rc1"), QStringLiteral("Test build"), false, true, QStringLiteral("x")));
        array.append(release(QStringLiteral("v0.2.5"), QStringLiteral("Fixes"), false, false, QStringLiteral("Fixed\nthings")));
        array.append(release(QStringLiteral("v0.2.0"), QStringLiteral("First"), false, false, QString()));
        const QByteArray list = QJsonDocument(array).toJson();
        const auto stable = NewerRelease(list, QStringLiteral("0.2.0"), false);
        QVERIFY(stable.has_value());
        QCOMPARE(stable->version, QStringLiteral("0.2.5"));
        QCOMPARE(stable->url, QStringLiteral("https://example.test/v0.2.5"));
        QVERIFY(stable->notes.contains(QStringLiteral("things")));
        const auto test = NewerRelease(list, QStringLiteral("0.2.0"), true);
        QVERIFY(test.has_value());
        QCOMPARE(test->version, QStringLiteral("0.3.0-rc1"));
        QVERIFY(!NewerRelease(list, QStringLiteral("0.2.5"), false).has_value());
        QVERIFY(!NewerRelease(QByteArray("{\"message\":\"rate limited\"}"), QStringLiteral("0.2.0"), true).has_value());
        QVERIFY(!NewerRelease(QByteArray("not json"), QStringLiteral("0.2.0"), true).has_value());
    }

    // Portable mode: a portable.txt beside the launcher (beside the .app on a Mac) makes the launcher's and the games'
    // settings live in that folder's data folder; without the file nothing changes
    void PortableFolders()
    {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const QString folder = QDir(work.path()).filePath(QStringLiteral("Games"));
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(PortableRoot(folder).isEmpty());
        QFile marker(QDir(folder).filePath(QStringLiteral("portable.txt")));
        QVERIFY(marker.open(QIODevice::WriteOnly));
        marker.close();
        QCOMPARE(PortableRoot(folder), QDir::cleanPath(folder));
#if defined(Q_OS_MACOS)
        // On a Mac the file sits beside the app, and the launcher runs from inside it
        const QString inside = QDir(folder).filePath(QStringLiteral("Outbreak.app/Contents/MacOS"));
        QVERIFY(QDir().mkpath(inside));
        QCOMPARE(PortableRoot(inside), QDir::cleanPath(folder));
#endif
    }

    // Started by RecompLauncher, everything is in the folder it gives (RECOMPLAUNCHER_DATA); without it nothing changes
    void RecompLauncherFolder()
    {
        const QStringList arguments{QStringLiteral("launcher")};
        QString error;
        Layout usual;
        QVERIFY(LayoutFromArguments(arguments, usual, error));
        QVERIFY(usual.gameSettingsRoot.isEmpty());
        QVERIFY(!UnderRecompLauncher());

        QTemporaryDir work;
        QVERIFY(work.isValid());
        qputenv("RECOMPLAUNCHER", "1");
        qputenv("RECOMPLAUNCHER_DATA", work.path().toUtf8());
        Layout given;
        const bool read = LayoutFromArguments(arguments, given, error);
        const bool under = UnderRecompLauncher();
        qunsetenv("RECOMPLAUNCHER");
        qunsetenv("RECOMPLAUNCHER_DATA");
        QVERIFY(read && under);
        QCOMPARE(given.gameSettingsRoot, QDir::cleanPath(work.path()));
        QCOMPARE(given.launcherFolder, QDir(work.path()).filePath(QStringLiteral("Biohazard Outbreak Launcher")));
    }

    // --prepare and --play: found only before the game's own options, and taken out with the discs they come with
    void WindowlessOptions()
    {
        const auto mode = [](QList<QByteArray> words) {
            QList<char*> argv;
            for (QByteArray& word : words)
            {
                argv << word.data();
            }
            return WindowlessModeOf(static_cast<int>(argv.size()), argv.data());
        };
        QVERIFY(mode({"launcher"}) == WindowlessMode::None);
        QVERIFY(mode({"launcher", "--", "--play"}) == WindowlessMode::None);
        QVERIFY(mode({"launcher", "--prepare"}) == WindowlessMode::Prepare);
        QVERIFY(mode({"launcher", "--play", "--file2=x"}) == WindowlessMode::Play);

        QStringList arguments{QStringLiteral("launcher"), QStringLiteral("--prepare"), QStringLiteral("--file1="),
                              QStringLiteral("--file2=a b.iso"), QStringLiteral("--games"), QStringLiteral("g"),
                              QStringLiteral("--"), QStringLiteral("--file1=kept")};
        const QList<GivenDisc> discs = TakeDiscs(arguments);
        QCOMPARE(discs.size(), 1);
        QVERIFY(discs[0].game == Game::File2);
        QCOMPARE(discs[0].path, QStringLiteral("a b.iso"));
        QCOMPARE(arguments, (QStringList{QStringLiteral("launcher"), QStringLiteral("--games"), QStringLiteral("g"),
                                         QStringLiteral("--"), QStringLiteral("--file1=kept")}));
    }

    // A PCSX2 card is brought in as the game's card: wrong files refused with the game's card untouched, a right one put in
    // place, and the card it replaces kept in the backups folder
    void MemoryCardImport()
    {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        // A file that can't be written is left short, and the checks below then refuse it
        const auto write = [&](const QString& name, qint64 size, const QByteArray& head, char fill) -> QString {
            QFile file(QDir(work.path()).filePath(name));
            if (file.open(QIODevice::WriteOnly))
            {
                QByteArray bytes(size, fill);
                bytes.replace(0, head.size(), head);
                file.write(bytes);
            }
            return file.fileName();
        };
        const QByteArray name = "Sony PS2 Memory Card Format 1.2.0.0";
        const QString good = write(QStringLiteral("good.ps2"), CardImageBytes, name, 'a');
        const QString newer = write(QStringLiteral("newer.ps2"), CardImageBytes, name, 'b');
        const QString small = write(QStringLiteral("small.ps2"), 8 * 1024 * 1024, name, 'c');
        const QString notCard = write(QStringLiteral("not.ps2"), CardImageBytes, "Some other file", 'd');
        QVERIFY(CardImageProblem(good).isEmpty());
        QVERIFY(!CardImageProblem(small).isEmpty());
        QVERIFY(!CardImageProblem(notCard).isEmpty());
        QVERIFY(!CardImageProblem(QDir(work.path()).filePath(QStringLiteral("missing.ps2"))).isEmpty());

        const QString game = QDir(work.path()).filePath(QStringLiteral("game"));
        const QString card = QDir(game).filePath(QStringLiteral("memcards/port0.ps2"));
        const QDir backups(QDir(game).filePath(QStringLiteral("memcards/backups")));
        QString error;

        // Refused: nothing is made
        QVERIFY(!ImportCard(small, game, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFileInfo::exists(card));

        // The first card: put in place, no backup (there was nothing to keep)
        QVERIFY2(ImportCard(good, game, error), qPrintable(error));
        QCOMPARE(QFileInfo(card).size(), CardImageBytes);
        QCOMPARE(backups.entryList(QDir::Files).size(), 0);

        // A second: the first is kept as a backup, with the first's bytes
        QVERIFY2(ImportCard(newer, game, error), qPrintable(error));
        QCOMPARE(backups.entryList(QDir::Files).size(), 1);
        QFile now(card);
        QVERIFY(now.open(QIODevice::ReadOnly));
        QCOMPARE(now.read(64).mid(40, 1), QByteArray("b"));
        QFile kept(backups.filePath(backups.entryList(QDir::Files).first()));
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.read(64).mid(40, 1), QByteArray("a"));

        // A third in the same second: a second backup, the first still there
        QVERIFY2(ImportCard(good, game, error), qPrintable(error));
        QCOMPARE(backups.entryList(QDir::Files).size(), 2);

        // A refused file leaves the game's card as it was
        QVERIFY(!ImportCard(notCard, game, error));
        QFile after(card);
        QVERIFY(after.open(QIODevice::ReadOnly));
        QCOMPARE(after.read(64).mid(40, 1), QByteArray("a"));
        QVERIFY(!QFileInfo::exists(card + QStringLiteral(".importing")));
    }

    void DiscVerdicts()
    {
        const QString file1 = Env("BH_TEST_FILE1_DISC");
        if (file1.isEmpty())
        {
            QSKIP("BH_TEST_FILE1_DISC isn't set");
        }
        const DiscVerdict good = IdentifyDisc(file1);
        QVERIFY2(good.supported, qPrintable(good.text));
        QCOMPARE(good.game, Game::File1);

        const DiscVerdict notDisc = IdentifyDisc(QCoreApplication::applicationFilePath());
        QVERIFY(!notDisc.supported);
        QVERIFY2(notDisc.text.contains(QLatin1String("isn't a PS2 disc image")), qPrintable(notDisc.text));

        if (const QString file2 = Env("BH_TEST_FILE2_DISC"); !file2.isEmpty())
        {
            const DiscVerdict original = IdentifyDisc(file2);
            QVERIFY2(original.supported, qPrintable(original.text));
            QCOMPARE(original.game, Game::File2);
        }
        const QString fan = Env("BH_TEST_FAN_DISC");
        if (!fan.isEmpty())
        {
            const DiscVerdict refused = IdentifyDisc(fan);
            QVERIFY(!refused.supported);
            QVERIFY(refused.recognised);
            QCOMPARE(refused.game, Game::File2);
            QVERIFY2(refused.text.contains(QLatin1String("fan translation")), qPrintable(refused.text));
        }
    }

    // The Content page offers the packs the game found, all but the RE4 content (held back from this release)
    void ContentWithoutRe4()
    {
        if (Env("BH_TEST_GAMES").isEmpty())
        {
            QSKIP("BH_TEST_GAMES isn't set");
        }
        QTemporaryDir work;
        QVERIFY(work.isValid());
        for (const char* pack : {"re4", "sharper"})
        {
            QVERIFY(QDir(work.path()).mkpath(QStringLiteral("Biohazard Outbreak Launcher/Packs/") + QLatin1String(pack)));
        }
        // (the folder everything is kept in, for the launcher and the games alike)
        qputenv("RECOMPLAUNCHER_DATA", work.path().toUtf8());
        const auto usual = qScopeGuard([] { qunsetenv("RECOMPLAUNCHER_DATA"); });
        Layout layout;
        QString error;
        QVERIFY(LayoutFromArguments({QStringLiteral("launcher"), QStringLiteral("--games"), Env("BH_TEST_GAMES")}, layout, error));
        Store store(layout.launcherFolder);
        const GamePrograms programs(layout);
        for (const GameInfo& info : AllGames())
        {
            store.SetInstalled(info.game, {QStringLiteral("disc.iso"), Language::English, work.path()});
            store.SetLastGame(info.game);
            GameMenu menu(programs, info.game);
            QVERIFY2(menu.Load(error), qPrintable(error));
            QStringList offered;
            const MenuPage* page = menu.Page(QStringLiteral("Gameplay"));
            QVERIFY(page);
            for (const MenuRow& row : page->rows)
            {
                offered << row.label;
            }
            QVERIFY2(offered.contains(QStringLiteral("RE4 content")), qPrintable(offered.join(QStringLiteral(", "))));

            LauncherWindow window(layout, store, programs);
            window.ShowPage(QStringLiteral("Content"));
            QStringList shown;
            for (const QCheckBox* tick : window.findChild<QWidget*>(QStringLiteral("Content"))->findChildren<QCheckBox*>())
            {
                shown << tick->text();
            }
            Picture(&window, QStringLiteral("content-") + QLatin1String(info.id));
            QCOMPARE(shown, QStringList{QStringLiteral("sharper")});
        }
    }

    // Both discs ticked or typed in at once: one run of the wizard sets both games up, each with its own English patch
    void WizardSetsUpBothGames()
    {
        const QString file1 = Env("BH_TEST_FILE1_DISC"), file2 = Env("BH_TEST_FILE2_DISC");
        if (file1.isEmpty() || file2.isEmpty() || Env("BH_TEST_GAMES").isEmpty())
        {
            QSKIP("BH_TEST_GAMES, BH_TEST_FILE1_DISC or BH_TEST_FILE2_DISC isn't set");
        }
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const bool japanese = Env("BH_TEST_LANGUAGE") == QLatin1String("japanese");
        QStringList arguments = {QStringLiteral("launcher"),        QStringLiteral("--games"), Env("BH_TEST_GAMES"),
                                 QStringLiteral("--config"),        work.path() + QStringLiteral("/launcher"),
                                 QStringLiteral("--game-settings"), work.path() + QStringLiteral("/games")};
        if (!Env("BH_TEST_BUILDER").isEmpty())
        {
            arguments << QStringLiteral("--builder") << Env("BH_TEST_BUILDER");
        }
        if (!Env("BH_TEST_PYTHON").isEmpty())
        {
            arguments << QStringLiteral("--python") << Env("BH_TEST_PYTHON");
        }
        Layout layout;
        QString error;
        QVERIFY2(LayoutFromArguments(arguments, layout, error), qPrintable(error));
        Store store(layout.launcherFolder);
        const GamePrograms programs(layout);
        InstallWizard wizard(layout, store, programs, std::nullopt);
        wizard.show();
        QVERIFY(QTest::qWaitForWindowExposed(&wizard));
        QAbstractButton* next = wizard.button(QWizard::NextButton);
        QTest::mouseClick(next, Qt::LeftButton);
        wizard.currentPage()->findChild<QRadioButton*>(QStringLiteral("methodChoose"))->setChecked(true);
        QTest::mouseClick(next, Qt::LeftButton);
        auto* path1 = wizard.currentPage()->findChild<QLineEdit*>(QStringLiteral("discPath-file1"));
        auto* path2 = wizard.currentPage()->findChild<QLineEdit*>(QStringLiteral("discPath-file2"));
        QVERIFY2(path1 && path2, "the disc page has no box for each game");

        // Either box alone will do; a disc in the other game's box won't, and stops Next until it's put right
        QVERIFY(!next->isEnabled());
        path2->setText(QDir::toNativeSeparators(file2));
        QVERIFY(next->isEnabled());
        path1->setText(QDir::toNativeSeparators(file2));
        QVERIFY(!next->isEnabled());
        Picture(&wizard, QStringLiteral("both-1-disc-in-the-wrong-box"));
        path1->setText(QDir::toNativeSeparators(file1));
        QVERIFY(next->isEnabled());
        Picture(&wizard, QStringLiteral("both-2-discs"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::LanguagePageId));
        wizard.currentPage()
            ->findChild<QRadioButton*>(japanese ? QStringLiteral("japanese") : QStringLiteral("english"))
            ->setChecked(true);
        Picture(&wizard, QStringLiteral("both-3-language"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::ImportPageId));
        Picture(&wizard, QStringLiteral("both-4-import"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::InstallPageId));
        auto* bar = wizard.currentPage()->findChild<QProgressBar*>(QStringLiteral("installProgress"));
        if (!japanese)
        {
            // The first game is kept as soon as it's done, while the second is still being made
            QTRY_VERIFY_WITH_TIMEOUT(bar->value() > 60, 300000);
            QVERIFY(store.Installed(Game::File1) && !store.Installed(Game::File2));
            QVERIFY(!next->isEnabled());
            Picture(&wizard, QStringLiteral("both-5-installing"));
        }
        QTRY_VERIFY_WITH_TIMEOUT(wizard.currentPage()->isComplete(), 300000);
        QCOMPARE(bar->value(), 100);
        Picture(&wizard, QStringLiteral("both-6-installed"));
        QTest::mouseClick(next, Qt::LeftButton);
        Picture(&wizard, QStringLiteral("both-7-finish"));
        QTest::mouseClick(wizard.button(QWizard::FinishButton), Qt::LeftButton);
        QCOMPARE(wizard.result(), int(QDialog::Accepted));

        QStringList folders;
        for (const GameInfo& info : AllGames())
        {
            const std::optional<Installation> installed = store.Installed(info.game);
            QVERIFY2(installed, info.id);
            QCOMPARE(installed->disc, info.game == Game::File1 ? file1 : file2);
            QCOMPARE(installed->language, japanese ? Language::Japanese : Language::English);
            QCOMPARE(QFileInfo::exists(GameStarter::EnglishPatchPath(*installed)), !japanese);
            QVERIFY(japanese || !GameStarter::EnglishPatchDue(layout, *installed));
            folders << installed->settingsFolder;
        }
        QVERIFY(folders[0] != folders[1]);
        QCOMPARE(store.LastGame(), Game::File1);

        LauncherWindow window(layout, store, programs);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        for (const GameInfo& info : AllGames())
        {
            QVERIFY2(window.findChild<QRadioButton*>(QLatin1String(info.id))->isEnabled(), info.id);
        }
        Picture(&window, QStringLiteral("both-8-launcher"));
    }

    void WizardThenLauncherThenPlay()
    {
        const QString work = Env("BH_TEST_WORK");
        // The game set up and played: File 1, or File 2 with BH_TEST_GAME=file2 (each from its own disc)
        Game game = Game::File1;
        if (!Env("BH_TEST_GAME").isEmpty())
        {
            QVERIFY2(GameFromId(Env("BH_TEST_GAME"), game), "BH_TEST_GAME is file1 or file2");
        }
        const QString disc = Env(game == Game::File2 ? "BH_TEST_FILE2_DISC" : "BH_TEST_FILE1_DISC");
        if (work.isEmpty() || disc.isEmpty() || Env("BH_TEST_GAMES").isEmpty())
        {
            QSKIP("BH_TEST_WORK, BH_TEST_GAMES or the game's BH_TEST_FILE1_DISC / BH_TEST_FILE2_DISC isn't set");
        }
        const bool japanese = Env("BH_TEST_LANGUAGE") == QLatin1String("japanese");
        QStringList arguments = {QStringLiteral("launcher"),      QStringLiteral("--games"),  Env("BH_TEST_GAMES"),
                                 QStringLiteral("--config"),      work + QStringLiteral("/launcher"),
                                 QStringLiteral("--game-settings"), work + QStringLiteral("/games")};
        if (!Env("BH_TEST_BUILDER").isEmpty())
        {
            arguments << QStringLiteral("--builder") << Env("BH_TEST_BUILDER");
        }
        if (!Env("BH_TEST_PYTHON").isEmpty())
        {
            arguments << QStringLiteral("--python") << Env("BH_TEST_PYTHON");
        }
        arguments << QStringLiteral("--") << Env("BH_TEST_GAME_ARGS").split(QLatin1Char(' '), Qt::SkipEmptyParts);
        Layout layout;
        QString error;
        QVERIFY2(LayoutFromArguments(arguments, layout, error), qPrintable(error));
        Store store(layout.launcherFolder);
        QVERIFY(!store.AnyInstalled());
        const GamePrograms programs(layout);
        MessageWatcher messages;

        // The wizard: welcome, the disc (a fan translation refused, then the game's), the language, the install, the end
        InstallWizard wizard(layout, store, programs, std::nullopt);
        wizard.show();
        QVERIFY(QTest::qWaitForWindowExposed(&wizard));
        Picture(&wizard, QStringLiteral("1-wizard-welcome"));
        QAbstractButton* next = wizard.button(QWizard::NextButton);
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::MethodPageId));
        auto* choose = wizard.currentPage()->findChild<QRadioButton*>(QStringLiteral("methodChoose"));
        QVERIFY(choose);
        QTest::mouseClick(choose, Qt::LeftButton, {}, QPoint(8, choose->height() / 2));
        QVERIFY(choose->isChecked());
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::DiscPageId));
        auto* path = wizard.currentPage()->findChild<QLineEdit*>(QStringLiteral("discPath-") + QLatin1String(Info(game).id));
        auto* verdict =
            wizard.currentPage()->findChild<QLabel*>(QStringLiteral("discVerdict-") + QLatin1String(Info(game).id));
        QVERIFY(path && verdict);
        if (const QString fan = Env("BH_TEST_FAN_DISC"); !fan.isEmpty())
        {
            path->setText(QDir::toNativeSeparators(fan));
            QVERIFY2(verdict->text().contains(QLatin1String("fan translation")), qPrintable(verdict->text()));
            QVERIFY(!next->isEnabled());
            Picture(&wizard, QStringLiteral("2-wizard-disc-fan-translation-refused"));
        }
        path->setText(QDir::toNativeSeparators(disc));
        QVERIFY2(next->isEnabled(), qPrintable(verdict->text()));
        Picture(&wizard, QStringLiteral("3-wizard-disc-%1").arg(QLatin1String(Info(game).id)));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::LanguagePageId));
        auto* language = wizard.currentPage()->findChild<QRadioButton*>(japanese ? QStringLiteral("japanese")
                                                                                 : QStringLiteral("english"));
        QVERIFY(language);
        // (on its circle: like a check box, a radio button as wide as the page takes clicks on its circle and text only)
        QTest::mouseClick(language, Qt::LeftButton, {}, QPoint(8, language->height() / 2));
        QVERIFY(language->isChecked());
        Picture(&wizard, QStringLiteral("4-wizard-language"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::ImportPageId));
        QVERIFY(next->isEnabled());
        Picture(&wizard, QStringLiteral("4b-wizard-import"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::InstallPageId));
        auto* bar = wizard.currentPage()->findChild<QProgressBar*>(QStringLiteral("installProgress"));
        QVERIFY(bar);
        if (!japanese)
        {
            QTRY_VERIFY_WITH_TIMEOUT(bar->value() >= 45 || wizard.currentPage()->isComplete(), 300000);
            Picture(&wizard, QStringLiteral("5-wizard-installing"));
        }
        QTRY_VERIFY2_WITH_TIMEOUT(wizard.currentPage()->isComplete(), qPrintable(messages.m_seen.join('\n')), 300000);
        Picture(&wizard, QStringLiteral("6-wizard-installed"));
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(wizard.currentId(), int(InstallWizard::FinishPageId));
        Picture(&wizard, QStringLiteral("7-wizard-finish"));
        QTest::mouseClick(wizard.button(QWizard::FinishButton), Qt::LeftButton);
        QCOMPARE(wizard.result(), int(QDialog::Accepted));

        const std::optional<Installation> installed = store.Installed(game);
        QVERIFY(installed);
        QCOMPARE(installed->language, japanese ? Language::Japanese : Language::English);
        QCOMPARE(QFileInfo::exists(QDir(installed->settingsFolder).filePath(QStringLiteral("english.patch"))), !japanese);

        // The launcher: each page, then Original on and off, then Play
        LauncherWindow window(layout, store, programs);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* chosen = window.findChild<QRadioButton*>(QLatin1String(Info(game).id));
        QVERIFY(chosen && chosen->isChecked());
        int number = 8;
        for (const char* page : {"Play", "Graphics", "Sound", "Controls", "Mods", "Online", "Advanced"})
        {
            window.ShowPage(QLatin1String(page));
            Picture(&window, QStringLiteral("%1-launcher-%2").arg(number++).arg(QString::fromLatin1(page).toLower()));
        }
        // The settings are the game's own now: the wizard put the language it asked for in the game's Language tab
        GameMenu check(programs, game);
        QVERIFY2(check.Load(error), qPrintable(error));
        const MenuPage* languages = check.Page(QStringLiteral("Language"));
        QVERIFY(languages);
        int chosenLanguage = -1;
        for (const MenuRow& row : languages->rows)
        {
            if (row.label == QLatin1String("Language"))
            {
                chosenLanguage = row.value;
            }
        }
        QCOMPARE(chosenLanguage, japanese ? 1 : 0);
        QVERIFY2(messages.m_seen.isEmpty(), qPrintable(messages.m_seen.join('\n')));

        window.ShowPage(QStringLiteral("Play"));
        QSignalSpy started(&window.Starter(), &GameStarter::GameStarted);
        QSignalSpy finished(&window.Starter(), &GameStarter::GameFinished);
        QTest::mouseClick(window.findChild<QAbstractButton*>(QStringLiteral("play")), Qt::LeftButton);
        QTRY_VERIFY2_WITH_TIMEOUT(started.count() == 1, qPrintable(messages.m_seen.join('\n')), 300000);
        Picture(&window, QStringLiteral("%1-launcher-game-running").arg(number++));
        QTRY_VERIFY2_WITH_TIMEOUT(finished.count() == 1, qPrintable(messages.m_seen.join('\n')), 600000);
        QCOMPARE(finished.first().first().toInt(), 0);
        QVERIFY2(messages.m_seen.isEmpty(), qPrintable(messages.m_seen.join('\n')));
    }
};

QTEST_MAIN(LauncherTest)
#include "launcher_test.moc"
