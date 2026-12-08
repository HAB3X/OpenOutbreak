// The launcher's window (OpenMW's launcher is the model for its layout: the pages as icons across the top, a big Play button
// at the bottom right): a Play page to choose File 1 or File 2 (or add the one not set up), the games' own settings on the
// Graphics, Sound, Controls and Mods pages, Online, and Advanced (folders, the wizard again). The settings pages show the
// game chosen on the Play page.
#pragma once

#include "layout.h"
#include "programs.h"
#include "starter.h"
#include "store.h"
#include "update.h"

#include <QMainWindow>

#include <memory>
#include <optional>

class MenuView;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;

class LauncherWindow : public QMainWindow
{
    Q_OBJECT

public:
    LauncherWindow(const Layout& layout, Store& store, const GamePrograms& programs, QWidget* parent = nullptr);
    ~LauncherWindow() override;

    // Everything shown again from the launcher's settings (after the wizard)
    void Refresh();
    // The install wizard (to add `wanted`, if given); true when it finished
    bool RunWizard(std::optional<Game> wanted);
    void ShowPage(const QString& name);
    GameStarter& Starter() { return *m_starter; }
    // Looks for a newer release (unless the player turned that off) and shows a notice at the top when there is one
    void CheckForUpdates();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    struct GameCard
    {
        QLabel* status = nullptr;
        QPushButton* add = nullptr;
    };

    QWidget* MakePlayPage();
    QWidget* MakeGraphicsPage();
    QWidget* MakeModsPage();
    QWidget* MakeOnlinePage();
    QWidget* MakeAdvancedPage();
    void ImportMemoryCard();
    void ShowUpdate(const ReleaseInfo& release);
    MenuView* AddMenuView(const QStringList& pages, const QSet<QString>& hidden = {});
    void AddPage(const QString& name, const QIcon& icon, QWidget* page);

    void Select(Game game);
    void LoadSettings();
    void ShowSettings();
    void Play();
    void ShowProblem(const QString& message);
    void SetBusy(bool busy, const QString& status);

    const Layout& m_layout;
    Store& m_store;
    const GamePrograms& m_programs;
    GameStarter* m_starter;
    Game m_game = Game::File1;
    std::unique_ptr<GameMenu> m_menu;
    bool m_quitWhenGameEnds = false;

    QListWidget* m_pageList = nullptr;
    QStackedWidget* m_pages = nullptr;
    QLabel* m_settingsOf = nullptr;
    QButtonGroup* m_choice = nullptr;
    GameCard m_cards[2];
    QList<MenuView*> m_views;
    QComboBox* m_renderer = nullptr;
    QCheckBox* m_original = nullptr;
    QWidget* m_modRows = nullptr;
    QLabel* m_re4 = nullptr;
    QLineEdit* m_dns = nullptr;
    QLabel* m_advanced = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_play = nullptr;
    QFrame* m_updateBanner = nullptr;
    QLabel* m_updateText = nullptr;
    ReleaseInfo m_update;
    UpdateChecker* m_checker = nullptr;
};
