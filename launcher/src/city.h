// Our own drawing of a city at night, seen over the roofs, for the time when there is no disc yet to take a picture from.
#pragma once

#include <QQuickPaintedItem>

class City : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit City(QQuickItem *parent = nullptr) : QQuickPaintedItem(parent) { setOpaquePainting(true); }
    void paint(QPainter *painter) override;
};

// A tile of falling rain; it can be repeated downwards without a seam.
class Rain : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit Rain(QQuickItem *parent = nullptr) : QQuickPaintedItem(parent) {}
    void paint(QPainter *painter) override;
};
