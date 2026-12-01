// Where the launcher finds what it drives: the games' programs, the English patch builder and the Python that runs it, and
// where it keeps its own settings. The defaults are the shipped layouts (the Mac app, the Windows and Linux folders, all made
// by tools/make_app.py and tools/make_windows.py); the options override them for a development build or a test.
#pragma once

#include "games.h"

#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

struct Layout
{
    // The folder with biohazard-file1 and biohazard-file2 (.exe on Windows)
    QString gamesFolder;
    // The builder's root: tools/bh_build_patch.py and what it reads, in the repository's layout (the app's english-patch
    // folder, or the repository itself)
    QString builderFolder;
    // The Python that runs the builder, the options it needs before "-c", and its environment
    QString python;
    QStringList pythonOptions;
    QProcessEnvironment pythonEnvironment;
    // The launcher's own settings folder (launcher.ini)
    QString launcherFolder;
    // Tests only: each game's settings in ROOT/file1 and ROOT/file2 (--settings); empty for the games' own folders
    QString gameSettingsRoot;
    // Passed on to the game when it starts (the launcher's arguments after "--")
    QStringList gameArguments;

    QString ProgramPath(Game game) const;
    bool HasProgram(Game game) const;
    // The builder's version (its VERSION file, written by the packaging): the English patch is made again when it changes
    QString BuilderVersion() const;
};

// The layout from the launcher's arguments (see Usage()); false with `error` set when they're wrong
bool LayoutFromArguments(const QStringList& arguments, Layout& layout, QString& error);
QString Usage();
// The launcher's own folder when --config doesn't name one: "Biohazard Outbreak Launcher" beside the games' settings
// folders (the runtime's settings root: ps2_settings_root). The Studio writes the RE4 pack in it, where the games read it
QString DefaultLauncherFolder();
