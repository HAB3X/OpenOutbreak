#include "events.h"

#include "device.h"
#include "launcher.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <QAccessible>
#include <QQuickItem>
#include <QCoreApplication>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMetaEnum>
#include <QMimeData>
#include <QResizeEvent>
#include <QTimer>

#include <cstdio>
#include <utility>

namespace {
constexpr int Pause = 20;                          // milliseconds between two orders, and between two tries of one
constexpr qint64 LongestWait = 120'000, ExpectFor = 30'000, FindFor = 3'000;

const char *const buttonNames[] = {"A", "B", "X", "Y", "Back", "Guide", "Start", "Left Stick", "Right Stick", "Left Shoulder", "Right Shoulder", "Up", "Down", "Left", "Right"};

int complaints = 0;                        // of the screens' own code, which would only stand in a terminal

void listen(QtMsgType type, const QMessageLogContext &, const QString &message) {
    std::fprintf(stderr, "%s\n", qPrintable(message));
    complaints += type != QtDebugMsg && type != QtInfoMsg && (message.contains(QLatin1String("qrc:")) || message.contains(QLatin1String("QML")));
}

void say(const QString &line) {
    std::printf("%s\n", qPrintable(line));
    std::fflush(stdout);
}

QString describe(QAccessibleInterface *thing) {
    QStringList parts{thing->text(QAccessible::Name), QString::fromLatin1(QMetaEnum::fromType<QAccessible::Role>().valueToKey(thing->role())).toLower()};
    const QAccessible::State state = thing->state();
    if (state.checkable)
        parts << (state.checked ? QStringLiteral("on") : QStringLiteral("off"));
    if (const QString value = thing->text(QAccessible::Value); !value.isEmpty())
        parts << value;
    if (const QString more = thing->text(QAccessible::Description); !more.isEmpty())
        parts << more;
    return parts.join(QStringLiteral(", "));
}

void collect(QAccessibleInterface *thing, QStringList &lines) {
    if (!thing || thing->state().invisible)
        return;
    if (!thing->text(QAccessible::Name).isEmpty())
        lines << QStringLiteral("    ") + describe(thing);
    for (int i = 0; i < thing->childCount(); i++)
        collect(thing->child(i), lines);
}
}

bool Events::open(const QString &list, const QString &pictures) {
    QFile file(list);
    if (!file.open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "%s cannot be read\n", qPrintable(list));
        return false;
    }
    m_lines = QString::fromUtf8(file.readAll()).split(u'\n');
    m_folder = QFileInfo(list).absolutePath();
    qInstallMessageHandler(listen);
    m_pictures = pictures;
    return QDir().mkpath(pictures);
}

Events::~Events() {
    for (const Pad &pad : m_pads)
        if (pad.stick)
            SDL_CloseJoystick(pad.stick);
}

void Events::begin(QQuickWindow *window, Launcher *launcher, const Device *device) {
    m_device = device;
    m_window = window;
    m_launcher = launcher;
    connect(launcher, &Launcher::runningChanged, this, [this] { m_games += m_launcher->running(); });
    resize(window->size());
    m_clock.start();
    QTimer::singleShot(Pause, this, &Events::step);
}

// A window that is never shown is not told of its size by the system, and its contents would have none
void Events::resize(QSize size) {
    m_window->resize(size);
    if (!m_window->isVisible()) {
        QResizeEvent event(size, m_window->size());
        QCoreApplication::sendEvent(m_window, &event);
    }
}

void Events::step() {
    if (screen() != m_lastScreen) {
        m_lastScreen = screen();
        say(QStringLiteral("%1 s   the screen is: %2").arg(m_clock.elapsed() / 1000.0, 6, 'f', 2).arg(m_lastScreen));
    }
    while (m_at < m_lines.size()) {
        const QString line = m_lines[m_at].section(u'#', 0, 0).simplified();
        if (line.isEmpty()) {
            m_at++;
            continue;
        }
        if (m_isFirstTry) {
            say(QStringLiteral("%1 s  %2").arg(m_clock.elapsed() / 1000.0, 6, 'f', 2).arg(line));
            m_since.start();
        }
        const Done done = obey(line.split(u' '), line.section(u' ', 1));
        m_isFirstTry = done != Again;
        if (done == Wrong || (done == Again && m_since.elapsed() > LongestWait)) {
            std::fprintf(stderr, "line %d did not work: %s\n", int(m_at + 1), qPrintable(line));
            QCoreApplication::exit(1);
            return;
        }
        m_at += done == Next;
        QTimer::singleShot(Pause, this, &Events::step);
        return;
    }
    m_isFinished = true;
    if (complaints)
        std::fprintf(stderr, "the list is finished, but the launcher complained %d times (above)\n", complaints);
    else
        say(QStringLiteral("the list is finished"));
    QCoreApplication::exit(complaints ? 1 : 0);
}

QString Events::screen() const { return m_launcher->running() ? QStringLiteral("game") : m_launcher->screen(); }

Events::Done Events::obey(const QStringList &words, const QString &rest) {
    const QString &order = words[0], what = words.value(1);
    if (order == QLatin1String("wait"))
        return m_since.elapsed() >= what.toDouble() * 1000 ? Next : Again;
    if (order == QLatin1String("calm"))
        return m_device->isCalm() ? Next : Again;
    if (order == QLatin1String("until") && rest == QLatin1String("game"))          // a short game can be over between two looks
        return std::exchange(m_games, 0) > 0 ? Next : Again;
    if (order == QLatin1String("until"))
        return screen() == rest ? Next : Again;
    if (order == QLatin1String("still"))
        return screen() == rest ? Next : Wrong;
    if (order == QLatin1String("key") && words.size() > 2) {
        press(words.mid(2).join(u' '), what != QLatin1String("up"), what != QLatin1String("down"));
        return Next;
    }
    if (order == QLatin1String("mouse") || order == QLatin1String("click") || order == QLatin1String("wheel"))
        return obeyMouse(words);
    if (order == QLatin1String("controller"))
        return obeyController(words);
    if (order == QLatin1String("window") && what == QLatin1String("size") && words.size() == 4) {
        resize(QSize(words[2].toInt(), words[3].toInt()));
        return Next;
    }
    if (order == QLatin1String("drop")) {
        QStringList paths;                             // several at once stand with a + between them
        for (const QString &name : rest.split(QStringLiteral(" + ")))
            paths << (QFileInfo::exists(QDir(m_folder).filePath(name)) ? QDir(m_folder).absoluteFilePath(name) : QDir::home().filePath(name));
        drop(paths);
        return Next;
    }
    if (order == QLatin1String("close")) {
        m_window->close();
        return Next;
    }
    if (order == QLatin1String("picture")) {
        const QString path = QDir(m_pictures).filePath(what + QStringLiteral(".png"));
        const bool made = m_window->grabWindow().save(path);
        say(QStringLiteral("          %1").arg(path));
        return made ? Next : Wrong;
    }
    if (order == QLatin1String("expect"))              // somewhere on the screen, as a screen reader finds it
        return QString(everything()).replace(QChar::Nbsp, u' ').contains(rest) ? Next : m_since.elapsed() < ExpectFor ? Again : Wrong;
    if (order == QLatin1String("not"))
        return QString(everything()).replace(QChar::Nbsp, u' ').contains(rest) ? Wrong : Next;
    if (order == QLatin1String("place")) {
        const QRect place = placeOf(rest);
        say(QStringLiteral("    place %1 %2 %3 %4 %5").arg(place.x()).arg(place.y()).arg(place.width()).arg(place.height()).arg(rest));
        return QRect(QPoint(), m_window->size()).contains(place) && !place.isEmpty() ? Next : Wrong;
    }
    if (order == QLatin1String("focus"))               // what has it is called so
        return QString(focused()).replace(QChar::Nbsp, u' ').startsWith(rest) ? Next : m_since.elapsed() < FindFor ? Again : Wrong;
    if (order == QLatin1String("tell")) {
        say(what == QLatin1String("all") ? everything() : QStringLiteral("    ") + focused());
        return Next;
    }
    return Wrong;
}

// The first thing on the screen whose name begins so, as it lies in the window
QRect Events::placeOf(const QString &name) const {
    QList<QAccessibleInterface *> waiting{QAccessible::queryAccessibleInterface(m_window)};
    while (!waiting.isEmpty()) {
        QAccessibleInterface *thing = waiting.takeFirst();
        if (!thing || thing->state().invisible)
            continue;
        if (thing->role() != QAccessible::Window && thing->text(QAccessible::Name).replace(QChar::Nbsp, u' ').startsWith(name))
            return QRect(m_window->mapFromGlobal(thing->rect().topLeft()), thing->rect().size());
        for (int i = 0; i < thing->childCount(); i++)
            waiting << thing->child(i);
    }
    return {};
}

void Events::press(const QString &name, bool down, bool up) {
    const QKeyCombination key = QKeySequence::fromString(name == QLatin1String("Enter") ? QStringLiteral("Return") : name)[0];
    const QString text = key.key() < 0x80 ? QString(QChar(char16_t(key.key()))).toLower() : QString();
    for (const auto &[asked, type] : {std::pair(down, QEvent::KeyPress), std::pair(up, QEvent::KeyRelease)})
        if (asked) {
            QKeyEvent event(type, key.key(), key.keyboardModifiers(), text);
            QCoreApplication::sendEvent(m_window, &event);
        }
}

void Events::mouse(QEvent::Type type, Qt::MouseButton button) {
    QMouseEvent event(type, m_mouse, m_window->mapToGlobal(m_mouse), button, m_buttons, Qt::NoModifier);
    event.setTimestamp(quint64(m_since.msecsSinceReference() + m_since.elapsed()));                // the speed of the mouse is worked out from it
    QCoreApplication::sendEvent(m_window, &event);
}

Events::Done Events::obeyMouse(const QStringList &words) {
    if (words[1] == QLatin1String("at")) {
        const QRect place = placeOf(words.mid(2).join(u' '));
        if (place.isEmpty())
            return m_since.elapsed() < FindFor ? Again : Wrong;
        for (const QPointF &to : {QPointF(place.center()) - QPointF(1, 1), QPointF(place.center())}) {          // it points only when it moves
            m_mouse = to;
            mouse(QEvent::MouseMove, Qt::NoButton);
        }
        return Next;
    }
    if (words[1] == QLatin1String("press") || words[1] == QLatin1String("release")) {        // to drag, with "mouse by" between them
        const bool isPress = words[1] == QLatin1String("press");
        m_buttons = isPress ? Qt::LeftButton : Qt::NoButton;
        mouse(isPress ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, Qt::LeftButton);
        return Next;
    }
    if (words[0] == QLatin1String("click")) {
        const Qt::MouseButton button = words.value(1) == QLatin1String("right") ? Qt::RightButton : Qt::LeftButton;
        m_buttons = button;
        mouse(QEvent::MouseButtonPress, button);
        m_buttons = Qt::NoButton;
        mouse(QEvent::MouseButtonRelease, button);
        return Next;
    }
    if (words[0] == QLatin1String("wheel")) {
        const int notches = words.value(2, QStringLiteral("1")).toInt() * (words.value(1) == QLatin1String("up") ? 1 : -1);
        QWheelEvent event(m_mouse, m_window->mapToGlobal(m_mouse), QPoint(), QPoint(0, notches * 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window, &event);
        return Next;
    }
    if (words.size() != 4)
        return Wrong;
    const QPointF to(words[2].toDouble(), words[3].toDouble());
    m_mouse = words[1] == QLatin1String("by") ? m_mouse + to : to;
    mouse(QEvent::MouseMove, Qt::NoButton);
    return Next;
}

Events::Done Events::obeyController(const QStringList &words) {
    const int number = words.value(1).toInt() - 1;
    const QString what = words.value(2), name = words.mid(3).join(u' ');
    if (number < 0 || number > 3)
        return Wrong;
    Pad &pad = m_pads[number];
    if (what == QLatin1String("in") && !pad.stick) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        pad.id = SDL_AttachVirtualJoystick(&desc);
        pad.stick = pad.id ? SDL_OpenJoystick(pad.id) : nullptr;
        return pad.stick ? Next : Wrong;
    }
    if (!pad.stick)
        return Wrong;
    if (what == QLatin1String("out")) {
        SDL_CloseJoystick(pad.stick);
        SDL_DetachVirtualJoystick(pad.id);
        pad = {};
        return Next;
    }
    if (what == QLatin1String("stick") && words.size() == 5) {
        SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_LEFTX, Sint16(words[3].toDouble() * 32767));
        SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_LEFTY, Sint16(words[4].toDouble() * 32767));
        return Next;
    }
    for (int button = 0; button < int(std::size(buttonNames)); button++)
        if (name == QLatin1String(buttonNames[button]) && (what == QLatin1String("down") || what == QLatin1String("up")))
            return SDL_SetJoystickVirtualButton(pad.stick, button, what == QLatin1String("down")) ? Next : Wrong;
    return Wrong;
}

void Events::drop(const QStringList &paths) {
    QMimeData data;
    QList<QUrl> urls;
    for (const QString &path : paths)
        urls << QUrl::fromLocalFile(path);
    data.setUrls(urls);
    const QPointF middle(m_window->width() / 2, m_window->height() / 2);
    QDragEnterEvent enter(middle, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(m_window, &enter);
    QDropEvent event(middle, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(m_window, &event);
}

QString Events::focused() const {
    QQuickItem *item = m_window->activeFocusItem();
    QAccessibleInterface *thing = item ? QAccessible::queryAccessibleInterface(item) : nullptr;
    return thing ? describe(thing) : QStringLiteral("nothing has the focus");
}

QString Events::everything() const {
    QStringList lines;
    collect(QAccessible::queryAccessibleInterface(m_window), lines);
    return lines.join(u'\n');
}
