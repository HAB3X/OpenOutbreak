// Plays a list of what a player does, in a window that no screen shows, and saves pictures: docs/TESTING_LAUNCHER.md.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QQuickWindow>
#include <QStringList>

struct SDL_Joystick;
class Device;
class Launcher;

class Events : public QObject {
    Q_OBJECT
public:
    // False, with the reason on the error output, when the list cannot be read.
    bool open(const QString &list, const QString &pictures);
    void begin(QQuickWindow *window, Launcher *launcher, const Device *device);
    bool isFinished() const { return m_isFinished || m_at + 1 >= m_lines.size(); }        // not when the launcher has ended before its last line
    ~Events() override;

private:
    enum Done { Next, Again, Wrong };          // Again: the order waits for something
    void step();
    void resize(QSize size);
    Done obey(const QStringList &words, const QString &rest);
    Done obeyMouse(const QStringList &words);
    Done obeyController(const QStringList &words);
    void press(const QString &name, bool down, bool up);
    void mouse(QEvent::Type type, Qt::MouseButton button);
    void drop(const QStringList &paths);
    QString screen() const;                    // as the launcher names it, or "game" while the game runs
    QString focused() const;                   // as a screen reader would say it
    QString everything() const;
    QRect placeOf(const QString &name) const;

    struct Pad { SDL_Joystick *stick = nullptr; quint32 id = 0; };
    QStringList m_lines;
    QString m_folder, m_pictures, m_lastScreen;
    QQuickWindow *m_window = nullptr;
    Launcher *m_launcher = nullptr;
    const Device *m_device = nullptr;
    qsizetype m_at = 0;
    int m_games = 0;                           // started since the list last waited for one
    QElapsedTimer m_since, m_clock;            // since the present order was first tried; since the start
    bool m_isFirstTry = true, m_isFinished = false;
    QPointF m_mouse;
    Qt::MouseButtons m_buttons;
    Pad m_pads[4];
};
