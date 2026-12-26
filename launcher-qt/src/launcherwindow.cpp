#include "launcherwindow.h"

#include "cardimport.h"
#include "wizard.h"

#include <QApplication>
#include <memory>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRadioButton>
#include <QStackedWidget>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
QLabel* Paragraph(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setWordWrap(true);
    return label;
}

QLabel* Title(const QString& text, QWidget* parent, double scale)
{
    auto* label = new QLabel(text, parent);
    QFont font = label->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * scale);
    label->setFont(font);
    return label;
}

QString LanguageName(Language language)
{
    return language == Language::English ? QStringLiteral("English") : QStringLiteral("Japanese");
}


void OpenFolder(const QString& folder)
{
    QDir().mkpath(folder);
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}
}

LauncherWindow::LauncherWindow(const Layout& layout, Store& store, const GamePrograms& programs, QWidget* parent)
    : QMainWindow(parent), m_layout(layout), m_store(store), m_programs(programs),
      m_starter(new GameStarter(layout, programs, this))
{
    setWindowTitle(QStringLiteral("OpenOutbreak"));
    auto* central = new QWidget(this);
    auto* layoutBox = new QVBoxLayout(central);

    // A newer release, when CheckForUpdates finds one: hidden until then
    m_updateBanner = new QFrame(central);
    m_updateBanner->setObjectName(QStringLiteral("updateBanner"));
    m_updateBanner->setFrameShape(QFrame::StyledPanel);
    auto* bannerBox = new QHBoxLayout(m_updateBanner);
    m_updateText = new QLabel(m_updateBanner);
    m_updateText->setObjectName(QStringLiteral("updateText"));
    m_updateText->setWordWrap(true);
    m_updateText->setTextFormat(Qt::RichText);
    bannerBox->addWidget(m_updateText, 1);
    auto* download = new QPushButton(QStringLiteral("Open the download page"), m_updateBanner);
    auto* later = new QPushButton(QStringLiteral("Not now"), m_updateBanner);
    auto* skip = new QPushButton(QStringLiteral("Skip this version"), m_updateBanner);
    bannerBox->addWidget(download);
    bannerBox->addWidget(later);
    bannerBox->addWidget(skip);
    connect(download, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl(m_update.url)); });
    connect(later, &QPushButton::clicked, m_updateBanner, &QWidget::hide);
    connect(skip, &QPushButton::clicked, this, [this] {
        m_store.SetSkippedVersion(m_update.version);
        m_updateBanner->hide();
    });
    m_updateBanner->hide();
    layoutBox->addWidget(m_updateBanner);

    // The pages as icons across the top, as OpenMW's launcher has them
    m_pageList = new QListWidget(central);
    m_pageList->setObjectName(QStringLiteral("pages"));
    m_pageList->setViewMode(QListView::IconMode);
    m_pageList->setFlow(QListView::LeftToRight);
    m_pageList->setMovement(QListView::Static);
    m_pageList->setWrapping(false);
    m_pageList->setIconSize(QSize(32, 32));
    m_pageList->setGridSize(QSize(96, 64));
    m_pageList->setFixedHeight(76);
    m_pageList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layoutBox->addWidget(m_pageList);

    m_pages = new QStackedWidget(central);
    layoutBox->addWidget(m_pages, 1);

    QStyle* look = style();
    AddPage(QStringLiteral("Play"), look->standardIcon(QStyle::SP_MediaPlay), MakePlayPage());
    AddPage(QStringLiteral("Content"), look->standardIcon(QStyle::SP_DirIcon), MakeContentPage());
    AddPage(QStringLiteral("Online"), look->standardIcon(QStyle::SP_DriveNetIcon), MakeOnlinePage());
    AddPage(QStringLiteral("Advanced"), look->standardIcon(QStyle::SP_FileDialogDetailedView), MakeAdvancedPage());
    connect(m_pageList, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pages->setCurrentIndex(row);
        ShowAdvanced();
    });

    // The bottom: what Play starts, and Play
    auto* bottom = new QHBoxLayout;
    m_status = new QLabel(central);
    m_status->setObjectName(QStringLiteral("status"));
    bottom->addWidget(m_status, 1);
    m_play = new QPushButton(QStringLiteral("Play"), central);
    m_play->setObjectName(QStringLiteral("play"));
    QFont big = m_play->font();
    big.setBold(true);
    big.setPointSizeF(big.pointSizeF() * 1.4);
    m_play->setFont(big);
    m_play->setMinimumSize(150, 44);
    m_play->setDefault(true);
    bottom->addWidget(m_play);
    layoutBox->addLayout(bottom);
    connect(m_play, &QPushButton::clicked, this, &LauncherWindow::Play);

    setCentralWidget(central);
    resize(900, 680);

    connect(m_starter, &GameStarter::Progress, this, [this](double, const QString& step) { m_status->setText(step + "…"); });
    connect(m_starter, &GameStarter::Failed, this, [this](const QString& message) {
        SetBusy(false, QString());
        if (m_quitWhenGameEnds)
        {
            qApp->quit(); // (the window was closed while the patch was being made)
            return;
        }
        ShowProblem(message);
    });
    connect(m_starter, &GameStarter::Warning, this,
            [this](const QString& message) { QMessageBox::warning(this, windowTitle(), message); });
    connect(m_starter, &GameStarter::GameStarted, this, [this] {
        SetBusy(true, QStringLiteral("%1 is running.").arg(QLatin1String(Info(m_game).title)));
    });
    connect(m_starter, &GameStarter::GameFinished, this, [this](int exitCode) {
        SetBusy(false, exitCode == 0 ? QStringLiteral("%1 has closed.").arg(QLatin1String(Info(m_game).title))
                                     : QStringLiteral("%1 stopped (exit status %2): its log is in the Advanced page's "
                                                      "logs folder.")
                                           .arg(QLatin1String(Info(m_game).title))
                                           .arg(exitCode));
        if (m_quitWhenGameEnds)
        {
            qApp->quit();
        }
    });

    m_pageList->setCurrentRow(0);
    Refresh();
}

LauncherWindow::~LauncherWindow() = default;

void LauncherWindow::AddPage(const QString& name, const QIcon& icon, QWidget* page)
{
    auto* item = new QListWidgetItem(icon, name, m_pageList);
    item->setTextAlignment(Qt::AlignHCenter);
    page->setObjectName(name);
    m_pages->addWidget(page);
}

void LauncherWindow::ShowPage(const QString& name)
{
    for (int i = 0; i < m_pages->count(); i++)
    {
        if (m_pages->widget(i)->objectName() == name)
        {
            m_pageList->setCurrentRow(i);
        }
    }
}

// --- the pages --------------------------------------------------------------------------------------------------------

QWidget* LauncherWindow::MakePlayPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(Title(QStringLiteral("OpenOutbreak"), page, 2.0));
    layout->addWidget(Paragraph(QStringLiteral("Choose the game to play. The other pages show its settings."), page));
    auto* cards = new QHBoxLayout;
    m_choice = new QButtonGroup(page);
    for (const GameInfo& info : AllGames())
    {
        auto* box = new QGroupBox(page);
        auto* boxLayout = new QVBoxLayout(box);
        auto* choose = new QRadioButton(QLatin1String(info.title), box);
        choose->setObjectName(QLatin1String(info.id));
        QFont font = choose->font();
        font.setBold(true);
        font.setPointSizeF(font.pointSizeF() * 1.3);
        choose->setFont(font);
        m_choice->addButton(choose, static_cast<int>(info.game));
        boxLayout->addWidget(choose);
        boxLayout->addWidget(new QLabel(QStringLiteral("%1 · %2").arg(QLatin1String(info.shortName), QLatin1String(info.code)), box));
        GameCard& card = m_cards[static_cast<int>(info.game)];
        card.status = Paragraph(QString(), box);
        boxLayout->addWidget(card.status);
        card.add = new QPushButton(QStringLiteral("Add this game…"), box);
        card.add->setObjectName(QStringLiteral("add-") + QLatin1String(info.id));
        boxLayout->addWidget(card.add, 0, Qt::AlignLeft);
        boxLayout->addStretch(1);
        cards->addWidget(box);
        connect(card.add, &QPushButton::clicked, this, [this, game = info.game] { RunWizard(game); });
    }
    connect(m_choice, &QButtonGroup::idClicked, this, [this](int id) { Select(static_cast<Game>(id)); });
    layout->addLayout(cards);
    layout->addStretch(1);
    return page;
}

QWidget* LauncherWindow::MakeOnlinePage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(Title(QStringLiteral("Network Play on obsrv.org"), page, 1.3));
    auto* about = Paragraph(
        QStringLiteral("Both games play online on <a href=\"https://obsrv.org\">obsrv.org</a>'s revived servers. You need "
                       "an obsrv.org forum account: sign up on its website first.<br><br>In the game, choose NETWORK "
                       "PLAY, then log in on obsrv's page with your forum ID and password, typed on your keyboard into "
                       "the game's own login page. The launcher doesn't keep your account."),
        page);
    about->setTextFormat(Qt::RichText);
    about->setOpenExternalLinks(true);
    layout->addWidget(about);
    auto* form = new QFormLayout;
    m_dns = new QLineEdit(page);
    m_dns->setObjectName(QStringLiteral("dns"));
    m_dns->setPlaceholderText(QStringLiteral("obsrv.org's own (208.72.237.31)"));
    m_dns->setToolTip(QStringLiteral("The DNS server the game asks for its servers' addresses (--dns). Leave it empty "
                                     "for obsrv.org's, unless obsrv.org announces another."));
    form->addRow(QStringLiteral("DNS server"), m_dns);
    layout->addLayout(form);
    connect(m_dns, &QLineEdit::editingFinished, this, [this] { m_store.SetDns(m_dns->text()); });
    layout->addStretch(1);
    return page;
}

void LauncherWindow::CheckForUpdates()
{
    if (m_checker || UnderRecompLauncher() || !m_store.CheckForUpdates())
    {
        return;
    }
    m_checker = new UpdateChecker(QStringLiteral("HAB3X/OpenOutbreak"), QStringLiteral(BH_LAUNCHER_VERSION),
                                  m_store.UpdateTestBuilds(), this);
    connect(m_checker, &UpdateChecker::Found, this, [this](const ReleaseInfo& release) {
        if (release.version != m_store.SkippedVersion())
        {
            ShowUpdate(release);
        }
    });
    m_checker->Start();
}

void LauncherWindow::ShowUpdate(const ReleaseInfo& release)
{
    m_update = release;
    // The notes as the project wrote them, the first lines only, as plain text
    QString notes = release.notes.left(600).toHtmlEscaped();
    notes.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    const QString what = release.name.isEmpty() ? release.version : release.name;
    m_updateText->setText(QStringLiteral("<b>%1 is out</b> (you have %2).%3")
                              .arg(what.toHtmlEscaped(), QStringLiteral(BH_LAUNCHER_VERSION),
                                   notes.isEmpty() ? QString() : QStringLiteral("<br>") + notes));
    m_updateBanner->show();
}

QWidget* LauncherWindow::MakeContentPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(Title(QStringLiteral("Content"), page, 1.3));
    layout->addWidget(Paragraph(QStringLiteral("Extra content is chosen here, before the game starts: the game's own settings do "
                                               "not show it. A change applies the next time you press Play."),
                                page));
    auto* box = new QWidget(page);
    m_contentBox = new QVBoxLayout(box);
    m_contentBox->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(box);
    layout->addStretch(1);
    return page;
}

// The content packs the game found, each a tick box: read from the game's settings and set through them, so the game and the
// launcher agree
void LauncherWindow::ShowContent()
{
    while (QLayoutItem* item = m_contentBox->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    auto* parent = m_contentBox->parentWidget();
    const std::optional<Installation> installed = m_store.Installed(m_game);
    if (!installed || !m_layout.HasProgram(m_game))
    {
        m_contentBox->addWidget(Paragraph(QStringLiteral("Set the game up on the Play page first."), parent));
        return;
    }
    auto menu = std::make_shared<GameMenu>(m_programs, m_game);
    QString problem;
    if (!menu->Load(problem))
    {
        m_contentBox->addWidget(Paragraph(problem, parent));
        return;
    }
    const QString pageTitle = QStringLiteral("Gameplay"); // (the game's tab, by its name in the runtime's menus.cpp)
    const MenuPage* settings = menu->Page(pageTitle);
    bool inPacks = false, any = false;
    for (const MenuRow& row : settings != nullptr ? settings->rows : QList<MenuRow>())
    {
        if (row.kind == QLatin1String("heading"))
        {
            inPacks = row.label == QLatin1String("Content packs");
            continue;
        }
        // (RE4 content is held back from this release, so it isn't offered: the name is src/packs.cpp's Label)
        if (!inPacks || row.kind != QLatin1String("choice") || row.label == QLatin1String("RE4 content"))
        {
            continue;
        }
        any = true;
        auto* tick = new QCheckBox(row.label, parent);
        tick->setChecked(row.value == 1);
        m_contentBox->addWidget(tick);
        auto* note = Paragraph(row.description, parent);
        note->setContentsMargins(24, 0, 0, 8);
        m_contentBox->addWidget(note);
        connect(tick, &QCheckBox::toggled, this, [this, menu, pageTitle, label = row.label](bool on) {
            QString error;
            if (!menu->Set(pageTitle, label, on ? 1 : 0, error))
            {
                ShowProblem(error);
            }
        });
    }
    if (!any)
    {
        m_contentBox->addWidget(Paragraph(QStringLiteral("No content packs are installed."), parent));
    }
}

QWidget* LauncherWindow::MakeAdvancedPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    m_advanced = Paragraph(QString(), page);
    m_advanced->setObjectName(QStringLiteral("advancedText"));
    m_advanced->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_advanced);
    auto* buttons = new QHBoxLayout;
    auto* settings = new QPushButton(QStringLiteral("Open the settings folder"), page);
    auto* logs = new QPushButton(QStringLiteral("Open the logs folder"), page);
    buttons->addWidget(settings);
    buttons->addWidget(logs);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    auto* more = new QHBoxLayout;
    auto* wizard = new QPushButton(QStringLiteral("Run the install wizard…"), page);
    auto* patch = new QPushButton(QStringLiteral("Make the English patch again"), page);
    patch->setToolTip(QStringLiteral("The patch is made again the next time you press Play."));
    auto* card = new QPushButton(QStringLiteral("Use a PCSX2 memory card…"), page);
    card->setToolTip(QStringLiteral("Brings the saves from a PCSX2 memory card (a .ps2 file) into this game. The card it "
                                    "replaces is kept in the saves' backups folder."));
    more->addWidget(wizard);
    more->addWidget(patch);
    more->addWidget(card);
    more->addStretch(1);
    layout->addLayout(more);
    auto* updates = new QCheckBox(QStringLiteral("Look for a newer version when the launcher opens"), page);
    updates->setObjectName(QStringLiteral("checkUpdates"));
    updates->setToolTip(QStringLiteral("Asks GitHub's release list (nothing about you is sent). It never installs anything: it "
                                       "shows what's new and a button to the download page."));
    updates->setChecked(m_store.CheckForUpdates());
    auto* testBuilds = new QCheckBox(QStringLiteral("Include test builds"), page);
    testBuilds->setObjectName(QStringLiteral("updateTestBuilds"));
    testBuilds->setChecked(m_store.UpdateTestBuilds());
    testBuilds->setEnabled(updates->isChecked());
    layout->addWidget(updates);
    layout->addWidget(testBuilds);
    if (UnderRecompLauncher())
    {
        updates->hide();
        testBuilds->hide();
        layout->addWidget(new QLabel(QStringLiteral("RecompLauncher keeps OpenOutbreak up to date."), page));
    }
    connect(updates, &QCheckBox::toggled, this, [this, testBuilds](bool on) {
        m_store.SetCheckForUpdates(on);
        testBuilds->setEnabled(on);
    });
    connect(testBuilds, &QCheckBox::toggled, this, [this](bool on) { m_store.SetUpdateTestBuilds(on); });
    layout->addStretch(1);

    connect(settings, &QPushButton::clicked, this, [this] {
        if (const std::optional<Installation> installed = m_store.Installed(m_game))
        {
            OpenFolder(installed->settingsFolder);
        }
    });
    connect(logs, &QPushButton::clicked, this, [this] {
        if (const std::optional<Installation> installed = m_store.Installed(m_game))
        {
            OpenFolder(QDir(installed->settingsFolder).filePath(QStringLiteral("logs")));
        }
    });
    connect(wizard, &QPushButton::clicked, this, [this] { RunWizard(std::nullopt); });
    connect(card, &QPushButton::clicked, this, [this] { ImportMemoryCard(); });
    connect(patch, &QPushButton::clicked, this, [this] {
        const std::optional<Installation> installed = m_store.Installed(m_game);
        if (installed && installed->language == Language::English)
        {
            QFile::remove(QDir(installed->settingsFolder).filePath(QStringLiteral("english.patch.made-from")));
            m_status->setText(QStringLiteral("The English patch is made again when you press Play."));
        }
    });
    return page;
}

// The saves from a PCSX2 card (a .ps2 file) become this game's card; the card they replace is kept
void LauncherWindow::ImportMemoryCard()
{
    const std::optional<Installation> installed = m_store.Installed(m_game);
    if (!installed)
    {
        m_status->setText(QStringLiteral("Set this game up first: there are no saves to bring in until it is."));
        return;
    }
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Choose a PCSX2 memory card"), QDir::homePath(),
                                                      QStringLiteral("PS2 memory cards (*.ps2);;All files (*)"));
    if (file.isEmpty())
    {
        return;
    }
    const QString problem = CardImageProblem(file);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, QStringLiteral("Memory card"), problem);
        return;
    }
    const auto answer = QMessageBox::question(
        this, QStringLiteral("Memory card"),
        QStringLiteral("Use this card for %1? Its saves replace the ones the game has now (those are kept in the backups "
                       "folder). Close the game first if it is running.")
            .arg(QLatin1String(Info(m_game).title)));
    if (answer != QMessageBox::Yes)
    {
        return;
    }
    QString error;
    if (ImportCard(file, installed->settingsFolder, error))
    {
        m_status->setText(QStringLiteral("The memory card is in. The saves it replaced are in the backups folder."));
    }
    else
    {
        QMessageBox::warning(this, QStringLiteral("Memory card"), error);
    }
}

// --- the state shown --------------------------------------------------------------------------------------------------

void LauncherWindow::Refresh()
{
    for (const GameInfo& info : AllGames())
    {
        GameCard& card = m_cards[static_cast<int>(info.game)];
        const std::optional<Installation> installed = m_store.Installed(info.game);
        QAbstractButton* choose = m_choice->button(static_cast<int>(info.game));
        const bool program = m_layout.HasProgram(info.game);
        choose->setEnabled(installed.has_value() && program);
        card.add->setVisible(!installed && program);
        if (!program)
        {
            card.status->setText(QStringLiteral("Not in this launcher."));
        }
        else if (!installed)
        {
            card.status->setText(QStringLiteral("Not set up yet: add it with your disc image."));
        }
        else
        {
            const bool there = QFileInfo::exists(installed->disc);
            card.status->setText(QStringLiteral("%1\n%2%3")
                                     .arg(LanguageName(installed->language), QDir::toNativeSeparators(installed->disc),
                                          there ? QString() : QStringLiteral("\nThe disc image isn't there any more: "
                                                                             "run the install wizard to choose it again.")));
        }
    }
    m_dns->setText(m_store.Dns());
    Game game = m_store.LastGame();
    if (!m_store.Installed(game))
    {
        for (const GameInfo& info : AllGames())
        {
            if (m_store.Installed(info.game))
            {
                game = info.game;
                break;
            }
        }
    }
    Select(game);
}

void LauncherWindow::Select(Game game)
{
    m_game = game;
    if (QAbstractButton* choose = m_choice->button(static_cast<int>(game)); choose->isEnabled())
    {
        choose->setChecked(true);
        m_store.SetLastGame(game);
    }
    ShowAdvanced();
}

void LauncherWindow::ShowAdvanced()
{
    if (m_pages->currentWidget() != nullptr && m_pages->currentWidget()->objectName() == QLatin1String("Content"))
    {
        ShowContent();
    }
    const GameInfo& info = Info(m_game);
    const std::optional<Installation> installed = m_store.Installed(m_game);
    QString advanced;
    if (installed)
    {
        advanced = QStringLiteral("<b>%1</b><br>Disc image: %2<br>Language: %3 (change it with the install wizard)<br>"
                                  "Settings, keys and saves: %4<br>Logs: %5")
                       .arg(QLatin1String(info.title), QDir::toNativeSeparators(installed->disc).toHtmlEscaped(),
                            LanguageName(installed->language),
                            QDir::toNativeSeparators(installed->settingsFolder).toHtmlEscaped(),
                            QDir::toNativeSeparators(QDir(installed->settingsFolder).filePath(QStringLiteral("logs")))
                                .toHtmlEscaped());
    }
    else
    {
        advanced = QStringLiteral("<b>%1</b> isn't set up yet.").arg(QLatin1String(info.title));
    }
    advanced += QStringLiteral("<br><br>The launcher's own settings: %1<br>The games' programs: %2")
                    .arg(QDir::toNativeSeparators(m_store.FilePath()).toHtmlEscaped(),
                         QDir::toNativeSeparators(m_layout.gamesFolder).toHtmlEscaped());
    m_advanced->setText(advanced);

    if (!m_starter->PreparingOrRunning())
    {
        m_play->setEnabled(installed.has_value());
        m_status->setText(installed ? QStringLiteral("%1 · %2").arg(QLatin1String(info.title), LanguageName(installed->language))
                                    : QStringLiteral("No game is set up: add one on the Play page."));
    }
}

// --- actions ----------------------------------------------------------------------------------------------------------

bool LauncherWindow::RunWizard(std::optional<Game> wanted)
{
    InstallWizard wizard(m_layout, m_store, m_programs, wanted, this);
    const bool finished = wizard.exec() == QDialog::Accepted;
    Refresh();
    return finished;
}

void LauncherWindow::Play()
{
    const std::optional<Installation> installed = m_store.Installed(m_game);
    if (!installed || m_starter->PreparingOrRunning())
    {
        return;
    }
    SetBusy(true, QStringLiteral("Starting %1…").arg(QLatin1String(Info(m_game).title)));
    m_starter->Play(m_game, *installed, m_store.Dns());
}

void LauncherWindow::SetBusy(bool busy, const QString& status)
{
    m_play->setEnabled(!busy);
    m_pageList->setEnabled(!busy);
    m_pages->setEnabled(!busy);
    if (!status.isEmpty())
    {
        m_status->setText(status);
    }
    else if (!busy)
    {
        ShowAdvanced();
    }
}

void LauncherWindow::ShowProblem(const QString& message) { QMessageBox::warning(this, windowTitle(), message); }

void LauncherWindow::closeEvent(QCloseEvent* event)
{
    // The game outlives the window: the launcher quits when it ends (closing never stops a game)
    if (m_starter->PreparingOrRunning())
    {
        m_quitWhenGameEnds = true;
        hide();
        event->ignore();
        return;
    }
    QMainWindow::closeEvent(event);
}
