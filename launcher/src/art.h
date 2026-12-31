// Shows one of the game's painted pictures (artwork.h) behind everything. It is read in a thread, so that nothing waits for it.
#pragma once

#include "artwork.h"

#include <QQuickItem>

class Art : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString disc MEMBER m_disc NOTIFY changed)
    Q_PROPERTY(QString picture MEMBER m_name NOTIFY changed)     // 2/117; empty for none
    Q_PROPERTY(bool isSmall MEMBER m_isSmall NOTIFY changed)     // for a list: all of it
    Q_PROPERTY(qreal drift MEMBER m_drift NOTIFY moved)          // 0 to 1: how far it has come nearer
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY readyChanged)      // the disc does not have it
public:
    explicit Art(QQuickItem *parent = nullptr);
    bool ready() const { return !m_picture.isNull(); }
    bool failed() const { return m_failed; }

signals:
    void changed();
    void moved();
    void readyChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void componentComplete() override;
    void geometryChange(const QRectF &now, const QRectF &before) override;

private:
    void begin();
    void take(const QImage &picture);

    QString m_disc, m_name;
    bool m_isSmall = false, m_failed = false, m_fresh = false;
    qreal m_drift = 0;
    int m_asked = 0;                          // only the answer to the last question counts
    Artwork m_artwork;
    QImage m_picture;
};
