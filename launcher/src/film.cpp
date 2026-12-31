#include "film.h"

#include "disc_image.h"

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>

#include <algorithm>
#include <cmath>
#include <memory>

extern "C" {
#include "movie_file.h"

// The decoder ends the program when there is no memory left; the game's own way to do that is not part of the launcher.
__attribute__((noreturn)) void stop_program(const char *format, ...) {
    va_list values;
    va_start(values, format);
    vfprintf(stderr, format, values);
    va_end(values);
    abort();
}
}

namespace {
const QString filmOnDisc = QStringLiteral("NETBIO01.DAT/adxsnd.afs/PS2select.sfd");      // the same place in both games
struct View { int first, last; };              // pictures of a film between two disturbances
using Views = std::array<View, 4>;
constexpr Views views1 = {{{30, 84}, {200, 276}, {332, 412}, {500, 562}}}, views2 = {{{18, 82}, {200, 284}, {330, 414}, {498, 572}}};      // of File 1's and File 2's
constexpr int StillPicture = 60;               // in the first view of both
constexpr int Slowness = 2;                    // each picture stays this many times as long
constexpr int FadeOver = 16;                   // pictures

struct Part {
    DiscImage *image;
    DiscFile left;
};

size_t readPart(void *context, uint8_t *to, size_t size) {
    Part *part = static_cast<Part *>(context);
    const QByteArray bytes = part->image->read(part->left, qint64(size));
    std::copy(bytes.begin(), bytes.end(), to);
    part->left.start += bytes.size();
    part->left.size -= bytes.size();
    return size_t(bytes.size());
}

// Y, Cb and Cr as the disc has them (ITU-R BT.601, Y from 16 to 235) to red, green and blue. The film was made for a television, which shows
// dark places lighter than a PC's screen, so Y goes through a curve.
const View *viewOf(const Views &views, int number) {
    const auto view = std::find_if(views.begin(), views.end(), [number](const View &v) { return number >= v.first && number <= v.last; });
    return view == views.end() ? nullptr : &*view;
}

// The new picture over the old one, `part` of 256 of it
void fade(QImage &picture, const QImage &old, int part) {
    if (old.size() != picture.size())
        return;
    for (int y = 0; y < picture.height(); y++) {
        uchar *to = picture.scanLine(y);
        const uchar *from = old.constScanLine(y);
        for (qsizetype i = 0; i < picture.bytesPerLine(); i++)
            to[i] = uchar((to[i] * part + from[i] * (256 - part)) >> 8);
    }
}

QImage colours(const MpegPicture &picture) {
    static const auto light = [] {
        std::array<int, 256> table{};
        for (int y = 0; y < 256; y++)
            table[size_t(y)] = int(std::lround(255 * std::pow(std::clamp((y - 16) / 219.0, 0.0, 1.0), 0.82) * 65536));
        return table;
    }();
    QImage image(picture.width, picture.height, QImage::Format_RGB32);
    const auto part = [](int value) { return std::clamp(value >> 16, 0, 255); };
    for (int y = 0; y < picture.height; y++) {
        const uint8_t *lumas = picture.planes[0] + y * picture.strides[0];
        const uint8_t *blues = picture.planes[1] + y / 2 * picture.strides[1], *reds = picture.planes[2] + y / 2 * picture.strides[2];
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < picture.width; x++) {
            const int l = light[lumas[x]], b = blues[x / 2] - 128, r = reds[x / 2] - 128;
            line[x] = qRgb(part(l + 104597 * r), part(l - 25675 * b - 53279 * r), part(l + 132201 * b));
        }
    }
    return image;
}
}

FilmReader::~FilmReader() {
    requestInterruption();
    wait();
}

QImage FilmReader::picture() {
    QMutexLocker locked(&m_lock);
    return m_picture;
}

void FilmReader::run() {
    DiscImage image(m_disc);
    const std::optional<DiscFile> film = image.find(filmOnDisc);
    const Views &views = image.find(QStringLiteral("SLPM_656.92")) ? views2 : views1;
    const auto file = std::make_unique<MovieFile>();
    QImage shown, lastOfView;
    QElapsedTimer clock;
    clock.start();
    qint64 due = 0;                                // milliseconds on the clock
    while (film && !isInterruptionRequested()) {
        Part part{&image, *film};
        movie_file_start(file.get(), readPart, &part);
        MpegVideo *video = mpeg_open(movie_file_video, file.get());
        MpegPicture picture;
        int number = 0;
        for (; !isInterruptionRequested() && mpeg_next(video, &picture); number++) {
            const View *view = viewOf(views, number);
            if (!view || (!m_moving && number < StillPicture))
                continue;
            if (number == view->first)
                lastOfView = shown;
            shown = colours(picture);
            if (!lastOfView.isNull() && number < view->first + FadeOver)
                fade(shown, lastOfView, 256 * (number - view->first + 1) / FadeOver);
            {
                QMutexLocker locked(&m_lock);
                m_picture = shown;
            }
            emit newPicture();
            if (!m_moving)
                break;
            due = std::max(due, clock.elapsed()) + qint64(Slowness) * 1000 * picture.rate_divisor / std::max(1u, picture.rate);
            if (due > clock.elapsed())
                msleep(ulong(due - clock.elapsed()));
        }
        mpeg_close(video);
        if (!m_moving || number == 0)          // a film that cannot be read shows nothing, and is not tried for ever
            return;
    }
}

Film::Film(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    connect(this, &Film::changed, this, &Film::begin);
}

Film::~Film() { delete m_reader; }

void Film::componentComplete() {
    QQuickItem::componentComplete();
    begin();
}

void Film::begin() {
    if (!isComponentComplete())
        return;
    delete m_reader;
    m_reader = nullptr;
    if (m_disc.isEmpty() && ready()) {                     // with another disc the last picture stays until the new film has one
        m_picture = {};
        emit readyChanged();
    }
    if (m_disc.isEmpty() || !m_playing)
        return;
    m_reader = new FilmReader(m_disc, m_moving);
    connect(m_reader, &FilmReader::newPicture, this, &Film::take);
    m_reader->start(QThread::LowPriority);
}

void Film::take() {
    if (!m_reader || sender() != m_reader)
        return;                                // the last word of a reader that has gone
    const bool first = !ready();
    m_picture = m_reader->picture();
    m_fresh = true;
    if (first)
        emit readyChanged();
    update();
}

// Fills the item and keeps the television's shape of 4 to 3; what is over at the sides or at top and bottom is cut off.
QSGNode *Film::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<QSGSimpleTextureNode *>(old);
    if (!ready() || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = new QSGSimpleTextureNode;
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        m_fresh = true;
    }
    if (m_fresh)
        node->setTexture(window()->createTextureFromImage(m_picture, QQuickWindow::TextureIsOpaque));
    m_fresh = false;
    const qreal shape = 4.0 / 3, mine = width() / height();
    const qreal across = std::min(1.0, mine / shape), down = std::min(1.0, shape / mine);
    const QSizeF size = m_picture.size();
    node->setSourceRect(QRectF((1 - across) / 2 * size.width(), (1 - down) / 2 * size.height(), across * size.width(), down * size.height()));
    node->setRect(boundingRect());
    return node;
}
