// The games' programs as the launcher uses them besides playing: the runtime's options that check a disc (--disc-check) and
// print or change the PC menus' settings (--menu-json, --menu-set, --menu-bind), each a short run with no window
// (ps2-native-runtime/runtime/src/boot.cpp)
#pragma once

#include "layout.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

struct ProgramResult
{
    int status = -1;
    QByteArray output;
    QString errors;
    // What went wrong, in the program's own last words ("[ps2] " left off)
    QString Problem() const;
};

class GamePrograms
{
public:
    explicit GamePrograms(const Layout& layout) : m_layout(layout) {}

    ProgramResult Run(Game game, const QStringList& arguments) const;
    // {"--settings", DIR} when the layout keeps the games' settings elsewhere (tests); empty otherwise
    QStringList SettingsOption(Game game) const;
    // The disc checked by the game itself (and remembered by it: disc_image.txt, bindings.txt's defaults); its settings
    // folder on success, the game's reason on failure
    bool CheckDisc(Game game, const QString& disc, QString& settingsFolder, QString& error) const;

    const Layout& LayoutUsed() const { return m_layout; }

private:
    const Layout& m_layout;
};

// One row of the PC menus (ui/menus.cpp's MenusPrintJson): a heading, a choice, a slider, an action or a key binding
struct MenuRow
{
    QString label;
    QString description;
    QString kind;
    QString group;
    int value = 0;
    int minimum = 0;
    int maximum = 0;
    QStringList choices;
    int action = -1;
    QStringList keys;
};

struct MenuPage
{
    QString title;
    QList<MenuRow> rows;
};

// A game's settings as its own PC menus have them: read and changed through the game, so the launcher shows and saves
// exactly what the in-game menus (F10) do
class GameMenu
{
public:
    GameMenu(const GamePrograms& programs, Game game) : m_programs(programs), m_game(game) {}

    bool Load(QString& error);
    const MenuPage* Page(const QString& title) const;
    bool Set(const QString& page, const QString& row, int value, QString& error);
    bool Bind(int action, int slot, const QString& key, QString& error);
    Game GameShown() const { return m_game; }

private:
    const GamePrograms& m_programs;
    Game m_game;
    QList<MenuPage> m_pages;
};
