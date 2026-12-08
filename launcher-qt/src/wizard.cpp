#include "wizard.h"

#include "cardimport.h"
#include "disc.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardPaths>
#include <QThread>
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

// The strip across the top of each page: a light wash with a red edge, drawn here (the wizard carries no picture of the game)
QPixmap Banner()
{
    QPixmap banner(800, 78);
    QPainter painter(&banner);
    QLinearGradient wash(0, 0, banner.width(), 0);
    wash.setColorAt(0, QColor(0xf3, 0xe4, 0xe1));
    wash.setColorAt(1, QColor(0xfb, 0xf8, 0xf7));
    painter.fillRect(banner.rect(), wash);
    painter.fillRect(0, banner.height() - 4, banner.width(), 4, QColor(0x9c, 0x1c, 0x1c));
    return banner;
}

class IntroPage : public QWizardPage
{
public:
    explicit IntroPage(const Layout& layout)
    {
        setTitle(QStringLiteral("Welcome to OpenOutbreak"));
        setSubTitle(QStringLiteral("This wizard finds your disc image and sets the game up in English or in Japanese."));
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
        setTitle(QStringLiteral("OpenOutbreak is ready"));
        auto* layout = new QVBoxLayout(this);
        m_text = Paragraph(QString(), this);
        layout->addWidget(m_text);
        layout->addStretch(1);
    }

    void initializePage() override
    {
        const GameInfo& info = Info(m_wizard->ChosenGame());
        const bool english = m_wizard->Chosen().language == Language::English;
        const QString saves = m_wizard->ImportResult().isEmpty() ? QString() : m_wizard->ImportResult() + QStringLiteral("\n\n");
        m_text->setText(QStringLiteral("%1 is set up in %2.\n\n%3Press Finish to open the launcher: choose the game on its "
                                       "Play page, change its settings on the other pages, and press Play.")
                            .arg(QLatin1String(info.title), english ? QStringLiteral("English") : QStringLiteral("Japanese"),
                                 saves));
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
    QString error;
    if (!m_wizard->UseDisc(QDir::fromNativeSeparators(m_path->text().trimmed()), error))
    {
        m_verdict->setText(QStringLiteral("The game refused this disc image: %1").arg(error));
        return false;
    }
    return true;
}

int DiscPage::nextId() const { return InstallWizard::LanguagePageId; }

// --- how to find the game ---------------------------------------------------------------------------------------------

MethodPage::MethodPage(InstallWizard* wizard)
{
    setTitle(QStringLiteral("Select installation method"));
    setSubTitle(QStringLiteral("How should the wizard find your game?"));
    auto* layout = new QVBoxLayout(this);
    const auto add = [&](const QString& name, const char* id, const QString& text) {
        auto* radio = new QRadioButton(name, this);
        radio->setObjectName(QLatin1String(id));
        layout->addWidget(radio);
        auto* label = Paragraph(text, this);
        label->setContentsMargins(24, 0, 0, 12);
        layout->addWidget(label);
        return radio;
    };
    m_find = add(QStringLiteral("Look for my disc images"), "methodFind",
                 QStringLiteral("Looks in your Downloads, Documents, Desktop and Movies folders for disc images of the "
                                "Japanese Biohazard Outbreak and File 2, and lets you pick one."));
    m_choose = add(QStringLiteral("Choose a disc image"), "methodChoose",
                   QStringLiteral("Pick the file yourself: an .iso, or a .cue with its .bin."));
    m_none = add(QStringLiteral("I don't have a disc image"), "methodNone",
                 QStringLiteral("Says what you need, and why OpenOutbreak can't supply it."));
    m_find->setChecked(true);
    layout->addStretch(1);
    (void)wizard;
}

int MethodPage::nextId() const
{
    return m_none->isChecked() ? InstallWizard::NoDiscPageId
           : m_choose->isChecked() ? InstallWizard::DiscPageId
                                   : InstallWizard::FoundPageId;
}

// --- the disc images found --------------------------------------------------------------------------------------------

FoundPage::FoundPage(InstallWizard* wizard) : m_wizard(wizard)
{
    setTitle(QStringLiteral("Select a disc image"));
    setSubTitle(QStringLiteral("Disc images of the supported Japanese releases found on this computer."));
    auto* layout = new QVBoxLayout(this);
    m_status = Paragraph(QString(), this);
    m_status->setObjectName(QStringLiteral("foundStatus"));
    layout->addWidget(m_status);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("foundDiscs"));
    layout->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* browse = new QPushButton(QStringLiteral("Choose another file…"), this);
    row->addWidget(browse);
    row->addStretch(1);
    layout->addLayout(row);

    connect(m_list, &QListWidget::currentRowChanged, this, [this] { emit completeChanged(); });
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString chosen = QFileDialog::getOpenFileName(this, QStringLiteral("Your disc image"),
                                                            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                            QStringLiteral("PS2 disc images (*.iso *.cue *.bin *.img);;Any file (*)"));
        if (chosen.isEmpty())
        {
            return;
        }
        const DiscVerdict verdict = IdentifyDisc(chosen);
        if (!verdict.supported)
        {
            m_status->setText(verdict.text);
            return;
        }
        Add(chosen, !m_wizard->LayoutUsed().HasProgram(verdict.game) ? false : true, int(verdict.game), verdict.text);
        m_list->setCurrentRow(m_list->count() - 1);
    });
}

FoundPage::~FoundPage()
{
    if (m_thread)
    {
        m_thread->requestInterruption();
        m_thread->wait(10000);
    }
}

void FoundPage::Add(const QString& path, bool supported, int game, const QString& text)
{
    // A file already in the list (found twice, or chosen by hand after it was found) is selected, not added again
    for (int i = 0; i < m_list->count(); i++)
    {
        if (m_list->item(i)->data(Qt::UserRole).toString() == path)
        {
            m_list->setCurrentRow(i);
            return;
        }
    }
    auto* item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(QDir::toNativeSeparators(path), text), m_list);
    item->setData(Qt::UserRole, path);
    item->setData(Qt::UserRole + 1, supported);
    item->setData(Qt::UserRole + 2, game);
    if (!supported)
    {
        item->setFlags(item->flags() & ~(Qt::ItemIsSelectable | Qt::ItemIsEnabled));
    }
    else if (m_list->currentRow() < 0)
    {
        m_list->setCurrentRow(m_list->count() - 1);
    }
}

void FoundPage::initializePage()
{
    m_list->clear();
    m_status->setText(QStringLiteral("Looking in your Downloads, Documents, Desktop and Movies folders…"));
    const int search = ++m_search;
    bool have[2] = {m_wizard->LayoutUsed().HasProgram(Game::File1), m_wizard->LayoutUsed().HasProgram(Game::File2)};
    if (m_thread)
    {
        m_thread->requestInterruption();
        m_thread->wait(10000);
        delete m_thread;
        m_thread = nullptr;
    }
    m_thread = QThread::create([this, search, have] {
        // (only what is a game of this launcher's: another kind of disc image is left out of the list)
        const QStringList files = FindDiscImages(UsualDiscFolders(), 3, 400LL * 1024 * 1024);
        for (const QString& path : files)
        {
            if (QThread::currentThread()->isInterruptionRequested())
            {
                return;
            }
            const DiscVerdict verdict = IdentifyDisc(path);
            if (!verdict.recognised)
            {
                continue;
            }
            const bool usable = verdict.supported && have[int(verdict.game)];
            QMetaObject::invokeMethod(this, [this, search, path, usable, verdict] {
                if (search == m_search)
                {
                    Add(path, usable, int(verdict.game),
                        usable ? QStringLiteral("✓ ") + verdict.text
                        : verdict.supported ? QStringLiteral("%1: this launcher doesn't have that game's program.").arg(verdict.text)
                                            : verdict.text);
                }
            }, Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(this, [this, search] {
            if (search == m_search)
            {
                m_status->setText(m_list->count() == 0 ? QStringLiteral("No disc image of the Japanese Biohazard Outbreak or "
                                                                         "File 2 was found. Go Back to choose a file, or use "
                                                                         "\"Choose another file\".")
                                                       : QStringLiteral("Choose the disc image to set up."));
            }
        }, Qt::QueuedConnection);
    });
    m_thread->start();
}

void FoundPage::cleanupPage()
{
    ++m_search;
    if (m_thread)
    {
        m_thread->requestInterruption();
    }
}

bool FoundPage::isComplete() const
{
    const QListWidgetItem* item = m_list->currentItem();
    return item && item->data(Qt::UserRole + 1).toBool();
}

bool FoundPage::validatePage()
{
    const QListWidgetItem* item = m_list->currentItem();
    if (!item)
    {
        return false;
    }
    m_wizard->Choose(Game(item->data(Qt::UserRole + 2).toInt()));
    QString error;
    if (!m_wizard->UseDisc(item->data(Qt::UserRole).toString(), error))
    {
        m_status->setText(QStringLiteral("The game refused this disc image: %1").arg(error));
        return false;
    }
    return true;
}

int FoundPage::nextId() const { return InstallWizard::LanguagePageId; }

// --- no disc image ----------------------------------------------------------------------------------------------------

NoDiscPage::NoDiscPage(InstallWizard*)
{
    setTitle(QStringLiteral("You need a disc image"));
    setSubTitle(QStringLiteral("OpenOutbreak plays your own copy of the game."));
    setFinalPage(true);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(Paragraph(
        QStringLiteral("The games aren't included, and neither is anything made from them. You need a disc image of the "
                       "Japanese Biohazard Outbreak (SLPM-65428) or File 2 (SLPM-65692, version 1.03), made from a disc "
                       "you own: an .iso file, or a .cue with its .bin."),
        this));
    layout->addWidget(Paragraph(
        QStringLiteral("A disc image is made by copying the disc with a drive and a program that reads PlayStation 2 discs. "
                       "OpenOutbreak can't make one or tell you where to download one."),
        this));
    layout->addWidget(Paragraph(QStringLiteral("When you have one, open OpenOutbreak again: this wizard starts again."), this));
    layout->addStretch(1);
}

// --- what to bring in -------------------------------------------------------------------------------------------------

ImportPage::ImportPage(InstallWizard* wizard) : m_wizard(wizard)
{
    setTitle(QStringLiteral("Import saves"));
    setSubTitle(QStringLiteral("Bring in the saves you already have, if you have any."));
    auto* layout = new QVBoxLayout(this);
    m_import = new QCheckBox(QStringLiteral("Bring in my saves from a PCSX2 memory card"), this);
    m_import->setObjectName(QStringLiteral("importCard"));
    layout->addWidget(m_import);
    auto* text = Paragraph(QStringLiteral("Choose the card's file: a PCSX2 memory card image (a .ps2 file of 8 MB). It is "
                                          "copied in as the game's card; a card the game already has is kept in its backups "
                                          "folder."),
                           this);
    text->setContentsMargins(24, 0, 0, 6);
    layout->addWidget(text);
    auto* row = new QHBoxLayout;
    m_path = new QLineEdit(this);
    m_path->setObjectName(QStringLiteral("cardPath"));
    m_path->setPlaceholderText(QStringLiteral("The memory card image (.ps2)"));
    m_path->setEnabled(false);
    auto* browse = new QPushButton(QStringLiteral("Browse…"), this);
    browse->setEnabled(false);
    row->addSpacing(24);
    row->addWidget(m_path, 1);
    row->addWidget(browse);
    layout->addLayout(row);
    m_problem = Paragraph(QString(), this);
    m_problem->setContentsMargins(24, 6, 0, 0);
    layout->addWidget(m_problem);
    layout->addStretch(1);

    connect(m_import, &QCheckBox::toggled, this, [this, browse](bool on) {
        m_path->setEnabled(on);
        browse->setEnabled(on);
        Check();
    });
    connect(m_path, &QLineEdit::textChanged, this, &ImportPage::Check);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString chosen = QFileDialog::getOpenFileName(this, QStringLiteral("A PCSX2 memory card"),
                                                            QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
                                                            QStringLiteral("PCSX2 memory cards (*.ps2);;Any file (*)"));
        if (!chosen.isEmpty())
        {
            m_path->setText(QDir::toNativeSeparators(chosen));
        }
    });
}

void ImportPage::Check()
{
    m_problem->clear();
    if (m_import->isChecked() && !m_path->text().trimmed().isEmpty())
    {
        m_problem->setText(CardImageProblem(QDir::fromNativeSeparators(m_path->text().trimmed())));
    }
    emit completeChanged();
}

bool ImportPage::isComplete() const
{
    if (!m_import->isChecked())
    {
        return true;
    }
    const QString path = QDir::fromNativeSeparators(m_path->text().trimmed());
    return !path.isEmpty() && CardImageProblem(path).isEmpty();
}

bool ImportPage::validatePage()
{
    m_wizard->CardToImport() = m_import->isChecked() ? QDir::fromNativeSeparators(m_path->text().trimmed()) : QString();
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
                                                  "The launcher and the PC settings stay in English."),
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
    if (!m_wizard->CardToImport().isEmpty())
    {
        QString problem;
        if (ImportCard(m_wizard->CardToImport(), m_wizard->Chosen().settingsFolder, problem))
        {
            m_wizard->ImportResult() = QStringLiteral("Your saves were brought in from %1.")
                                           .arg(QDir::toNativeSeparators(m_wizard->CardToImport()));
        }
        else
        {
            m_wizard->ImportResult() = QStringLiteral("Your saves could not be brought in: %1 You can try again from the "
                                                      "launcher's Advanced page.")
                                           .arg(problem);
        }
        Log(m_wizard->ImportResult());
    }
    {
        // The language is the game's own setting now (the Language tab): put in as chosen
        GameMenu menu(m_wizard->Programs(), m_wizard->ChosenGame());
        QString problem;
        if (menu.Load(problem) && !menu.Set(QStringLiteral("Language"), QStringLiteral("Language"),
                                            m_wizard->Chosen().language == Language::Japanese ? 1 : 0, problem))
        {
            Log(QStringLiteral("The game's Language setting was not set: %1").arg(problem));
        }
    }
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
    setWindowTitle(QStringLiteral("OpenOutbreak install wizard"));
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnLastPage);
    setOption(QWizard::NoCancelButtonOnLastPage);
    setPixmap(QWizard::BannerPixmap, Banner());
    setPage(IntroPageId, new IntroPage(layout));
    setPage(MethodPageId, new MethodPage(this));
    setPage(FoundPageId, new FoundPage(this));
    setPage(DiscPageId, new DiscPage(this));
    setPage(NoDiscPageId, new NoDiscPage(this));
    setPage(LanguagePageId, new LanguagePage(this));
    setPage(ImportPageId, new ImportPage(this));
    setPage(InstallPageId, new InstallPage(this));
    setPage(FinishPageId, new FinishPage(this));
    resize(680, 500);
}

bool InstallWizard::UseDisc(const QString& path, QString& error)
{
    // The game checks the disc itself too, and remembers it (its disc_image.txt) and writes its keys' defaults: the English
    // patch's key caps are drawn from them
    QString settingsFolder;
    if (!m_programs.CheckDisc(m_game, path, settingsFolder, error))
    {
        return false;
    }
    const std::optional<Installation> before = m_store.Installed(m_game);
    m_installation.disc = path;
    m_installation.settingsFolder = settingsFolder;
    m_installation.language = before ? before->language : Language::English;
    return true;
}
