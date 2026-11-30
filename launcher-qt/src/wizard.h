// The install wizard (OpenMW's wizard is the model for its flow: a welcome, then pages with Back and Next): the player's disc
// image chosen and identified (File 1 or File 2, the supported Japanese disc only), English or Japanese chosen, the English
// patch made from the disc with a progress bar, then a last page. Run at the first start, and again from the launcher to add
// the other game or change the language.
#pragma once

#include "layout.h"
#include "programs.h"
#include "starter.h"
#include "store.h"

#include <QWizard>
#include <QWizardPage>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QRadioButton;

class InstallWizard;

class DiscPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit DiscPage(InstallWizard* wizard);
    void initializePage() override;
    bool isComplete() const override;
    bool validatePage() override;

private:
    void Identify();

    InstallWizard* m_wizard;
    QLineEdit* m_path;
    QLabel* m_verdict;
    bool m_usable = false;
};

class LanguagePage : public QWizardPage
{
    Q_OBJECT

public:
    explicit LanguagePage(InstallWizard* wizard);
    void initializePage() override;
    bool validatePage() override;

private:
    InstallWizard* m_wizard;
    QRadioButton* m_english;
    QRadioButton* m_japanese;
};

class InstallPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit InstallPage(InstallWizard* wizard);
    void initializePage() override;
    void cleanupPage() override;
    bool isComplete() const override;

private:
    void Done();
    void Log(const QString& line);

    InstallWizard* m_wizard;
    GameStarter* m_starter;
    QProgressBar* m_bar;
    QLabel* m_step;
    QPlainTextEdit* m_log;
    bool m_done = false;
};

class InstallWizard : public QWizard
{
    Q_OBJECT

public:
    enum PageId
    {
        IntroPageId,
        DiscPageId,
        LanguagePageId,
        InstallPageId,
        FinishPageId,
    };

    // `wanted`: the game the launcher asked to add (its name in the disc page's text), if any
    InstallWizard(const Layout& layout, Store& store, const GamePrograms& programs, std::optional<Game> wanted,
                  QWidget* parent = nullptr);

    const Layout& LayoutUsed() const { return m_layout; }
    Store& StoreUsed() { return m_store; }
    const GamePrograms& Programs() const { return m_programs; }
    std::optional<Game> Wanted() const { return m_wanted; }

    // What the pages have chosen so far
    Game ChosenGame() const { return m_game; }
    Installation& Chosen() { return m_installation; }
    void Choose(Game game) { m_game = game; }

private:
    const Layout& m_layout;
    Store& m_store;
    const GamePrograms& m_programs;
    std::optional<Game> m_wanted;
    Game m_game = Game::File1;
    Installation m_installation;
};
