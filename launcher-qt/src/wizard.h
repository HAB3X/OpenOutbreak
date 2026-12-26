// The install wizard, laid out as OpenMW's installation wizard is: a welcome; how to find the games (disc images found for you,
// ones you choose, or none yet); the disc images identified (File 1, File 2 or both, the supported Japanese discs only);
// English or Japanese; what to bring in (saves from a PCSX2 memory card); the install, one game after the other, with a
// progress bar; and a last page that says what was done. Run at the first start, and again from the launcher to add the other
// game or change the language.
#pragma once

#include "layout.h"
#include "programs.h"
#include "starter.h"
#include "store.h"

#include <QMap>
#include <QThread>
#include <QWizard>
#include <QWizardPage>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QProgressBar;
class QRadioButton;
class QVBoxLayout;

class InstallWizard;

// The disc images chosen by hand: a box for each game, either or both filled in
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
    struct Box
    {
        QLineEdit* path = nullptr;
        QLabel* verdict = nullptr;
        bool usable = false;
    };

    void AddBox(QVBoxLayout* layout, Game game);
    void Identify(Game game);

    InstallWizard* m_wizard;
    QMap<Game, Box> m_boxes;
    QLabel* m_problem;
};

// How to find the games: disc images found for the player, files they choose, or none to hand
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

// The disc images found in the usual folders, each named as the game it is (or why it can't be used). The player ticks the ones
// to set up: one for each game at most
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

    // A disc image put in the list (the search does this; so do the tests). The first one found of a game not set up yet is
    // ticked for the player
    void Add(const QString& path, bool usable, Game game, const QString& text);

private:
    QListWidgetItem* Find(const QString& path) const;
    // The disc image ticked for each game
    QMap<Game, QString> Ticked() const;
    void KeepOneTickPerGame(const QListWidgetItem* ticked);

    InstallWizard* m_wizard;
    QListWidget* m_list;
    QLabel* m_status;
    QThread* m_thread = nullptr;
    // The row's tick before the click being made
    Qt::CheckState m_pressed = Qt::Unchecked;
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
    void initializePage() override;
    bool isComplete() const override;
    bool validatePage() override;

private:
    void Check();

    InstallWizard* m_wizard;
    QCheckBox* m_import;
    QLabel* m_about;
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
    // The games chosen are installed one after the other: the next one started, or the end when none is left
    void InstallNext();
    void GameDone();
    Game Installing() const { return m_games[m_current]; }
    void ShowProgress(double fraction, const QString& step);
    void Log(const QString& line);

    InstallWizard* m_wizard;
    GameStarter* m_starter;
    QProgressBar* m_bar;
    QLabel* m_step;
    QPlainTextEdit* m_log;
    QList<Game> m_games;
    qsizetype m_current = 0;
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
    QMap<Game, Installation>& Chosen() { return m_chosen; }
    // The titles of the games chosen, for a sentence: "Biohazard Outbreak and Biohazard Outbreak File 2"
    QString ChosenTitles() const;
    // The disc images taken as the games to set up: each game checks its own too and gives its settings folder, which goes in
    // Chosen() along with the disc; false with `error` set, and nothing chosen, when a game refuses its disc
    bool UseDiscs(const QMap<Game, QString>& discs, QString& error);
    // A PCSX2 memory card the player asked to bring in (empty for none): put in each chosen game's saves once it is installed
    QString& CardToImport() { return m_cardToImport; }
    // What was done to the saves, said on the last page
    QString& ImportResult() { return m_importResult; }

private:
    const Layout& m_layout;
    Store& m_store;
    const GamePrograms& m_programs;
    std::optional<Game> m_wanted;
    QMap<Game, Installation> m_chosen;
    QString m_cardToImport;
    QString m_importResult;
};
