#include "device.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <QDesktopServices>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QUrl>

#include <cmath>
#include <limits>
#include <utility>

namespace {
constexpr int AskEvery = 16, RepeatAfter = 400, RepeatEvery = 110;       // milliseconds
constexpr int Calm = 500;                                                // milliseconds between two clicks, and after a change
constexpr int StickOn = 20000, StickOff = 12000;                         // of 32767

int keyOf(int button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return Qt::Key_Up;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return Qt::Key_Down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return Qt::Key_Left;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return Qt::Key_Right;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: return Qt::Key_Return;
    case SDL_GAMEPAD_BUTTON_EAST: return Qt::Key_Escape;
    case SDL_GAMEPAD_BUTTON_NORTH: return Qt::Key_O;
    }
    return 0;
}

bool isArrow(int key) { return key >= Qt::Key_Left && key <= Qt::Key_Down; }

QString nameOf(SDL_Gamepad *pad, SDL_GamepadButton button) {
    switch (SDL_GetGamepadButtonLabel(pad, button)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return QStringLiteral("A");
    case SDL_GAMEPAD_BUTTON_LABEL_B: return QStringLiteral("B");
    case SDL_GAMEPAD_BUTTON_LABEL_X: return QStringLiteral("X");
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return QStringLiteral("Y");
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return QStringLiteral("Cross");
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return QStringLiteral("Circle");
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return QStringLiteral("Square");
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return QStringLiteral("Triangle");
    default: return button == SDL_GAMEPAD_BUTTON_SOUTH ? QStringLiteral("Lower button") : button == SDL_GAMEPAD_BUTTON_EAST ? QStringLiteral("Right button") : QStringLiteral("Upper button");
    }
}

void collectStops(QQuickItem *item, QList<QQuickItem *> &stops) {
    if (!item->isVisible() || !item->isEnabled())
        return;
    if (item->property("stop").toBool())
        stops << item;
    for (QQuickItem *child : item->childItems())
        collectStops(child, stops);
}

QRectF placeOf(const QQuickItem *item) { return item->mapRectToScene(QRectF(0, 0, item->width(), item->height())); }
}

Device::Device(QObject *parent) : QObject(parent) {
    connect(&m_timer, &QTimer::timeout, this, &Device::poll);
    m_repeat.setSingleShot(true);
    connect(&m_repeat, &QTimer::timeout, this, [this] {
        push(m_heldKey);
        m_repeat.start(RepeatEvery);
    });
}

Device::~Device() {
    for (SDL_Gamepad *pad : std::as_const(m_pads))
        SDL_CloseGamepad(pad);
    if (m_running)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void Device::begin() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");         // the window is Qt's, so SDL never thinks it is in front
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    m_running = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (!m_running) {
        qWarning("controllers cannot be used: %s", SDL_GetError());
        return;
    }
    m_timer.start(AskEvery);
}

void Device::setWindow(QQuickWindow *window) {
    m_window = window;
    window->installEventFilter(this);
}

bool Device::isCalm() const {
    const auto isPast = [](const QElapsedTimer &since) { return !since.isValid() || since.elapsed() >= Calm; };
    return isPast(m_sincePress) && isPast(m_sinceChange);
}

bool Device::eventFilter(QObject *, QEvent *event) {
    const bool isPress = event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick;
    if ((isPress || event->type() == QEvent::KeyPress || event->type() == QEvent::MouseMove) && !m_pushing)
        setController(false, nullptr);
    if (event->type() == QEvent::KeyPress) {
        // What cannot be seen must not be used: the first key only brings the focus back
        const int key = static_cast<QKeyEvent *>(event)->key();
        const bool isForPage = isArrow(key) || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space;
        return isForPage && comeIntoSight();
    }
    if (isPress) {
        m_leavesOut = !isCalm();
        m_sincePress.restart();
        return m_leavesOut;
    }
    return event->type() == QEvent::MouseButtonRelease && std::exchange(m_leavesOut, false);
}

void Device::poll() {
    for (SDL_Event event; SDL_PollEvent(&event);)
        take(event);
}

void Device::take(const SDL_Event &event) {
    const auto hold = [this](int key) {
        m_heldKey = key;
        m_repeat.start(RepeatAfter);
    };
    const auto release = [this](int key) {
        if (key == m_heldKey)
            m_repeat.stop();
    };
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad *pad = SDL_OpenGamepad(event.gdevice.which))
            m_pads.insert(event.gdevice.which, pad);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        SDL_CloseGamepad(m_pads.take(event.gdevice.which));
        m_repeat.stop();
        m_stickKey = 0;
        if (m_pads.isEmpty())
            setController(false, nullptr);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (const int key = keyOf(event.gbutton.button)) {
            setController(true, m_pads.value(event.gbutton.which));
            push(key);
            if (isArrow(key))
                hold(key);
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        release(keyOf(event.gbutton.button));
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        if (event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY)
            break;
        const bool isAcross = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
        const int key = isAcross ? (event.gaxis.value < 0 ? Qt::Key_Left : Qt::Key_Right) : (event.gaxis.value < 0 ? Qt::Key_Up : Qt::Key_Down);
        const bool heldIsAcross = m_stickKey == Qt::Key_Left || m_stickKey == Qt::Key_Right;
        if (std::abs(event.gaxis.value) > StickOn && key != m_stickKey) {
            setController(true, m_pads.value(event.gaxis.which));
            m_stickKey = key;
            push(key);
            hold(key);
        } else if (m_stickKey && heldIsAcross == isAcross && std::abs(event.gaxis.value) < StickOff) {
            release(m_stickKey);
            m_stickKey = 0;
        }
        break;
    }
    default:
        break;
    }
}

void Device::push(int key) {
    if (!m_window || !(m_always || (m_window->isVisible() && m_window->isActive())))
        return;
    m_pushing = true;
    for (const QEvent::Type type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        QKeyEvent event(type, key, Qt::NoModifier);
        QCoreApplication::sendEvent(m_window, &event);
    }
    m_pushing = false;
}

void Device::setController(bool controller, SDL_Gamepad *pad) {
    QString names[3];
    if (controller && pad) {
        names[0] = nameOf(pad, SDL_GAMEPAD_BUTTON_SOUTH);
        names[1] = nameOf(pad, SDL_GAMEPAD_BUTTON_EAST);
        names[2] = nameOf(pad, SDL_GAMEPAD_BUTTON_NORTH);
    }
    if (controller == m_controller && (!controller || std::equal(names, names + 3, m_names)))
        return;
    m_controller = controller;
    std::copy(names, names + 3, m_names);
    emit changed();
}

static bool hasSteamsKeyboard() { return qEnvironmentVariable("SteamDeck") == QLatin1String("1") || qEnvironmentVariable("SteamTenfoot") == QLatin1String("1"); }

bool Device::canType() const { return !m_controller || hasSteamsKeyboard(); }

void Device::showKeyboard() {
    if (m_controller && hasSteamsKeyboard())
        QDesktopServices::openUrl(QUrl(QStringLiteral("steam://open/keyboard")));
}

bool Device::isInSight(QQuickItem *item) const {
    const QRectF whole = placeOf(item);
    QRectF seen = whole.intersected(QRectF(QPointF(), item->window()->size()));
    for (const QQuickItem *around = item->parentItem(); around; around = around->parentItem())
        if (around->clip())
            seen = seen.intersected(placeOf(around));
    return 2 * seen.height() >= whole.height();
}

bool Device::comeIntoSight() {
    QQuickItem *item = m_window->activeFocusItem();
    if (!item || !item->property("stop").toBool() || isInSight(item))
        return false;
    QList<QQuickItem *> stops;
    collectStops(m_window->contentItem(), stops);
    const auto first = std::find_if(stops.begin(), stops.end(), [this](QQuickItem *stop) { return isInSight(stop); });
    if (first == stops.end())
        return false;
    (*first)->forceActiveFocus(Qt::TabFocusReason);
    return true;
}

bool Device::focus(const QString &mark) {
    QList<QQuickItem *> stops;
    collectStops(m_window->contentItem(), stops);
    for (QQuickItem *stop : std::as_const(stops))
        if (stop->property("mark").toString() == mark) {
            stop->forceActiveFocus(Qt::OtherFocusReason);
            return true;
        }
    return false;
}

bool Device::move(int across, int down) {
    QList<QQuickItem *> stops;
    collectStops(m_window->contentItem(), stops);
    const QQuickItem *from = m_window->activeFocusItem();
    const bool isLost = !from || !from->property("stop").toBool() || !from->isVisible();
    const QRectF here = isLost ? QRectF() : placeOf(from);
    QQuickItem *best = nullptr;
    qreal least = std::numeric_limits<qreal>::max();
    for (QQuickItem *stop : std::as_const(stops)) {
        const QRectF there = placeOf(stop);
        if (stop == from)
            continue;
        const QPointF way = there.center() - here.center();
        // How far on it lies, from edge to edge, and how far aside: nothing when the two overlap that way
        const qreal on = across ? across * way.x() : down * way.y();
        const qreal gap = across ? (across > 0 ? there.left() - here.right() : here.left() - there.right()) : (down > 0 ? there.top() - here.bottom() : here.top() - there.bottom());
        const qreal aside = across ? std::max({0.0, there.top() - here.bottom(), here.top() - there.bottom()}) : std::max({0.0, there.left() - here.right(), here.left() - there.right()});
        if (!isLost && (on <= 0 || gap < -4 || (across && aside > 0)))
            continue;
        const qreal far = isLost ? 0 : std::max(0.0, gap) + 2 * aside + .1 * std::abs(across ? way.y() : there.left() - here.left());
        if (far < least) {
            least = far;
            best = stop;
        }
    }
    if (best)
        best->forceActiveFocus(Qt::TabFocusReason);
    return best;
}
