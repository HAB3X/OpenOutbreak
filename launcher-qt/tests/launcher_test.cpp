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
#include "disc.h"
#include "launcherwindow.h"
#include "layout.h"
#include "programs.h"
#include "store.h"
#include "wizard.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QRadioButton>
#include <QSignalSpy>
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
        QCOMPARE(wizard.currentId(), int(InstallWizard::DiscPageId));
        auto* path = wizard.currentPage()->findChild<QLineEdit*>(QStringLiteral("discPath"));
        auto* verdict = wizard.currentPage()->findChild<QLabel*>(QStringLiteral("discVerdict"));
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
        window.ShowPage(QStringLiteral("Mods"));
        auto* original = window.findChild<QCheckBox*>(QStringLiteral("original"));
        QVERIFY(original && original->isEnabled() && !original->isChecked());
        // (on its box: a check box takes clicks on its box and text only, and this one is as wide as the page)
        const QPoint box(8, original->height() / 2);
        QTest::mouseClick(original, Qt::LeftButton, {}, box);
        GameMenu check(programs, game);
        QVERIFY2(check.Load(error), qPrintable(error));
        const auto originalValue = [&check] {
            for (const MenuRow& row : check.Page(QStringLiteral("Gameplay"))->rows)
            {
                if (row.label == QLatin1String("Original game"))
                {
                    return row.value;
                }
            }
            return -1;
        };
        QCOMPARE(originalValue(), 1);
        Picture(&window, QStringLiteral("%1-launcher-mods-original-on").arg(number++));
        QTest::mouseClick(original, Qt::LeftButton, {}, box);
        QVERIFY2(check.Load(error), qPrintable(error));
        QCOMPARE(originalValue(), 0);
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
