// make_icon FOLDER: the program's icon in every size a Mac wants. A disc's ring in the night, and in its middle roofs with one lit window.
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPainterPath>

namespace {
QImage icon(int size) {
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 1024.0, size / 1024.0);
    p.setPen(Qt::NoPen);
    const QRectF tile(100, 100, 824, 824);                       // the margin and the corners of a Mac's icons
    QLinearGradient night(0, 100, 0, 924);
    night.setStops({{0, "#050a14"}, {1, "#14283c"}});
    p.setBrush(night);
    p.drawRoundedRect(tile, 185, 185);
    const QPointF middle(512, 512);
    QPainterPath hole;
    hole.addEllipse(middle, 236, 236);
    p.save();
    p.setClipPath(hole);
    QLinearGradient sky(0, 276, 0, 748);
    sky.setStops({{0, "#16304a"}, {1, "#5f8ba6"}});
    p.fillRect(hole.boundingRect(), sky);
    p.setBrush(QColor("#060d18"));
    for (const QRectF &house : {QRectF(270, 560, 110, 300), QRectF(380, 470, 128, 300), QRectF(508, 590, 90, 300), QRectF(598, 520, 160, 300)})
        p.drawRect(house);
    p.setBrush(QColor("#f3c97e"));
    p.drawRect(QRectF(424, 520, 40, 56));
    p.restore();
    p.setBrush(Qt::NoBrush);
    const QRectF circle(512 - 300, 512 - 300, 600, 600);
    p.setPen(QPen(QColor("#26335f"), 44));
    p.drawEllipse(circle);
    p.setPen(QPen(QColor("#9db0ff"), 44, Qt::SolidLine, Qt::FlatCap));
    p.drawArc(circle, 90 * 16, -250 * 16);
    return image;
}
}

int main(int count, char **arguments) {
    if (count != 2)
        return 2;
    const QDir folder(QString::fromLocal8Bit(arguments[1]));
    for (const int points : {16, 32, 128, 256, 512})
        for (const int scale : {1, 2})
            if (!icon(points * scale).save(folder.filePath(QStringLiteral("icon_%1x%1%2.png").arg(points).arg(scale == 2 ? QStringLiteral("@2x") : QString()))))
                return 1;
    return 0;
}
