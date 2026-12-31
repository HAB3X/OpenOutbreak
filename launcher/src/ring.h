// The disc while it is read: a round opening through which the film behind is seen, on the double line of the game's menus, and around it
// a band that fills. When `open` goes from 0 to 1 the opening grows until the film fills the window.
#pragma once

#include <QColor>
#include <QQuickPaintedItem>

class Ring : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal centreX MEMBER m_centreX NOTIFY changed)
    Q_PROPERTY(qreal centreY MEMBER m_centreY NOTIFY changed)
    Q_PROPERTY(qreal radius MEMBER m_radius NOTIFY changed)
    Q_PROPERTY(qreal lineFrom MEMBER m_lineFrom NOTIFY changed)         // where the double line begins, from the left
    Q_PROPERTY(qreal progress MEMBER m_progress NOTIFY changed)         // 0 to 1
    Q_PROPERTY(qreal open MEMBER m_open NOTIFY changed)
    Q_PROPERTY(QColor ground MEMBER m_ground NOTIFY changed)
    Q_PROPERTY(QColor line MEMBER m_line NOTIFY changed)
    Q_PROPERTY(QColor band MEMBER m_band NOTIFY changed)
public:
    explicit Ring(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;

signals:
    void changed();

private:
    qreal m_centreX = 0, m_centreY = 0, m_radius = 0, m_lineFrom = 0, m_progress = 0, m_open = 0;
    QColor m_ground, m_line, m_band;
};
