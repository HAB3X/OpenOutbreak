// The film behind the game's own menus, straight from the player's disc image while the launcher runs. The game's decoder
// (platform/mpeg_video.h) makes the pictures, in a thread of its own; nothing of them is kept.
//
// The film has four views of the city, and around every cut a disturbance as on an old television, which its makers put in. Behind text it is
// only unrest, so the launcher shows the calm part of each view, slowly, and fades from one to the next.
#pragma once

#include <QImage>
#include <QMutex>
#include <QQuickItem>
#include <QThread>

class FilmReader : public QThread {
    Q_OBJECT
public:
    FilmReader(const QString &disc, bool moving) : m_disc(disc), m_moving(moving) {}
    ~FilmReader() override;
    QImage picture();

signals:
    void newPicture();

protected:
    void run() override;

private:
    const QString m_disc;
    const bool m_moving;
    QMutex m_lock;
    QImage m_picture;
};

class Film : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString disc MEMBER m_disc NOTIFY changed)
    Q_PROPERTY(bool moving MEMBER m_moving NOTIFY changed)       // false: one picture, which stays
    Q_PROPERTY(bool playing MEMBER m_playing NOTIFY changed)     // false: no work is done, and the last picture stays
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
public:
    explicit Film(QQuickItem *parent = nullptr);
    ~Film() override;
    bool ready() const { return !m_picture.isNull(); }

signals:
    void changed();
    void readyChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void componentComplete() override;

private:
    void begin();
    void take();

    QString m_disc;
    bool m_moving = true, m_playing = true;
    FilmReader *m_reader = nullptr;
    QImage m_picture;
    bool m_fresh = false;
};
