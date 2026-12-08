#include "launcherwindow.h"

#include "cardimport.h"
#include "graphics.h"
#include "menuview.h"
#include "wizard.h"

#include <QApplication>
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

// The RE4 pack's folder as the games look for it (src/re4_pack.cpp: $BH_RE4_PACK, else Packs/re4 in the launcher's default
// folder, whatever --config says); empty when there's none
QString Re4PackFolder()
{
    const QString given = qEnvironmentVariable("BH_RE4_PACK");
    if (!given.isEmpty())
    {
        return given;
    }
    const QString folder = QDir(DefaultLauncherFolder()).filePath(QStringLiteral("Packs/re4"));
    return QFileInfo(folder).isDir() ? folder : QString();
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

    m_settingsOf = new QLabel(central);
    m_settingsOf->setWordWrap(true);
    layoutBox->addWidget(m_settingsOf);
    m_pages = new QStackedWidget(central);
    layoutBox->addWidget(m_pages, 1);

    QStyle* look = style();
    AddPage(QStringLiteral("Play"), look->standardIcon(QStyle::SP_MediaPlay), MakePlayPage());
    AddPage(QStringLiteral("Graphics"), look->standardIcon(QStyle::SP_DesktopIcon), MakeGraphicsPage());
    AddPage(QStringLiteral("Sound"), look->standardIcon(QStyle::SP_MediaVolume), AddMenuView({QStringLiteral("Sound")}));
    AddPage(QStringLiteral("Controls"), look->standardIcon(QStyle::SP_ComputerIcon),
            AddMenuView({QStringLiteral("Controls")}));
    AddPage(QStringLiteral("Mods"), look->standardIcon(QStyle::SP_FileDialogContentsView), MakeModsPage());
    AddPage(QStringLiteral("Online"), look->standardIcon(QStyle::SP_DriveNetIcon), MakeOnlinePage());
    AddPage(QStringLiteral("Advanced"), look->standardIcon(QStyle::SP_FileDialogDetailedView), MakeAdvancedPage());
    connect(m_pageList, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pages->setCurrentIndex(row);
        ShowSettings();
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

MenuView* LauncherWindow::AddMenuView(const QStringList& pages, const QSet<QString>& hidden)
{
    auto* view = new MenuView(nullptr, pages, hidden);
    connect(view, &MenuView::Changed, this, [this] {
        for (MenuView* each : m_views)
        {
            each->Rebuild();
        }
        ShowSettings();
    });
    connect(view, &MenuView::Problem, this, &LauncherWindow::ShowProblem);
    m_views << view;
    return view;
}

QWidget* LauncherWindow::MakeGraphicsPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* renderer = new QHBoxLayout;
    renderer->addWidget(new QLabel(QStringLiteral("Renderer"), page), 1);
    m_renderer = new QComboBox(page);
    m_renderer->setObjectName(QStringLiteral("renderer"));
    m_renderer->setToolTip(QStringLiteral("How the PS2's graphics are drawn. Metal and OpenGL draw them on the graphics "
                                          "card, at the resolution below; Software follows the PS2's own rules at its "
                                          "own resolution, and is slow."));
    for (const RendererChoice& choice : RenderersOffered())
    {
        m_renderer->addItem(QLatin1String(choice.label), QLatin1String(choice.value));
    }
    renderer->addWidget(m_renderer);
    layout->addLayout(renderer);
    connect(m_renderer, &QComboBox::activated, this, [this](int index) {
        const std::optional<Installation> installed = m_store.Installed(m_game);
        QString error;
        if (installed && !WriteRenderer(installed->settingsFolder, m_renderer->itemData(index).toString(), error))
        {
            ShowProblem(error);
        }
    });
    layout->addWidget(AddMenuView({QStringLiteral("Display")}), 1);
    return page;
}

QWidget* LauncherWindow::MakeModsPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    m_original = new QCheckBox(QStringLiteral("Classic mode: play it as it was on the PS2, with none of this port's changes"), page);
    m_original->setObjectName(QStringLiteral("original"));
    QFont font = m_original->font();
    font.setBold(true);
    m_original->setFont(font);
    layout->addWidget(m_original);
    layout->addWidget(Paragraph(QStringLiteral("Switches off every change of this port's to how the game plays: the RE4 "
                                               "content, the partners' new AI, the cheats, the cameras and 60 fps. "
                                               "Controls, online and the display stay as set."),
                                page));
    connect(m_original, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_menu)
        {
            return;
        }
        QString error;
        if (!m_menu->Set(QStringLiteral("Gameplay"), QStringLiteral("Original game"), on ? 1 : 0, error))
        {
            ShowProblem(error);
        }
        for (MenuView* view : m_views)
        {
            view->Rebuild();
        }
        ShowSettings();
    });

    m_modRows = new QWidget(page);
    auto* rows = new QVBoxLayout(m_modRows);
    rows->setContentsMargins(0, 0, 0, 0);
    // Gameplay (the partners' AI, skipping the intro movies), Camera (ModernCam, first person) and Cheats: the games' own
    // pages; Original game is the check box above
    rows->addWidget(AddMenuView({QStringLiteral("Gameplay"), QStringLiteral("Camera"), QStringLiteral("Cheats")},
                                {QStringLiteral("Original game")}),
                    1);
    m_re4 = Paragraph(QString(), m_modRows);
    m_re4->setObjectName(QStringLiteral("re4"));
    rows->addWidget(m_re4);
    rows->addWidget(Paragraph(QStringLiteral("Fixes: this port's fixes to the game's own data come with the English "
                                             "patch. A game set up in Japanese plays the disc exactly as it is."),
                              m_modRows));
    layout->addWidget(m_modRows, 1);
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
    if (m_checker || !m_store.CheckForUpdates())
    {
        return;
    }
    m_checker = new UpdateChecker(QStringLiteral("HAB3X/Biohazard-Outbreak-PC"), QStringLiteral(BH_LAUNCHER_VERSION),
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
    LoadSettings();
}

void LauncherWindow::LoadSettings()
{
    const std::optional<Installation> installed = m_store.Installed(m_game);
    m_menu.reset();
    if (installed && m_layout.HasProgram(m_game))
    {
        m_menu = std::make_unique<GameMenu>(m_programs, m_game);
        QString error;
        if (!m_menu->Load(error))
        {
            m_menu.reset();
            ShowProblem(error);
        }
    }
    for (MenuView* view : m_views)
    {
        view->SetMenu(m_menu.get());
    }
    ShowSettings();
}

void LauncherWindow::ShowSettings()
{
    const GameInfo& info = Info(m_game);
    const std::optional<Installation> installed = m_store.Installed(m_game);
    const bool settingsPage = m_pageList->currentRow() > 0;
    m_settingsOf->setVisible(settingsPage);
    m_settingsOf->setText(
        installed ? QStringLiteral("%1's settings: the same as the game's own PC menus (F10 in the game). Changes are "
                                   "saved at once.")
                        .arg(QLatin1String(info.title))
                  : QStringLiteral("Set up a game on the Play page first."));

    if (installed)
    {
        const QString renderer = ReadRenderer(installed->settingsFolder);
        const int index = m_renderer->findData(renderer);
        // Not offered here (Metal's on a system without it): shown as OpenGL, which the runtime draws with instead
        m_renderer->setCurrentIndex(index >= 0 ? index : m_renderer->findData(QStringLiteral("hardware")));
    }
    m_renderer->setEnabled(installed.has_value());

    const MenuPage* gameplay = m_menu ? m_menu->Page(QStringLiteral("Gameplay")) : nullptr;
    bool original = false;
    bool found = false;
    for (const MenuRow& row : gameplay ? gameplay->rows : QList<MenuRow>())
    {
        if (row.label == QLatin1String("Original game"))
        {
            original = row.value != 0;
            found = true;
        }
    }
    {
        const QSignalBlocker quiet(m_original);
        m_original->setChecked(original);
    }
    m_original->setEnabled(found);
    // The mods' own settings stay as set, but the game leaves them all out while Original is on
    m_modRows->setEnabled(!original);

    const QString re4 = Re4PackFolder();
    m_re4->setText(re4.isEmpty() ? QStringLiteral("RE4 content: not installed. It needs the RE4 pack, which the Studio "
                                                  "makes from your own Resident Evil 4 disc.")
                                 : QStringLiteral("RE4 content: the RE4 pack is in %1.").arg(QDir::toNativeSeparators(re4)));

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
        ShowSettings();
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
