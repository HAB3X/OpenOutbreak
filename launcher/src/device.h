// What the player holds: hints name the keys or buttons of the device used last. A controller's buttons arrive as the keys they stand for,
// so every screen knows only keys. Also moves the focus, by where things are in the window.
//
// The one place that decides whether input counts. Nothing may reach a thing that has just come under it: a click counts only when the last
// click and the last change of the page (settle) are some time past, so a double click is one click. Keys act when they go down, a key that is
// held does nothing more on a new page, and a controller's buttons are keys.
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QQuickWindow>
#include <QTimer>
#include <QtQmlIntegration>

struct SDL_Gamepad;
union SDL_Event;

class Device : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool isController READ isController NOTIFY changed)
    Q_PROPERTY(bool canType READ canType NOTIFY changed)          // with a controller only where Steam has a keyboard for the screen
    Q_PROPERTY(QString use READ use NOTIFY changed)
    Q_PROPERTY(QString back READ back NOTIFY changed)
    Q_PROPERTY(QString original READ original NOTIFY changed)
public:
    explicit Device(QObject *parent = nullptr);
    ~Device() override;

    // Looks for controllers from now on; done after the window is up, because it takes a while.
    Q_INVOKABLE void begin();
    void setWindow(QQuickWindow *window);
    void setListensAlways() { m_always = true; }             // for tests, whose window is never in front

    bool isController() const { return m_controller; }
    bool canType() const;
    Q_INVOKABLE void showKeyboard();                              // does nothing for a player who has one
    QString use() const { return m_controller ? m_names[0] : QStringLiteral("Enter"); }
    QString back() const { return m_controller ? m_names[1] : QStringLiteral("Esc"); }
    QString original() const { return m_controller ? m_names[2] : QStringLiteral("O"); }

    // Gives the focus to the nearest thing that way: anything in the window that has the property `stop`.
    Q_INVOKABLE bool move(int across, int down);
    Q_INVOKABLE bool isInSight(QQuickItem *item) const;   // at least half of it, in all that cuts it off
    Q_INVOKABLE bool focus(const QString &mark);          // the thing with this mark, if there is one
    bool isCalm() const;                                  // a click would count now
    Q_INVOKABLE void settle() { m_sinceChange.restart(); }                 // things have moved or been exchanged

signals:
    void changed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void poll();
    void take(const SDL_Event &event);
    void push(int key);
    void setController(bool controller, SDL_Gamepad *pad);

    bool comeIntoSight();                    // true when the focus was scrolled away and has been given to the first thing in sight

    QQuickWindow *m_window = nullptr;
    QTimer m_timer, m_repeat;
    QHash<quint32, SDL_Gamepad *> m_pads;
    QString m_names[3];
    int m_stickKey = 0;                      // the arrow that the stick stands for now
    int m_heldKey = 0;
    QElapsedTimer m_sinceChange, m_sincePress;
    bool m_leavesOut = false;                // the release that belongs to a press that did not count
    bool m_controller = false, m_always = false, m_running = false, m_pushing = false;
};
