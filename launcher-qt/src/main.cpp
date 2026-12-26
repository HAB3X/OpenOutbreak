// The OpenOutbreak launcher: the install wizard at the first start (or while no game is set up), then the launcher
#include "launcherwindow.h"
#include "layout.h"
#include "programs.h"
#include "store.h"
#include "windowless.h"
#include "wizard.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>

#include <cstdio>

int main(int argc, char** argv)
{
    switch (WindowlessModeOf(argc, argv))
    {
    case WindowlessMode::Prepare: return RunPrepare(argc, argv);
    case WindowlessMode::Play: return RunPlay(argc, argv);
    case WindowlessMode::None: break;
    }
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("OpenOutbreak"));
    Layout layout;
    QString error;
    if (!LayoutFromArguments(QApplication::arguments(), layout, error))
    {
        std::fprintf(stderr, "biohazard-launcher: %s\n%s", qPrintable(error), qPrintable(Usage()));
        return 2;
    }
    if (!layout.HasProgram(Game::File1) && !layout.HasProgram(Game::File2))
    {
        QMessageBox::critical(nullptr, QApplication::applicationName(),
                              QStringLiteral("Neither game's program is in %1 (biohazard-file1, biohazard-file2): the "
                                             "launcher has nothing to start. Make the app or folder again.")
                                  .arg(QDir::toNativeSeparators(layout.gamesFolder)));
        return 1;
    }
    Store store(layout.launcherFolder);
    const GamePrograms programs(layout);
    if (!store.AnyInstalled())
    {
        // (stopped while the second of two games was being set up, the first is still there to play)
        InstallWizard wizard(layout, store, programs, std::nullopt);
        wizard.exec();
        if (!store.AnyInstalled())
        {
            return 0;
        }
    }
    LauncherWindow window(layout, store, programs);
    window.show();
    window.CheckForUpdates();
    return QApplication::exec();
}
