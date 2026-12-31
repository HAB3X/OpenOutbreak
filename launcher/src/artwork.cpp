#include "artwork.h"

#include "disc_contents.h"
#include "disc_image.h"

#include <QList>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
constexpr int Enlarged = 3, SmallHeight = 180;
constexpr double ShownAcross = 4.0 / 3;                    // File 2's 640 by 448 dots fill a television of 4 to 3

const QList<Artwork> &all() {
    static const QList<Artwork> list = [] {
        using A = Artwork;
        QList<A> made{{2, 117, A::Fills, {0.6, 0.45}}, {2, 118, A::Fills, {0.5, 0.45}}, {2, 119, A::Fills, {0.6, 0.55}}, {2, 120, A::Fills, {0.42, 0.45}}, {2, 121, A::Fills, {0.5, 0.42}},
                      {2, 122, A::Fills, {0.5, 0.5}},  {2, 123, A::Fills, {0.45, 0.45}}, {2, 124, A::Fills, {0.7, 0.45}}, {2, 125, A::Fills, {0.45, 0.5}}, {2, 126, A::Fills, {0.55, 0.45}},
                      {2, 127, A::Fills, {0.55, 0.35}}, {2, 128, A::Fills, {0.5, 0.4}},  {2, 129, A::Fills, {0.6, 0.5}},  {2, 130, A::Fills, {0.6, 0.5}},  {2, 131, A::Fills, {0.45, 0.45}},
                      {2, 132, A::Fills, {0.6, 0.5}},  {2, 133, A::Fills, {0.6, 0.4}},  {2, 134, A::Fills, {0.65, 0.5}}, {2, 135, A::Fills, {0.6, 0.35}}, {2, 136, A::Fills, {0.5, 0.45}},
                      {2, 137, A::Fills, {0.5, 0.6}},  {2, 138, A::Fills, {0.5, 0.5}},  {2, 139, A::Fills, {0.45, 0.45}}, {2, 140, A::Fills, {0.5, 0.45}}, {2, 141, A::AtTheRight, {0.65, 0.5}, {142, 0, 498, 330}},
                      {2, 142, A::Fills, {0.5, 0.45}}, {2, 143, A::AtTheRight, {0.56, 0.4}, {20, 28, 575, 327}}, {2, 144, A::Fills, {0.5, 0.5}}, {2, 145, A::Fills, {0.5, 0.45}}};
        for (const int number : {1, 2, 3, 4, 5, 6, 7, 8, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23})
            made << A{1, number, A::Stands, {}};
        return made;
    }();
    return list;
}

// The first picture of a TIM2 file with 256 colours, or 24 or 32 bits a dot
QImage pictureIn(const QByteArray &file) {
    const auto number = [&file](qsizetype at) { return at + 4 <= file.size() ? qFromLittleEndian<quint32>(file.constData() + at) : 0; };
    if (!file.startsWith("TIM2") || file.size() < 200)
        return {};
    const qsizetype at = file[5] ? 128 : 16, dots = at + (number(at + 12) & 0xFFFF), palette = dots + number(at + 8);
    const int kind = file[at + 19], width = int(number(at + 20) & 0xFFFF), height = int(number(at + 20) >> 16), bytes = kind == 5 ? 1 : kind == 2 ? 3 : kind == 3 ? 4 : 0;
    if (!bytes || width <= 0 || height <= 0 || width > 2048 || height > 2048 || dots + qsizetype(width) * height * bytes > file.size() || (kind == 5 && palette + 1024 > file.size()))
        return {};
    QImage made(width, height, QImage::Format_RGB32);
    const auto *from = reinterpret_cast<const uchar *>(file.constData());
    for (int y = 0; y < height; y++) {
        QRgb *line = reinterpret_cast<QRgb *>(made.scanLine(y));
        for (int x = 0; x < width; x++) {
            const uchar *dot = from + dots + (qsizetype(y) * width + x) * bytes;
            if (kind == 5)                                 // the console keeps the colours in another order: 8 to 15 and 16 to 23 change places
                dot = from + palette + 4 * ((*dot & 0xE7) | (*dot & 8) << 1 | (*dot & 16) >> 1);
            line[x] = qRgb(dot[0], dot[1], dot[2]);
        }
    }
    return made;
}

// Upright pictures have black at both sides
QImage withoutBlackSides(const QImage &picture) {
    constexpr int Black = 14, Fewest = 40;
    const auto isBlack = [&picture](int x) {
        int bright = 0;
        for (int y = 0; y < picture.height(); y++)
            bright += qGray(picture.pixel(x, y)) > Black;
        return bright <= picture.height() / 100;
    };
    int left = 0, right = picture.width();
    while (left < picture.width() / 2 && isBlack(left))
        left++;
    while (right > picture.width() / 2 && isBlack(right - 1))
        right--;
    return left < Fewest || picture.width() - right < Fewest ? picture : picture.copy(left + 2, 0, right - left - 4, picture.height());       // the edge itself is half black
}

// A figure on a ground of one colour, alone: clear where the ground is, also between an arm and the body. At the edge a dot is a mixture of both: it
// gets the colour of the figure just inside, and is as clear as it has ground in it. Only ground counts that is flat over some dots, or goes on from such: a grey shirt stays.
QImage withoutGround(const QImage &picture) {
    constexpr int Same = 10, Around = 2;
    const QRgb ground = picture.pixel(0, 0);
    const int width = picture.width(), height = picture.height();
    std::vector<int> far(size_t(width) * height);
    const auto at = [width](int x, int y) { return size_t(y) * width + x; };
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const QRgb dot = picture.pixel(x, y);
            far[at(x, y)] = std::max({std::abs(qRed(dot) - qRed(ground)), std::abs(qGreen(dot) - qGreen(ground)), std::abs(qBlue(dot) - qBlue(ground))});
        }
    std::vector<bool> isClear(far.size());
    std::vector<QPoint> next;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            bool isFlat = true;
            for (int v = std::max(0, y - Around); isFlat && v <= std::min(height - 1, y + Around); v++)
                for (int u = std::max(0, x - Around); isFlat && u <= std::min(width - 1, x + Around); u++)
                    isFlat = far[at(u, v)] <= 3;
            if (isFlat) {
                isClear[at(x, y)] = true;
                next.emplace_back(x, y);
            }
        }
    QImage made(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            made.setPixel(x, y, picture.pixel(x, y) | 0xFF000000);
    while (!next.empty()) {
        const QPoint from = next.back();
        next.pop_back();
        for (const QPoint step : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)})
            if (const QPoint to = from + step; to.x() >= 0 && to.y() >= 0 && to.x() < width && to.y() < height && !isClear[at(to.x(), to.y())] && far[at(to.x(), to.y())] <= Same) {
                isClear[at(to.x(), to.y())] = true;
                next.push_back(to);
            }
    }
    const auto clearAround = [&](int x, int y) {
        int count = 0;
        for (int v = std::max(0, y - 1); v <= std::min(height - 1, y + 1); v++)
            for (int u = std::max(0, x - 1); u <= std::min(width - 1, x + 1); u++)
                count += isClear[at(u, v)];
        return count;
    };
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const int clear = isClear[at(x, y)] ? 0 : clearAround(x, y);
            if (!clear)
                continue;
            std::array<double, 3> inside{};
            int count = 0;
            for (int v = std::max(0, y - 2); v <= std::min(height - 1, y + 2); v++)
                for (int u = std::max(0, x - 2); u <= std::min(width - 1, x + 2); u++)
                    if (!isClear[at(u, v)] && !clearAround(u, v)) {
                        const QRgb dot = picture.pixel(u, v);
                        inside[0] += qRed(dot), inside[1] += qGreen(dot), inside[2] += qBlue(dot);
                        count++;
                    }
            const QRgb mixed = picture.pixel(x, y);
            const std::array<int, 3> dot{qRed(mixed), qGreen(mixed), qBlue(mixed)}, of{qRed(ground), qGreen(ground), qBlue(ground)};
            double along = 0, whole = 0;
            for (size_t i = 0; i < 3; i++) {
                inside[i] = count ? inside[i] / count : dot[i];
                along += (dot[i] - of[i]) * (inside[i] - of[i]);
                whole += (inside[i] - of[i]) * (inside[i] - of[i]);
            }
            // Where the figure is nearly as the ground, the dots around tell more than its colour
            const double solid = whole > 900 ? std::clamp(along / whole, 0.0, 1.0) : 1 - clear / 9.0;
            made.setPixel(x, y, qRgba(int(inside[0]), int(inside[1]), int(inside[2]), int(255 * solid)));
        }
    QRect figure;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            if (isClear[at(x, y)])
                made.setPixel(x, y, 0);
            else
                figure |= QRect(x, y, 1, 1);
    return made.copy(figure);
}

// Three times as large by Lanczos' filter, which keeps edges crisp where the graphics card's own would blur them
QImage enlarged(const QImage &picture) {
    constexpr int Reach = 3;
    const QImage from = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    std::array<std::array<float, 2 * Reach>, Enlarged> weights{};
    for (int phase = 0; phase < Enlarged; phase++) {
        const double place = (phase + 0.5) / Enlarged - 0.5;
        float sum = 0;
        for (int i = 0; i < 2 * Reach; i++) {
            const double x = M_PI * (place - (i - Reach + 1)) + 1e-9;
            sum += weights[phase][i] = std::abs(x) < M_PI * Reach ? float(Reach * std::sin(x) * std::sin(x / Reach) / (x * x)) : 0.0f;
        }
        for (float &weight : weights[phase])
            weight /= sum;
    }
    // The first place that dot `to` of the larger picture is made from
    const auto begin = [](int to) { return to / Enlarged - Reach + 1; };
    const int width = from.width() * Enlarged, height = from.height() * Enlarged;
    std::vector<float> rows(size_t(width) * from.height() * 4);
    for (int y = 0; y < from.height(); y++) {
        const uchar *line = from.constScanLine(y);
        float *out = &rows[size_t(y) * width * 4];
        for (int x = 0; x < width; x++, out += 4)
            for (int i = 0; i < 2 * Reach; i++) {
                const uchar *dot = line + 4 * std::clamp(begin(x) + i, 0, from.width() - 1);
                for (int part = 0; part < 4; part++)
                    out[part] += weights[x % Enlarged][i] * dot[part];
            }
    }
    QImage made(width, height, QImage::Format_ARGB32_Premultiplied);
    std::vector<float> sum(size_t(width) * 4);
    for (int y = 0; y < height; y++) {
        std::fill(sum.begin(), sum.end(), 0.5f);
        for (int i = 0; i < 2 * Reach; i++) {
            const float *row = &rows[size_t(std::clamp(begin(y) + i, 0, from.height() - 1)) * width * 4], weight = weights[y % Enlarged][i];
            for (size_t x = 0; x < sum.size(); x++)
                sum[x] += weight * row[x];
        }
        uchar *out = made.scanLine(y);
        for (size_t x = 0; x < sum.size(); x += 4) {
            const float alpha = std::clamp(sum[x + 3], 0.0f, 255.0f);
            for (size_t part = 0; part < 3; part++)
                out[x + part] = uchar(std::clamp(sum[x + part], 0.0f, alpha));       // no colour above its own alpha
            out[x + 3] = uchar(alpha);
        }
    }
    return made;
}
}

QStringList artworksOf(int game) {
    QStringList names;
    for (const Artwork &one : all())
        if (one.game == game)
            names << one.name();
    return names;
}

Artwork artworkOf(const QString &name) {
    for (const Artwork &one : all())
        if (one.name() == name)
            return one;
    return {};
}

QImage readArtwork(const QString &disc, const Artwork &artwork, bool isSmall) {
    DiscImage image(disc);
    const auto file = image.find(artwork.game == 2 ? QStringLiteral("NETBIO00.DAT/rfff.afs/pri_g%1.tex").arg(artwork.number)
                                                   : QStringLiteral("NETBIO00.DAT/rfff.afs/gallery%1.tm2").arg(artwork.number, 2, 10, QLatin1Char('0')));
    if (!file || !artwork.game)
        return {};
    const QByteArray bytes = image.read(*file);
    QImage picture = pictureIn(bytes.startsWith("TIM2") ? bytes : unpackGameFile(bytes).value_or(QByteArray()));
    if (picture.isNull())
        return {};
    if (!artwork.cut.isEmpty())
        picture = picture.copy(artwork.cut);
    if (artwork.way == Artwork::Stands) {
        if (artwork.number <= 8)                           // a sketch is beside the finished figure
            picture = picture.copy(0, 0, picture.width() / 2 - 2, 380);
        picture = withoutGround(picture);
    } else if (artwork.way == Artwork::Fills) {
        picture = withoutBlackSides(picture);
    }
    if (isSmall)
        picture = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied).scaledToHeight(SmallHeight, Qt::SmoothTransformation);
    else
        picture = enlarged(picture);
    // Its shape on a television, for whoever shows it
    picture.setDevicePixelRatio(1);
    if (artwork.game == 2)
        picture.setText(QStringLiteral("across"), QString::number(ShownAcross * 448 / 640));
    return picture;
}
