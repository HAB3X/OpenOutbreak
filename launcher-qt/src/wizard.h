// The install wizard, laid out as OpenMW's installation wizard is: a welcome; how to find the game (disc images found for you,
// one you choose, or none yet); the disc image identified (File 1 or File 2, the supported Japanese disc only); English or
// Japanese; what to bring in (saves from a PCSX2 memory card); the install, with a progress bar; and a last page that says
// what was done. Run at the first start, and again from the launcher to add the other game or change the language.
#pragma once

#include "layout.h"
#include "programs.h"
#include "starter.h"
#include "store.h"

#include <QThread>
#include <QWizard>
#include <QWizardPage>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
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
    int nextId() const override;

private:
    void Identify();

    InstallWizard* m_wizard;
    QLineEdit* m_path;
    QLabel* m_verdict;
    bool m_usable = false;
};

// How to find the game: disc images found for the player, a file they choose, or none to hand
class MethodPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit MethodPage(InstallWizard* wizard);
    int nextId() const override;

private:
    QRadioButton* m_find;
    QRadioButton* m_choose;
    QRadioButton* m_none;
};

// The disc images found in the usual folders, each named as the game it is (or why it can't be used)
class FoundPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit FoundPage(InstallWizard* wizard);
    ~FoundPage() override;
    void initializePage() override;
    void cleanupPage() override;
    bool isComplete() const override;
    bool validatePage() override;
    int nextId() const override;

private:
    void Add(const QString& path, bool supported, int game, const QString& text);

    InstallWizard* m_wizard;
    QListWidget* m_list;
    QLabel* m_status;
    QThread* m_thread = nullptr;
    // Bumped each time the page starts a search, so a search the player went Back from isn't added to the new list
    int m_search = 0;
};

// For a player with no disc image to hand: what is needed, and that nothing here can provide it
class NoDiscPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit NoDiscPage(InstallWizard* wizard);
    int nextId() const override { return -1; }
};

// What to bring in from elsewhere (OpenMW's "import settings" page): the saves on a PCSX2 memory card
class ImportPage : public QWizardPage
{
    Q_OBJECT

public:
    explicit ImportPage(InstallWizard* wizard);
    bool isComplete() const override;
    bool validatePage() override;

private:
    void Check();

    InstallWizard* m_wizard;
    QCheckBox* m_import;
    QLineEdit* m_path;
    QLabel* m_problem;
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
        MethodPageId,
        FoundPageId,
        DiscPageId,
        NoDiscPageId,
        LanguagePageId,
        ImportPageId,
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
    // The disc `path` taken for `ChosenGame()`: the game checks it too and gives its settings folder, which goes in Chosen()
    // along with the disc; false with `error` set when the game refuses it
    bool UseDisc(const QString& path, QString& error);
    // A PCSX2 memory card the player asked to bring in (empty for none): put in the game's saves once it is installed
    QString& CardToImport() { return m_cardToImport; }
    // What was done to the saves, said on the last page
    QString& ImportResult() { return m_importResult; }

private:
    const Layout& m_layout;
    Store& m_store;
    const GamePrograms& m_programs;
    std::optional<Game> m_wanted;
    Game m_game = Game::File1;
    Installation m_installation;
    QString m_cardToImport;
    QString m_importResult;
};
