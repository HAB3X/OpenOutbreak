#include "menuview.h"

#include "keynames.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

// --- KeyButton ----------------------------------------------------------------------------------------------------------

KeyButton::KeyButton(const QString& key, QWidget* parent) : QPushButton(parent), m_key(key)
{
    setText(m_key.isEmpty() ? QStringLiteral("–") : m_key);
    setMinimumWidth(130);
    connect(this, &QPushButton::clicked, this, &KeyButton::StartCapture);
}

void KeyButton::StartCapture()
{
    m_capturing = true;
    setText(QStringLiteral("Press a key…"));
    setFocus();
    grabKeyboard();
}

void KeyButton::StopCapture()
{
    m_capturing = false;
    releaseKeyboard();
    setText(m_key.isEmpty() ? QStringLiteral("–") : m_key);
}

void KeyButton::keyPressEvent(QKeyEvent* event)
{
    if (!m_capturing)
    {
        QPushButton::keyPressEvent(event);
        return;
    }
    if (event->key() == Qt::Key_Escape)
    {
        StopCapture();
        return;
    }
    const QString name = BindingName(*event);
    if (name.isEmpty())
    {
        return; // a key the games can't bind: still waiting
    }
    StopCapture();
    emit Chosen(name);
}

void KeyButton::mousePressEvent(QMouseEvent* event)
{
    if (!m_capturing)
    {
        QPushButton::mousePressEvent(event);
        return;
    }
    const QString name = BindingName(*event);
    if (!name.isEmpty())
    {
        StopCapture();
        emit Chosen(name);
    }
}

void KeyButton::focusOutEvent(QFocusEvent* event)
{
    if (m_capturing)
    {
        StopCapture();
    }
    QPushButton::focusOutEvent(event);
}

// --- MenuView -----------------------------------------------------------------------------------------------------------

namespace
{
const char* const DescriptionProperty = "bhDescription";

bool IsOffOn(const MenuRow& row)
{
    return row.minimum == 0 && row.choices == QStringList{QStringLiteral("Off"), QStringLiteral("On")};
}
}

MenuView::MenuView(GameMenu* menu, const QStringList& pages, const QSet<QString>& hidden, QWidget* parent)
    : QWidget(parent), m_menu(menu), m_pages(pages), m_hidden(hidden)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("scroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(scroll, 1);
    m_description = new QLabel(this);
    m_description->setWordWrap(true);
    m_description->setMinimumHeight(m_description->fontMetrics().lineSpacing() * 3);
    m_description->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_description->setEnabled(false); // drawn greyed: a note, not a control
    layout->addWidget(m_description);
    Rebuild();
}

void MenuView::SetMenu(GameMenu* menu)
{
    m_menu = menu;
    Rebuild();
}

void MenuView::Rebuild()
{
    auto* scroll = findChild<QScrollArea*>(QStringLiteral("scroll"));
    const int position = scroll->verticalScrollBar()->value();
    m_form = new QWidget;
    auto* rows = new QVBoxLayout(m_form);
    if (m_menu == nullptr)
    {
        rows->addWidget(new QLabel(QStringLiteral("Set up a game first (Play page): its settings are shown here."), m_form));
    }
    else
    {
        for (const QString& title : m_pages)
        {
            const MenuPage* page = m_menu->Page(title);
            if (page == nullptr)
            {
                rows->addWidget(new QLabel(QStringLiteral("This game has no %1 settings.").arg(title), m_form));
                continue;
            }
            if (m_pages.size() > 1)
            {
                auto* heading = new QLabel(page->title, m_form);
                QFont font = heading->font();
                font.setBold(true);
                font.setPointSizeF(font.pointSizeF() * 1.25);
                heading->setFont(font);
                rows->addWidget(heading);
            }
            for (const MenuRow& row : page->rows)
            {
                if (!m_hidden.contains(row.label))
                {
                    AddRow(rows, page->title, row);
                }
            }
        }
    }
    rows->addStretch(1);
    scroll->setWidget(m_form); // (the old form is deleted)
    scroll->verticalScrollBar()->setValue(position);
}

void MenuView::AddRow(QVBoxLayout* rows, const QString& page, const MenuRow& row)
{
    if (row.kind == QLatin1String("heading"))
    {
        auto* heading = new QLabel(row.label, m_form);
        QFont font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        heading->setContentsMargins(0, 10, 0, 2);
        rows->addWidget(heading);
        return;
    }
    if (row.kind == QLatin1String("action"))
    {
        auto* button = new QPushButton(row.label, m_form);
        connect(button, &QPushButton::clicked, this, [this, page, label = row.label] { Set(page, label, 0); });
        auto* line = new QHBoxLayout;
        line->addWidget(button);
        line->addStretch(1);
        rows->addLayout(line);
        Describe(button, row);
        return;
    }
    auto* line = new QWidget(m_form);
    auto* layout = new QHBoxLayout(line);
    layout->setContentsMargins(0, 0, 0, 0);
    Describe(line, row);
    if (row.kind == QLatin1String("choice") && IsOffOn(row))
    {
        auto* box = new QCheckBox(row.label, line);
        box->setChecked(row.value != 0);
        connect(box, &QCheckBox::toggled, this, [this, page, label = row.label](bool on) { Set(page, label, on ? 1 : 0); });
        layout->addWidget(box);
        layout->addStretch(1);
    }
    else if (row.kind == QLatin1String("choice"))
    {
        layout->addWidget(new QLabel(row.label, line), 1);
        auto* list = new QComboBox(line);
        list->addItems(row.choices);
        list->setCurrentIndex(row.value - row.minimum);
        connect(list, &QComboBox::activated, this,
                [this, page, label = row.label, minimum = row.minimum](int index) { Set(page, label, minimum + index); });
        layout->addWidget(list);
    }
    else if (row.kind == QLatin1String("slider"))
    {
        layout->addWidget(new QLabel(row.label, line), 1);
        auto* value = new QLabel(QString::number(row.value), line);
        value->setMinimumWidth(value->fontMetrics().horizontalAdvance(QStringLiteral("000")));
        auto* slider = new QSlider(Qt::Horizontal, line);
        slider->setRange(row.minimum, row.maximum);
        slider->setValue(row.value);
        slider->setMinimumWidth(220);
        connect(slider, &QSlider::valueChanged, value, [value](int v) { value->setNum(v); });
        // Saved when it's let go (or changed with the keys): each change is a run of the game
        auto commit = [this, page, label = row.label, slider] { Set(page, label, slider->value()); };
        connect(slider, &QSlider::sliderReleased, this, commit);
        connect(slider, &QSlider::actionTriggered, this, [slider, commit](int) {
            if (!slider->isSliderDown())
            {
                QTimer::singleShot(0, slider, commit);
            }
        });
        layout->addWidget(slider);
        layout->addWidget(value);
    }
    else if (row.kind == QLatin1String("binding"))
    {
        layout->addWidget(new QLabel(row.label, line), 1);
        for (int slot = 0; slot < 2; slot++)
        {
            auto* key = new KeyButton(row.keys.value(slot), line);
            connect(key, &KeyButton::Chosen, this,
                    [this, action = row.action, slot](const QString& name) { Bind(action, slot, name); });
            layout->addWidget(key);
        }
    }
    else
    {
        layout->addWidget(new QLabel(QStringLiteral("%1 (a kind of setting this launcher doesn't know: %2)")
                                         .arg(row.label, row.kind),
                                     line));
    }
    rows->addWidget(line);
}

void MenuView::Describe(QWidget* widget, const MenuRow& row)
{
    if (row.description.isEmpty())
    {
        return;
    }
    widget->setToolTip(row.description);
    widget->setProperty(DescriptionProperty, QStringLiteral("%1: %2").arg(row.label, row.description));
    widget->installEventFilter(this);
}

bool MenuView::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Enter)
    {
        m_description->setText(watched->property(DescriptionProperty).toString());
    }
    return QWidget::eventFilter(watched, event);
}

void MenuView::Set(const QString& page, const QString& row, int value)
{
    QString error;
    if (!m_menu->Set(page, row, value, error))
    {
        emit Problem(error);
    }
    // Drawn again after this signal's handler has returned: the control that sent it is among those replaced
    QTimer::singleShot(0, this, &MenuView::Changed);
}

void MenuView::Bind(int action, int slot, const QString& key)
{
    QString error;
    if (!m_menu->Bind(action, slot, key, error))
    {
        emit Problem(error);
    }
    QTimer::singleShot(0, this, &MenuView::Changed);
}
