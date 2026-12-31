#include "art.h"

#include <QCoreApplication>
#include <QPointer>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QThreadPool>

namespace {
constexpr qreal Nearer = 0.07;                // so much larger at the end of its drift
constexpr qreal FiguresHeight = 0.86, FiguresWidth = 0.56, FiguresMiddle = 0.7;      // of a figure that stands alone, in parts of the window

QThreadPool &readers() {
    static QThreadPool *pool = [] {
        auto *made = new QThreadPool(QCoreApplication::instance());
        made->setMaxThreadCount(2);
        made->setThreadPriority(QThread::LowPriority);
        return made;
    }();
    return *pool;
}
}

Art::Art(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    connect(this, &Art::changed, this, &Art::begin);
    connect(this, &Art::moved, this, &QQuickItem::update);
}

void Art::componentComplete() {
    QQuickItem::componentComplete();
    begin();
}

void Art::geometryChange(const QRectF &now, const QRectF &before) {
    QQuickItem::geometryChange(now, before);
    update();
}

void Art::begin() {
    if (!isComponentComplete())
        return;
    const int asked = ++m_asked;
    m_failed = false;
    if (m_disc.isEmpty() || m_name.isEmpty()) {
        m_picture = {};
        emit readyChanged();
        update();
        return;
    }
    readers().start([self = QPointer(this), asked, disc = m_disc, artwork = artworkOf(m_name), isSmall = m_isSmall] {
        const QImage picture = readArtwork(disc, artwork, isSmall);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, asked, artwork, picture] {
            if (!self || self->m_asked != asked)
                return;
            self->m_artwork = artwork;
            self->take(picture);
        });
    }, m_isSmall ? 0 : 1);                     // the large one before a whole page of small ones
}

void Art::take(const QImage &picture) {
    m_picture = picture;                      // the last one stays until this comes
    m_failed = picture.isNull();
    m_fresh = true;
    emit readyChanged();
    update();
}

QSGNode *Art::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<QSGImageNode *>(old);
    if (!ready() || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        node->setMipmapFiltering(QSGTexture::Linear);
        m_fresh = true;
    }
    if (m_fresh) {
        QQuickWindow::CreateTextureOptions options = QQuickWindow::TextureHasMipmaps;
        options.setFlag(QQuickWindow::TextureIsOpaque, m_artwork.way != Artwork::Stands);
        node->setTexture(window()->createTextureFromImage(m_picture, options));
    }
    m_fresh = false;
    const QString kept = m_picture.text(QStringLiteral("across"));
    const qreal across = kept.isEmpty() ? 1 : kept.toDouble(), nearer = 1 + Nearer * m_drift;
    const QSizeF size(m_picture.width() * across, m_picture.height());         // its shape as it is meant to be seen
    QRectF source(QPointF(), QSizeF(m_picture.size())), target = boundingRect();
    if (m_artwork.way == Artwork::Stands) {
        const qreal scale = m_isSmall ? std::min(width() / size.width(), height() / size.height())
                                      : std::min(FiguresHeight * height() / size.height(), FiguresWidth * std::max(width(), height()) / size.width()) * nearer;
        const QSizeF shown = size * std::min(scale, (m_isSmall ? 1 : 0.98) * std::min(width() / size.width(), height() / size.height()));
        const qreal middle = m_isSmall ? width() / 2 : std::min(width() * (width() > 1.2 * height() ? FiguresMiddle : 0.5), width() - shown.width() / 2);
        target = QRectF(QPointF(std::max(0.0, middle - shown.width() / 2), (height() - shown.height()) / (m_isSmall ? 2 : 1.6)), shown);
    } else {
        const bool atTheRight = !m_isSmall && m_artwork.way == Artwork::AtTheRight && size.width() / size.height() < width() / height();
        if (atTheRight)                       // black goes on to its left
            target.setLeft(width() - height() * size.width() / size.height());
        const qreal scale = std::max(target.width() / size.width(), target.height() / size.height()) * nearer;
        const QSizeF part(target.width() / scale / across, target.height() / scale);
        source = QRectF(QPointF(std::clamp(m_artwork.middle.x() * source.width() - part.width() / 2, 0.0, source.width() - part.width()),
                                std::clamp(m_artwork.middle.y() * source.height() - part.height() / 2, 0.0, source.height() - part.height())), part);
    }
    node->setSourceRect(source);
    node->setRect(target);
    return node;
}
