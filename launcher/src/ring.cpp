#include "ring.h"

#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace {
constexpr qreal InnerShare = .86, HubShare = .36;        // of the radius: where the film ends, and the plain middle with the number
constexpr int Ticks = 120;
}

Ring::Ring(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    connect(this, &Ring::changed, this, [this] { update(); });
}

void Ring::paint(QPainter *p) {
    if (m_radius <= 0) {                                 // no room for it: only the ground
        p->setOpacity(1 - m_open);
        p->fillRect(boundingRect(), m_ground);
        return;
    }
    const QPointF centre(m_centreX, m_centreY);
    const qreal furthest = std::hypot(std::max(m_centreX, width() - m_centreX), std::max(m_centreY, height() - m_centreY));
    const qreal inner = m_radius * InnerShare + m_open * m_open * furthest, hub = m_radius * HubShare * (1 - m_open);
    p->setRenderHint(QPainter::Antialiasing);

    QPainterPath around;
    around.addRect(boundingRect());
    around.addEllipse(centre, inner, inner);
    p->fillPath(around, m_ground);

    QLinearGradient fading(m_lineFrom, 0, width(), 0);
    QColor nothing = m_line;
    nothing.setAlpha(0);
    fading.setStops({{0, nothing}, {.14, m_line}, {.86, m_line}, {1, nothing}});
    const qreal outside = inner + m_radius * (1 - InnerShare);
    p->setOpacity(1 - m_open);
    p->save();
    QPainterPath beside;
    beside.addRect(boundingRect());
    beside.addEllipse(centre, outside, outside);
    p->setClipPath(beside);
    p->fillRect(QRectF(m_lineFrom, m_centreY - 3, width() - m_lineFrom, 1.6), fading);
    p->fillRect(QRectF(m_lineFrom, m_centreY + 3, width() - m_lineFrom, 1.6), fading);
    p->restore();

    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(m_line, 1.4));
    for (int i = 0; i < Ticks; i++) {
        const qreal turn = 2 * M_PI * i / Ticks, from = outside + m_radius * .06, to = from + m_radius * (i % 5 ? .025 : .05);
        const QPointF way(std::sin(turn), -std::cos(turn));
        p->drawLine(centre + way * from, centre + way * to);
    }
    const qreal thick = m_radius * .06, at = outside - thick / 2;
    const QRectF circle(centre.x() - at, centre.y() - at, 2 * at, 2 * at);
    QColor dim = m_line;
    dim.setAlphaF(.35f);
    p->setPen(QPen(dim, thick));
    p->drawEllipse(circle);
    p->setPen(QPen(m_band, thick, Qt::SolidLine, Qt::FlatCap));
    p->drawArc(circle, 90 * 16, -int(std::lround(m_progress * 360 * 16)));
    p->setPen(QPen(m_line, 2));
    p->setBrush(m_ground);
    p->drawEllipse(centre, hub, hub);
}
