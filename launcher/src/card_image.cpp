#include "card_image.h"

#include <QFile>
#include <QTimeZone>
#include <QtEndian>

#include <algorithm>
#include <bit>

namespace {
constexpr char FormatName[] = "Sony PS2 Memory Card Format ";
constexpr qint64 LargestImage = 1 << 27;        // cards of 64 MB exist
constexpr int EntrySize = 512, ChecksSize = 16, Checked = 128, MostFiles = 1000;
constexpr quint32 InUse = 0x80000000u, ChainEnds = 0xFFFFFFFFu;
enum { IsFile = 0x0010, IsFolder = 0x0020, IsThere = 0x8000 };

template <typename T> T number(const QByteArray &bytes, qsizetype at) {
    return at >= 0 && at + qsizetype(sizeof(T)) <= bytes.size() ? qFromLittleEndian<T>(bytes.constData() + at) : T(0);
}

// The 3 check bytes of 128 bytes, as the card's own chip counts them (a Hamming code): the first has the parity of seven choices of columns, the
// other two of the places, and of the places turned round, of every byte with an odd number of ones. All are kept upside down.
bool fits(QByteArrayView bytes, QByteArrayView checks) {
    constexpr quint8 columns[] = {0x55, 0x33, 0x0F, 0x00, 0xAA, 0xCC, 0xF0};
    quint8 all = 0, places = 0, turned = 0;
    for (int i = 0; i < Checked; i++) {
        const quint8 byte = quint8(bytes[i]);
        all ^= byte;
        if (std::popcount(byte) & 1) {
            places ^= quint8(i);
            turned ^= quint8(~i);
        }
    }
    quint8 column = 0;
    for (int i = 0; i < 7; i++)
        column |= quint8((std::popcount(quint8(all & columns[i])) & 1) << i);
    return quint8(checks[0]) == quint8(~column & 0x77) && quint8(checks[1]) == quint8(~turned & 0x7F) && quint8(checks[2]) == quint8(~places & 0x7F);
}
}

struct CardImage::Entry {
    int mode;
    quint32 size, first;
    QString name;
    QDateTime changed;
};

CardImage::CardImage(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > LargestImage)
        return;
    m_image = file.readAll();
    if (!m_image.startsWith(FormatName))
        return;
    m_pageSize = number<quint16>(m_image, 0x28);
    m_pagesPerCluster = number<quint16>(m_image, 0x2A);
    m_clusters = number<quint32>(m_image, 0x30);
    m_firstData = number<quint32>(m_image, 0x34);
    m_root = number<quint32>(m_image, 0x3C);
    const qint64 pages = qint64(m_clusters) * m_pagesPerCluster;
    m_pageStep = m_image.size() == pages * (m_pageSize + ChecksSize) ? m_pageSize + ChecksSize : m_pageSize;
    const bool sound = m_pageSize == 512 && m_pagesPerCluster == 2 && m_clusters > 0 && m_image.size() == pages * m_pageStep;
    m_isSound = sound;
    m_clusterSize = sound ? m_pageSize * m_pagesPerCluster : 0;
}

QByteArray CardImage::cluster(quint32 number, qint64 needed) const {
    if (number >= m_clusters) {
        m_isSound = false;
        return {};
    }
    QByteArray bytes;
    for (int i = 0; i < m_pagesPerCluster; i++) {
        const QByteArrayView page = QByteArrayView(m_image).sliced((qint64(number) * m_pagesPerCluster + i) * m_pageStep, m_pageStep);
        // A file's last cluster can have a page that was never written; it has no checks, and nothing of it is used
        for (int part = 0; m_pageStep > m_pageSize && i * m_pageSize < needed && part < m_pageSize / Checked; part++)
            m_isSound = m_isSound && (fits(page.sliced(part * Checked, Checked), page.sliced(m_pageSize + part * 3, 3)));
        bytes += page.first(m_pageSize);
    }
    return bytes;
}

quint32 CardImage::word(quint32 clusterNumber, quint32 index) const { return number<quint32>(cluster(clusterNumber, m_clusterSize), index * 4); }

QByteArray CardImage::chain(quint32 first, qint64 size) const {
    const quint32 words = quint32(m_clusterSize) / 4;
    QByteArray bytes;
    quint32 at = first;
    while (bytes.size() < size) {
        const QByteArray piece = cluster(at + m_firstData, size - bytes.size());
        if (piece.isEmpty())
            break;
        bytes += piece;
        if (bytes.size() >= size)
            break;
        const quint32 table = word(number<quint32>(m_image, 0x50 + 4 * qsizetype(at / words / words)), at / words % words);
        const quint32 next = word(table, at % words);
        if (next == ChainEnds || !(next & InUse))
            break;
        at = next & ~InUse;
    }
    m_isSound = m_isSound && bytes.size() >= size;          // it broke off
    return bytes.left(size);
}

QList<CardImage::Entry> CardImage::folder(quint32 first, quint32 count) const {
    const QByteArray bytes = chain(first, qint64(std::min(count, m_clusters)) * EntrySize);
    // The console writes nothing into the unused fields, and only real dates; a card's check bytes cannot see every fault there
    const auto isPlausible = [](const QByteArray &e) {
        const auto isUnused = [&e](int from, int to) { return e.mid(from, to - from).count('\0') == to - from; };
        const auto isDate = [&](int at) {
            const QDate day{number<quint16>(e, at + 6), uchar(e[at + 5]), uchar(e[at + 4])};
            const QTime time{uchar(e[at + 3]), uchar(e[at + 2]), uchar(e[at + 1])};
            return isUnused(at, at + 8) || (e[at] == 0 && day.isValid() && day.year() >= 2000 && day.year() < 2100 && time.isValid());
        };
        return isUnused(2, 4) && isUnused(0x24, 0x40) && isUnused(0x60, 0x200) && isDate(0x08) && isDate(0x18);
    };
    QList<Entry> entries;
    for (qsizetype at = 0; at + EntrySize <= bytes.size(); at += EntrySize) {
        const QByteArray e = bytes.mid(at, EntrySize);
        m_isSound = m_isSound && (!(number<quint16>(e, 0) & IsThere) || isPlausible(e));
        const QDate day{number<quint16>(e, 0x1E), uchar(e[0x1D]), uchar(e[0x1C])};
        const QTime time{uchar(e[0x1B]), uchar(e[0x1A]), uchar(e[0x19])};
        const QDateTime changed(day, time, QTimeZone::fromSecondsAheadOfUtc(9 * 3600));        // the console keeps Japanese time
        entries << Entry{number<quint16>(e, 0), number<quint32>(e, 4), number<quint32>(e, 0x10), QString::fromLatin1(e.mid(0x40, 32).constData()), changed};
    }
    return entries;
}

std::optional<QList<CardSave>> CardImage::saves(const QString &code) const {
    QList<CardSave> found;
    const QList<Entry> self = m_isSound ? folder(m_root, 1) : QList<Entry>();           // the root's first entry says how many there are
    if (self.isEmpty() || !(self.first().mode & IsFolder) || self.first().size > MostFiles)
        return {};
    for (const Entry &save : folder(m_root, self.first().size)) {
        if (!(save.mode & IsThere) || !(save.mode & IsFolder) || !save.name.startsWith(code) || save.name.contains(u'/'))
            continue;
        CardSave whole{save.name, {}};
        m_isSound = m_isSound && save.size <= MostFiles;
        for (const Entry &file : m_isSound ? folder(save.first, save.size) : QList<Entry>()) {
            if (!(file.mode & IsThere) || !(file.mode & IsFile) || file.name.contains(u'/'))
                continue;
            m_isSound = m_isSound && file.size <= m_image.size();
            whole.files << CardFile{file.name, file.changed, m_isSound && file.size ? chain(file.first, file.size) : QByteArray()};
        }
        found << whole;
    }
    return m_isSound ? std::optional(found) : std::nullopt;
}
