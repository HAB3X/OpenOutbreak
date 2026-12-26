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

#include <algorithm>

namespace
{
// What each row of the found disc images holds
constexpr int PathRole = Qt::UserRole;
constexpr int GameRole = Qt::UserRole + 1;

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
        setSubTitle(QStringLiteral("This wizard finds your disc images and sets up File 1, File 2 or both."));
        auto* layoutBox = new QVBoxLayout(this);
        layoutBox->addWidget(Paragraph(
            QStringLiteral("This launcher plays %1: the Japanese PlayStation 2 releases, recompiled to run natively on "
                           "this computer.")
                .arg(GamesInLauncher(layout)),
            this));
        layoutBox->addWidget(Paragraph(
            QStringLiteral("You need a disc image of the Japanese release of each game you want to play: an .iso, or a .cue "
                           "with its .bin. File 2 must be version 1.03. American, European and fan-translated images "
                           "can't be used: the English comes from a patch this wizard makes from your own disc, which "
                           "takes about a minute for each game."),
            this));
        layoutBox->addWidget(Paragraph(
            QStringLiteral("No game data comes with this launcher. If you set up only one game now, you can add the other "
                           "later: run this wizard again from the launcher."),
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
        const bool english = m_wizard->Chosen().first().language == Language::English; // (one language for all of them)
        const QString saves = m_wizard->ImportResult().isEmpty() ? QString() : m_wizard->ImportResult() + QStringLiteral("\n\n");
        m_text->setText(QStringLiteral("%1 %2 set up in %3.\n\n%4Press Finish to open the launcher: choose the game on its "
                                       "Play page and press Play.")
                            .arg(m_wizard->ChosenTitles(),
                                 m_wizard->Chosen().size() > 1 ? QStringLiteral("are") : QStringLiteral("is"),
                                 english ? QStringLiteral("English") : QStringLiteral("Japanese"),
                                 saves));
    }

private:
    InstallWizard* m_wizard;
    QLabel* m_text;
};
}

// --- the discs --------------------------------------------------------------------------------------------------------

DiscPage::DiscPage(InstallWizard* wizard) : m_wizard(wizard)
{
    setTitle(QStringLiteral("Your disc images"));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(Paragraph(QStringLiteral("Choose the disc image of each game you want to play: one or both. Leave a box "
                                               "empty to skip that game; you can add it later."),
                                this));
    for (const GameInfo& info : AllGames())
    {
        if (wizard->LayoutUsed().HasProgram(info.game))
        {
            AddBox(layout, info.game);
        }
    }
    m_problem = Paragraph(QString(), this);
    layout->addWidget(m_problem);
    layout->addStretch(1);
}

void DiscPage::AddBox(QVBoxLayout* layout, Game game)
{
    const GameInfo& info = Info(game);
    const QString id = QLatin1String(info.id);
    layout->addSpacing(8);
    layout->addWidget(new QLabel(QStringLiteral("<b>%1</b> (%2, version %3)")
                                     .arg(QLatin1String(info.title), QLatin1String(info.code), QLatin1String(info.discVersion)),
                                 this));
    auto* row = new QHBoxLayout;
    Box box;
    box.path = new QLineEdit(this);
    box.path->setObjectName(QStringLiteral("discPath-") + id);
    box.path->setPlaceholderText(QStringLiteral("The disc image (.iso, .cue or .bin)"));
    auto* browse = new QPushButton(QStringLiteral("Browse…"), this);
    row->addWidget(box.path, 1);
    row->addWidget(browse);
    layout->addLayout(row);
    box.verdict = Paragraph(QString(), this);
    box.verdict->setObjectName(QStringLiteral("discVerdict-") + id);
    layout->addWidget(box.verdict);
    m_boxes.insert(game, box);

    connect(box.path, &QLineEdit::textChanged, this, [this, game] { Identify(game); });
    connect(browse, &QPushButton::clicked, this, [this, path = box.path] {
        const QString start = path->text().isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
                                                     : QFileInfo(path->text()).path();
        const QString chosen = QFileDialog::getOpenFileName(this, QStringLiteral("Your disc image"), start,
                                                            QStringLiteral("PS2 disc images (*.iso *.cue *.bin *.img);;"
                                                                           "Any file (*)"));
        if (!chosen.isEmpty())
        {
            path->setText(QDir::toNativeSeparators(chosen));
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

void DiscPage::Identify(Game game)
{
    Box& box = m_boxes[game];
    box.usable = false;
    m_problem->clear();
    const QString path = QDir::fromNativeSeparators(box.path->text().trimmed());
    if (path.isEmpty())
    {
        box.verdict->clear();
    }
    else if (!QFileInfo(path).isFile())
    {
        box.verdict->setText(QStringLiteral("There's no file there."));
    }
    else if (const DiscVerdict verdict = IdentifyDisc(path); !verdict.supported)
    {
        box.verdict->setText(verdict.text);
    }
    else if (verdict.game != game)
    {
        box.verdict->setText(QStringLiteral("This is %1 It doesn't go in this box.").arg(verdict.text));
    }
    else
    {
        box.verdict->setText(QStringLiteral("✓ This is %1").arg(verdict.text));
        box.usable = true;
    }
    emit completeChanged();
}

// At least one game's disc, and nothing in a box that can't be used
bool DiscPage::isComplete() const
{
    bool any = false;
    for (const Box& box : m_boxes)
    {
        if (!box.usable && !box.path->text().trimmed().isEmpty())
        {
            return false;
        }
        any = any || box.usable;
    }
    return any;
}

bool DiscPage::validatePage()
{
    QMap<Game, QString> discs;
    for (auto box = m_boxes.cbegin(); box != m_boxes.cend(); ++box)
    {
        if (box->usable)
        {
            discs.insert(box.key(), QDir::fromNativeSeparators(box->path->text().trimmed()));
        }
    }
    QString error;
    const bool taken = m_wizard->UseDiscs(discs, error);
    m_problem->setText(error);
    return taken;
}

int DiscPage::nextId() const { return InstallWizard::LanguagePageId; }

// --- how to find the games --------------------------------------------------------------------------------------------

MethodPage::MethodPage(InstallWizard* wizard)
{
    setTitle(QStringLiteral("Select installation method"));
    setSubTitle(QStringLiteral("How should the wizard find your games?"));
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
                                "Japanese Biohazard Outbreak and File 2, and lets you tick one or both."));
    m_choose = add(QStringLiteral("Choose my disc images"), "methodChoose",
                   QStringLiteral("Pick the file of each game yourself: an .iso, or a .cue with its .bin."));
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
    setTitle(QStringLiteral("Select your disc images"));
    setSubTitle(QStringLiteral("Tick the games to set up: File 1, File 2 or both."));
    auto* layout = new QVBoxLayout(this);
    m_status = Paragraph(QString(), this);
    m_status->setObjectName(QStringLiteral("foundStatus"));
    layout->addWidget(m_status);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("foundDiscs"));
    // (the ticks say what is chosen: a highlighted row as well would look like a second answer)
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setWordWrap(true);
    layout->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* browse = new QPushButton(QStringLiteral("Choose another file…"), this);
    row->addWidget(browse);
    row->addStretch(1);
    layout->addLayout(row);

    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        KeepOneTickPerGame(item);
        emit completeChanged();
    });
    // A click anywhere on a row ticks it, not only one on its small box (which Qt has changed already by the time of the click)
    connect(m_list, &QListWidget::itemPressed, this, [this](QListWidgetItem* item) { m_pressed = item->checkState(); });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        if (item->flags() & Qt::ItemIsEnabled && item->checkState() == m_pressed)
        {
            item->setCheckState(m_pressed == Qt::Checked ? Qt::Unchecked : Qt::Checked);
        }
        m_pressed = item->checkState(); // (the second click of a double click comes with no press of its own)
    });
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
        const bool usable = m_wizard->LayoutUsed().HasProgram(verdict.game);
        Add(chosen, usable, verdict.game, verdict.text);
        if (usable)
        {
            Find(chosen)->setCheckState(Qt::Checked);
        }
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

QListWidgetItem* FoundPage::Find(const QString& path) const
{
    for (int i = 0; i < m_list->count(); i++)
    {
        if (m_list->item(i)->data(PathRole).toString() == path)
        {
            return m_list->item(i);
        }
    }
    return nullptr;
}

void FoundPage::Add(const QString& path, bool usable, Game game, const QString& text)
{
    // A file already in the list (found twice, or chosen by hand after it was found) isn't added again
    if (Find(path))
    {
        return;
    }
    bool firstOfGame = true;
    for (int i = 0; i < m_list->count(); i++)
    {
        const QListWidgetItem* other = m_list->item(i);
        firstOfGame = firstOfGame && !(other->flags() & Qt::ItemIsEnabled && Game(other->data(GameRole).toInt()) == game);
    }
    auto* item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(QDir::toNativeSeparators(path), text));
    item->setData(PathRole, path);
    item->setData(GameRole, static_cast<int>(game));
    if (!usable)
    {
        item->setFlags(Qt::NoItemFlags);
        m_list->addItem(item);
        return;
    }
    // Ticked already: the game the launcher asked to add, or, when it asked for none, each game not set up yet
    const std::optional<Game> wanted = m_wizard->Wanted();
    const bool expected = wanted ? *wanted == game : !m_wizard->StoreUsed().Installed(game).has_value();
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    item->setCheckState(firstOfGame && expected ? Qt::Checked : Qt::Unchecked);
    m_list->addItem(item);
    emit completeChanged();
}

QMap<Game, QString> FoundPage::Ticked() const
{
    QMap<Game, QString> discs;
    for (int i = 0; i < m_list->count(); i++)
    {
        const QListWidgetItem* item = m_list->item(i);
        if (item->flags() & Qt::ItemIsEnabled && item->checkState() == Qt::Checked)
        {
            discs.insert(Game(item->data(GameRole).toInt()), item->data(PathRole).toString());
        }
    }
    return discs;
}

// Two images of one game can't both be set up: the one ticked last is the one meant
void FoundPage::KeepOneTickPerGame(const QListWidgetItem* ticked)
{
    if (ticked->checkState() != Qt::Checked)
    {
        return;
    }
    for (int i = 0; i < m_list->count(); i++)
    {
        QListWidgetItem* other = m_list->item(i);
        if (other != ticked && other->flags() & Qt::ItemIsEnabled && other->data(GameRole) == ticked->data(GameRole))
        {
            other->setCheckState(Qt::Unchecked);
        }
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
                    Add(path, usable, verdict.game,
                        usable ? QStringLiteral("✓ ") + verdict.text
                        : verdict.supported ? QStringLiteral("%1 This launcher doesn't have that game's program.").arg(verdict.text)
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
                                                       : m_wizard->StoreUsed().AnyInstalled() && !m_wizard->Wanted()
                                                           ? QStringLiteral("Tick the disc image of each game to set up. A game "
                                                                            "you have already set up isn't ticked for you.")
                                                           : QStringLiteral("Tick the disc image of each game to set up."));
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

bool FoundPage::isComplete() const { return !Ticked().isEmpty(); }

bool FoundPage::validatePage()
{
    QString error;
    if (!m_wizard->UseDiscs(Ticked(), error))
    {
        m_status->setText(error);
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
    m_about = Paragraph(QString(), this);
    m_about->setContentsMargins(24, 0, 0, 6);
    layout->addWidget(m_about);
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

void ImportPage::initializePage()
{
    // (PCSX2 keeps every game's saves on the same card unless told otherwise, so one card is the usual case for both)
    m_about->setText(QStringLiteral("Choose the card's file: a PCSX2 memory card image (a .ps2 file of 8 MB). ") +
                     (m_wizard->Chosen().size() > 1
                          ? QStringLiteral("It is copied in as the card of both games. If each game's saves are on a card of "
                                           "their own, leave this off and bring them in from the launcher's Advanced page. ")
                          : QStringLiteral("It is copied in as the game's card. ")) +
                     QStringLiteral("A card a game already has is kept in its backups folder."));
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
                                                 "game's data. A patch is made from each disc (about a minute) and again "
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
    const QMap<Game, Installation>& chosen = m_wizard->Chosen();
    setSubTitle(chosen.size() > 1 ? QStringLiteral("Which language should both games be in? To give each its own, set them up "
                                                   "one at a time.")
                                  : QStringLiteral("Which language should %1 be in?").arg(m_wizard->ChosenTitles()));
    const bool japanese = std::all_of(chosen.cbegin(), chosen.cend(),
                                      [](const Installation& i) { return i.language == Language::Japanese; });
    (japanese ? m_japanese : m_english)->setChecked(true);
}

bool LanguagePage::validatePage()
{
    for (Installation& installation : m_wizard->Chosen())
    {
        installation.language = m_japanese->isChecked() ? Language::Japanese : Language::English;
    }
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
        ShowProgress(fraction, step);
        Log(step);
    });
    connect(m_starter, &GameStarter::PatchReady, this, [this] {
        Log(QStringLiteral("Saved as %1")
                .arg(QDir::toNativeSeparators(GameStarter::EnglishPatchPath(m_wizard->Chosen()[Installing()]))));
        GameDone();
    });
    connect(m_starter, &GameStarter::Failed, this, [this](const QString& message) {
        m_step->setText(QStringLiteral("Setting up %1 didn't work. Go Back to try again, or Cancel.")
                            .arg(QLatin1String(Info(Installing()).title)));
        Log(message);
    });
}

void InstallPage::initializePage()
{
    m_done = false;
    m_log->clear();
    m_bar->setValue(0);
    m_wizard->ImportResult().clear();
    m_games = m_wizard->Chosen().keys();
    m_current = 0;
    setSubTitle(m_wizard->ChosenTitles());
    InstallNext();
}

void InstallPage::InstallNext()
{
    if (m_current == m_games.size())
    {
        // The launcher opens on the game it was asked to add, or on the first of those set up
        const std::optional<Game> wanted = m_wizard->Wanted();
        m_wizard->StoreUsed().SetLastGame(wanted && m_games.contains(*wanted) ? *wanted : m_games.first());
        m_bar->setValue(100);
        m_step->setText(QStringLiteral("Done."));
        m_done = true;
        emit completeChanged();
        return;
    }
    const GameInfo& info = Info(Installing());
    const Installation& chosen = m_wizard->Chosen()[Installing()];
    Log(QStringLiteral("%1 (%2)").arg(QLatin1String(info.title), QLatin1String(info.code)));
    Log(QStringLiteral("Disc image: %1").arg(QDir::toNativeSeparators(chosen.disc)));
    Log(QStringLiteral("Settings folder: %1").arg(QDir::toNativeSeparators(chosen.settingsFolder)));
    if (chosen.language == Language::English)
    {
        ShowProgress(0, QStringLiteral("Making the English patch from your disc image"));
        m_starter->MakeEnglishPatch(Installing(), chosen);
        return;
    }
    Log(QStringLiteral("Japanese: the game is played as it is on the disc; no patch is needed."));
    GameDone();
}

// The bar fills once over all the games: each has an equal part of it
void InstallPage::ShowProgress(double fraction, const QString& step)
{
    m_bar->setValue(static_cast<int>((static_cast<double>(m_current) + fraction) * 100 / static_cast<double>(m_games.size())));
    const QString which = m_games.size() > 1 ? QStringLiteral("%1 (%2 of %3): ")
                                                   .arg(QLatin1String(Info(Installing()).shortName))
                                                   .arg(m_current + 1)
                                                   .arg(m_games.size())
                                             : QString();
    m_step->setText(which + step + QStringLiteral("…"));
}

void InstallPage::cleanupPage() { m_starter->Cancel(); }

bool InstallPage::isComplete() const { return m_done; }

void InstallPage::GameDone()
{
    const Game game = Installing();
    const QString title = QLatin1String(Info(game).title);
    const Installation& chosen = m_wizard->Chosen()[game];
    m_wizard->StoreUsed().SetInstalled(game, chosen);
    if (!m_wizard->CardToImport().isEmpty())
    {
        QString problem;
        const QString result =
            ImportCard(m_wizard->CardToImport(), chosen.settingsFolder, problem)
                ? QStringLiteral("%1: your saves were brought in from %2.")
                      .arg(title, QDir::toNativeSeparators(m_wizard->CardToImport()))
                : QStringLiteral("%1: your saves could not be brought in: %2 You can try again from the launcher's Advanced "
                                 "page.")
                      .arg(title, problem);
        Log(result);
        m_wizard->ImportResult() += (m_wizard->ImportResult().isEmpty() ? QString() : QStringLiteral("\n")) + result;
    }
    {
        // The language is the game's own setting now (the Language tab): put in as chosen
        GameMenu menu(m_wizard->Programs(), game);
        QString problem;
        if (menu.Load(problem) && !menu.Set(QStringLiteral("Language"), QStringLiteral("Language"),
                                            chosen.language == Language::Japanese ? 1 : 0, problem))
        {
            Log(QStringLiteral("The game's Language setting was not set: %1").arg(problem));
        }
    }
    Log(QStringLiteral("%1 is set up.\n").arg(title));
    m_current++;
    InstallNext();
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

QString InstallWizard::ChosenTitles() const
{
    QStringList titles;
    for (const Game game : m_chosen.keys())
    {
        titles << QLatin1String(Info(game).title);
    }
    return titles.join(QStringLiteral(" and "));
}

bool InstallWizard::UseDiscs(const QMap<Game, QString>& discs, QString& error)
{
    m_chosen.clear();
    QMap<Game, Installation> chosen;
    for (auto disc = discs.cbegin(); disc != discs.cend(); ++disc)
    {
        // The game checks the disc itself too, and remembers it (its disc_image.txt) and writes its keys' defaults: the
        // English patch's key caps are drawn from them
        Installation installation;
        QString problem;
        if (!m_programs.CheckDisc(disc.key(), disc.value(), installation.settingsFolder, problem))
        {
            error = QStringLiteral("%1 refused its disc image: %2").arg(QLatin1String(Info(disc.key()).title), problem);
            return false;
        }
        const std::optional<Installation> before = m_store.Installed(disc.key());
        installation.disc = disc.value();
        installation.language = before ? before->language : Language::English;
        chosen.insert(disc.key(), installation);
    }
    m_chosen = chosen;
    return true;
}
