#include "city.h"

#include <QPainter>
#include <QRandomGenerator>

namespace {
struct Row {
    qreal top, vary;           // of the roofs, as shares of the height
    const char *colour;
    qreal width;               // of a house
    qreal windows;             // the share that can have light
};
constexpr Row rows[] = {{.50, .16, "#16293a", 46, 0}, {.58, .22, "#0e1e2d", 66, .5}, {.70, .24, "#081320", 104, .85}, {.88, .16, "#030810", 190, 0}};
constexpr qreal Lit = .05;     // of these windows: it is late

void drawRoof(QPainter *p, qreal x, qreal y, qreal width, qreal u, qreal kind, bool isFar) {
    if (kind < .22) {
        p->drawRect(QRectF(x + width * .3, y - 16 * u, width * .3, 17 * u));
    } else if (kind < .34 && !isFar) {                                 // a mast
        p->drawRect(QRectF(x + width * .48, y - 58 * u, 2 * u, 60 * u));
        p->drawRect(QRectF(x + width * .42, y - 40 * u, width * .14, 1.6 * u));
    } else if (kind < .46 && !isFar && width > 50 * u) {               // a water tank
        const qreal left = x + width * .3, wide = 26 * u;
        p->drawRect(QRectF(left, y - 44 * u, wide, 28 * u));
        p->drawPolygon(QPolygonF{{left - 3 * u, y - 44 * u}, {left + wide / 2, y - 57 * u}, {left + wide + 3 * u, y - 44 * u}});
        p->drawRect(QRectF(left + 2 * u, y - 17 * u, 2 * u, 18 * u));
        p->drawRect(QRectF(left + wide - 4 * u, y - 17 * u, 2 * u, 18 * u));
    }
}
}

void City::paint(QPainter *p) {
    QRandomGenerator random(7);                                        // the same city every time
    const auto r = [&random] { return random.generateDouble(); };
    const qreal w = width(), h = height(), u = h / 900;
    QLinearGradient sky(0, 0, 0, h);
    sky.setStops({{0, "#03060d"}, {.5, "#0a1626"}, {.78, "#1b3246"}, {1, "#13283a"}});
    p->fillRect(boundingRect(), sky);
    QRadialGradient glow(w * .74, h * .74, w * .42);
    glow.setStops({{0, QColor(150, 176, 186, 46)}, {1, QColor(120, 150, 170, 0)}});
    p->fillRect(boundingRect(), glow);
    p->setPen(Qt::NoPen);
    p->setRenderHint(QPainter::Antialiasing);
    for (const Row &row : rows) {
        const qreal n = &row - rows;
        for (qreal x = -40 * u; x < w;) {
            const qreal wide = row.width * (.6 + r() * .9) * u;
            const qreal y = h * (row.top + qAbs(x / w - .72) * .16 + (r() - .5) * row.vary);      // lower towards the edges
            p->setBrush(QColor(row.colour));
            p->drawRect(QRectF(x, y, wide + 1, h - y));
            drawRoof(p, x, y, wide, u, r(), n == 0);
            const qreal across = (4 + n * 1.6) * u, down = (6 + n * 2.4) * u;
            const bool isCold = r() < .5;
            for (qreal wy = y + down * 2.1; row.windows > 0 && wy < h * .95; wy += down * 2.1)
                for (qreal wx = x + across * 1.5; wx < x + wide - across * 2.1; wx += across * 2.1) {
                    const qreal chance = r(), kind = r();
                    if (chance < Lit * .42 * row.windows)
                        p->fillRect(QRectF(wx, wy, across, down), (kind < .72) != isCold ? QColor(236, 196, 128, int(115 + kind * 128)) : QColor(176, 206, 226, int(90 + kind * 128)));
                    else if (chance > .55)
                        p->fillRect(QRectF(wx, wy, across, down), QColor(130, 165, 195, 18));
                }
            x += wide + (r() < .25 ? 14 * u * r() : 0);
        }
        QLinearGradient mist(0, h * .45, 0, h);
        mist.setStops({{0, QColor(70, 104, 128, 0)}, {1, QColor(70, 104, 128, int(61 - n * 18))}});
        if (n < 3)
            p->fillRect(boundingRect(), mist);
    }
}

void Rain::paint(QPainter *p) {
    QRandomGenerator random(3);
    const qreal w = width(), h = height();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(QColor(170, 200, 225, 30), 1));
    for (int drop = 0; drop < w * h / 3600; drop++) {
        const qreal x = random.generateDouble() * w * 1.1, y = random.generateDouble() * h, length = 14 + random.generateDouble() * 34;
        for (const qreal at : {y, y - h})                              // what falls out below comes in above
            p->drawLine(QPointF(x, at), QPointF(x - length * .16, at + length));
    }
}
