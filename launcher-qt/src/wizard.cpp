#include "wizard.h"

#include "disc.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace
{
QLabel* Paragraph(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QString GamesInLauncher(const Layout& layout)
{
    QStringList names;
    for (const GameInfo& info : AllGames())
    {
        if (layout.HasProgram(info.game))
        {
            names << QStringLiteral("%1 (%2)").arg(QLatin1String(info.title), QLatin1String(info.code));
        }
    }
    return names.join(QStringLiteral(" and "));
}

class IntroPage : public QWizardPage
{
public:
    explicit IntroPage(const Layout& layout)
    {
        setTitle(QStringLiteral("Welcome to Biohazard Outbreak"));
        setSubTitle(QStringLiteral("This wizard sets up a game from your own disc image, in English or in Japanese."));
        auto* layoutBox = new QVBoxLayout(this);
        layoutBox->addWidget(Paragraph(
            QStringLiteral("This launcher plays %1: the Japanese PlayStation 2 releases, recompiled to run natively on "
                           "this computer.")
                .arg(GamesInLauncher(layout)),
            this));
        layoutBox->addWidget(Paragraph(
            QStringLiteral("You need a disc image of the Japanese release: an .iso, or a .cue with its .bin. File 2 must be "
                           "version 1.03. American, European and fan-translated images can't be used: the English "
                           "comes from a patch this wizard makes from your own disc, which takes about a minute."),
            this));
        layoutBox->addWidget(Paragraph(
            QStringLiteral("No game data comes with this launcher. You can run this wizard again from the launcher to add "
                           "the other game or change the language."),
            this));
        layoutBox->addStretch(1);
    }
};

class FinishPage : public QWizardPage
{
public:
    explicit FinishPage(InstallWizard* wizard) : m_wizard(wizard)
    {
        setTitle(QStringLiteral("Ready to play"));
        auto* layout = new QVBoxLayout(this);
        m_text = Paragraph(QString(), this);
        layout->addWidget(m_text);
        layout->addStretch(1);
    }

    void initializePage() override
    {
        const GameInfo& info = Info(m_wizard->ChosenGame());
        const bool english = m_wizard->Chosen().language == Language::English;
        m_text->setText(QStringLiteral("%1 is set up in %2.\n\nPress Finish to open the launcher: choose the game on its "
                                       "Play page, change its settings on the other pages, and press Play.")
                            .arg(QLatin1String(info.title),
                                 english ? QStringLiteral("English") : QStringLiteral("Japanese")));
    }

private:
    InstallWizard* m_wizard;
    QLabel* m_text;
};
}

// --- the disc ---------------------------------------------------------------------------------------------------------

DiscPage::DiscPage(InstallWizard* wizard) : m_wizard(wizard)
{
    setTitle(QStringLiteral("Your disc image"));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(Paragraph(QStringLiteral("Choose your disc image of Biohazard Outbreak (SLPM-65428) or File 2 "
                                               "(SLPM-65692, version 1.03). The wizard tells which game it is."),
                                this));
    auto* row = new QHBoxLayout;
    m_path = new QLineEdit(this);
    m_path->setObjectName(QStringLiteral("discPath"));
    m_path->setPlaceholderText(QStringLiteral("The disc image (.iso, .cue or .bin)"));
    auto* browse = new QPushButton(QStringLiteral("Browse…"), this);
    row->addWidget(m_path, 1);
    row->addWidget(browse);
    layout->addLayout(row);
    m_verdict = Paragraph(QString(), this);
    m_verdict->setObjectName(QStringLiteral("discVerdict"));
    layout->addWidget(m_verdict);
    layout->addStretch(1);

    connect(m_path, &QLineEdit::textChanged, this, &DiscPage::Identify);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString start = m_path->text().isEmpty()
                                  ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
                                  : QFileInfo(m_path->text()).path();
        const QString chosen = QFileDialog::getOpenFileName(this, QStringLiteral("Your disc image"), start,
                                                            QStringLiteral("PS2 disc images (*.iso *.cue *.bin *.img);;"
                                                                           "Any file (*)"));
        if (!chosen.isEmpty())
        {
            m_path->setText(QDir::toNativeSeparators(chosen));
        }
    });
}

void DiscPage::initializePage()
{
    if (const std::optional<Game> wanted = m_wizard->Wanted())
    {
        const GameInfo& info = Info(*wanted);
        setSubTitle(QStringLiteral("Adding %1: choose your disc image of it (%2).")
                        .arg(QLatin1String(info.title), QLatin1String(info.code)));
    }
}

void DiscPage::Identify()
{
    m_usable = false;
    const QString path = QDir::fromNativeSeparators(m_path->text().trimmed());
    if (path.isEmpty())
    {
        m_verdict->clear();
        emit completeChanged();
        return;
    }
    if (!QFileInfo(path).isFile())
    {
        m_verdict->setText(QStringLiteral("There's no file there."));
        emit completeChanged();
        return;
    }
    const DiscVerdict verdict = IdentifyDisc(path);
    if (verdict.supported && !m_wizard->LayoutUsed().HasProgram(verdict.game))
    {
        m_verdict->setText(QStringLiteral("This is %1, but this launcher doesn't have that game's program (%2 isn't in %3).")
                               .arg(QLatin1String(Info(verdict.game).title),
                                    QDir::toNativeSeparators(m_wizard->LayoutUsed().ProgramPath(verdict.game)),
                                    QDir::toNativeSeparators(m_wizard->LayoutUsed().gamesFolder)));
    }
    else if (verdict.supported)
    {
        m_verdict->setText(QStringLiteral("✓ This is %1").arg(verdict.text));
        m_usable = true;
        m_wizard->Choose(verdict.game);
    }
    else
    {
        m_verdict->setText(verdict.text);
    }
    emit completeChanged();
}

bool DiscPage::isComplete() const { return m_usable; }

bool DiscPage::validatePage()
{
    // The game checks the disc itself too, and remembers it (its disc_image.txt) and writes its keys' defaults: the English
    // patch's key caps are drawn from them
    const Game game = m_wizard->ChosenGame();
    const QString disc = QDir::fromNativeSeparators(m_path->text().trimmed());
    QString settingsFolder;
    QString error;
    if (!m_wizard->Programs().CheckDisc(game, disc, settingsFolder, error))
    {
        m_verdict->setText(QStringLiteral("The game refused this disc image: %1").arg(error));
        return false;
    }
    Installation& chosen = m_wizard->Chosen();
    const std::optional<Installation> before = m_wizard->StoreUsed().Installed(game);
    chosen.disc = disc;
    chosen.settingsFolder = settingsFolder;
    chosen.language = before ? before->language : Language::English;
    return true;
}

// --- the language -----------------------------------------------------------------------------------------------------

LanguagePage::LanguagePage(InstallWizard* wizard) : m_wizard(wizard)
{
    setTitle(QStringLiteral("Language"));
    auto* layout = new QVBoxLayout(this);
    m_english = new QRadioButton(QStringLiteral("English"), this);
    m_english->setObjectName(QStringLiteral("english"));
    layout->addWidget(m_english);
    auto* englishText = Paragraph(QStringLiteral("The game's text and pictures in English, with this port's fixes to the "
                                                 "game's data. A patch is made from your disc (about a minute) and again "
                                                 "when your keys change, so the button pictures show your keys."),
                                  this);
    englishText->setContentsMargins(24, 0, 0, 10);
    layout->addWidget(englishText);
    m_japanese = new QRadioButton(QStringLiteral("Japanese (日本語)"), this);
    m_japanese->setObjectName(QStringLiteral("japanese"));
    layout->addWidget(m_japanese);
    auto* japaneseText = Paragraph(QStringLiteral("The game exactly as it is on your disc, in Japanese. No patch is made. "
                                                  "The launcher and the PC menus (F10) stay in English."),
                                   this);
    japaneseText->setContentsMargins(24, 0, 0, 0);
    layout->addWidget(japaneseText);
    layout->addStretch(1);
}

void LanguagePage::initializePage()
{
    setSubTitle(QStringLiteral("Which language should %1 be in?").arg(QLatin1String(Info(m_wizard->ChosenGame()).title)));
    (m_wizard->Chosen().language == Language::Japanese ? m_japanese : m_english)->setChecked(true);
}

bool LanguagePage::validatePage()
{
    m_wizard->Chosen().language = m_japanese->isChecked() ? Language::Japanese : Language::English;
    return true;
}

// --- the install ------------------------------------------------------------------------------------------------------

InstallPage::InstallPage(InstallWizard* wizard)
    : m_wizard(wizard), m_starter(new GameStarter(wizard->LayoutUsed(), wizard->Programs(), this))
{
    setTitle(QStringLiteral("Installing"));
    auto* layout = new QVBoxLayout(this);
    m_step = Paragraph(QString(), this);
    layout->addWidget(m_step);
    m_bar = new QProgressBar(this);
    m_bar->setObjectName(QStringLiteral("installProgress"));
    m_bar->setRange(0, 100);
    layout->addWidget(m_bar);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    layout->addWidget(m_log, 1);

    connect(m_starter, &GameStarter::Progress, this, [this](double fraction, const QString& step) {
        m_bar->setValue(static_cast<int>(fraction * 100));
        m_step->setText(step + QStringLiteral("…"));
        Log(step);
    });
    connect(m_starter, &GameStarter::PatchReady, this, [this] {
        Log(QStringLiteral("Saved as %1").arg(QDir::toNativeSeparators(GameStarter::EnglishPatchPath(m_wizard->Chosen()))));
        Done();
    });
    connect(m_starter, &GameStarter::Failed, this, [this](const QString& message) {
        m_step->setText(QStringLiteral("It didn't work. Go Back to try again, or Cancel."));
        Log(message);
    });
}

void InstallPage::initializePage()
{
    m_done = false;
    m_log->clear();
    m_bar->setValue(0);
    const GameInfo& info = Info(m_wizard->ChosenGame());
    const Installation& chosen = m_wizard->Chosen();
    setSubTitle(QStringLiteral("%1 from %2").arg(QLatin1String(info.title), QDir::toNativeSeparators(chosen.disc)));
    Log(QStringLiteral("Disc image: %1 (%2)").arg(QDir::toNativeSeparators(chosen.disc), QLatin1String(info.code)));
    Log(QStringLiteral("Settings folder: %1").arg(QDir::toNativeSeparators(chosen.settingsFolder)));
    if (chosen.language == Language::English)
    {
        m_step->setText(QStringLiteral("Making the English patch from your disc image…"));
        m_starter->MakeEnglishPatch(m_wizard->ChosenGame(), chosen);
        return;
    }
    Log(QStringLiteral("Japanese: the game is played as it is on the disc; no patch is needed."));
    m_bar->setValue(100);
    Done();
}

void InstallPage::cleanupPage() { m_starter->Cancel(); }

bool InstallPage::isComplete() const { return m_done; }

void InstallPage::Done()
{
    m_wizard->StoreUsed().SetInstalled(m_wizard->ChosenGame(), m_wizard->Chosen());
    m_wizard->StoreUsed().SetLastGame(m_wizard->ChosenGame());
    m_step->setText(QStringLiteral("Done."));
    Log(QStringLiteral("%1 is set up.").arg(QLatin1String(Info(m_wizard->ChosenGame()).title)));
    m_done = true;
    emit completeChanged();
}

void InstallPage::Log(const QString& line) { m_log->appendPlainText(line); }

// --- the wizard -------------------------------------------------------------------------------------------------------

InstallWizard::InstallWizard(const Layout& layout, Store& store, const GamePrograms& programs, std::optional<Game> wanted,
                             QWidget* parent)
    : QWizard(parent), m_layout(layout), m_store(store), m_programs(programs), m_wanted(wanted)
{
    setWindowTitle(QStringLiteral("Biohazard Outbreak install wizard"));
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnLastPage);
    setOption(QWizard::NoCancelButtonOnLastPage);
    setPage(IntroPageId, new IntroPage(layout));
    setPage(DiscPageId, new DiscPage(this));
    setPage(LanguagePageId, new LanguagePage(this));
    setPage(InstallPageId, new InstallPage(this));
    setPage(FinishPageId, new FinishPage(this));
    resize(640, 480);
}
