#include "disc_image.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtEndian>

#include <algorithm>

namespace {
constexpr qint64 Sector = 2048;
constexpr int DeepestFolder = 8;                 // ISO 9660 allows no more; a damaged image could lead in circles
constexpr qint64 LargestFolder = 1 << 20;

quint32 number(const QByteArray &bytes, qsizetype at) {
    return at + 4 <= bytes.size() ? qFromLittleEndian<quint32>(bytes.constData() + at) : 0;
}

QString binOfCue(const QString &cue) {
    QFile file(cue);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    static const QRegularExpression line(QStringLiteral(R"re(^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY)re"),
                                         QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    const auto match = line.match(QString::fromUtf8(file.read(1 << 16)));
    const QString name = match.captured(1) + match.captured(2);
    const QString bin = QFileInfo(cue).dir().filePath(name);
    return !name.isEmpty() && QFileInfo(bin).isFile() ? bin : QString();
}
}

DiscImage::DiscImage(const QString &path) {
    QString image = path;
    if (!QFileInfo::exists(path)) {
        m_fault = Gone;
        return;
    }
    if (QFileInfo(path).isDir()) {
        m_fault = Folder;
        return;
    }
    if (path.endsWith(QLatin1String(".cue"), Qt::CaseInsensitive)) {
        image = binOfCue(path);
        if (image.isEmpty()) {
            m_fault = NoBinFile;
            return;
        }
    }
    m_file.setFileName(image);
    if (!m_file.open(QIODevice::ReadOnly)) {
        m_fault = Unreadable;
        return;
    }
    // Sectors as a drive reads them, 2,352 bytes with marks around the 2,048, all start with these 12
    if (readAt(0, 12) == QByteArray::fromHex("00ffffffffffffffffffff00")) {
        m_fault = RawSectors;
        return;
    }
    const QByteArray volume = readAt(16 * Sector, Sector);
    if (volume.mid(1, 5) != "CD001") {
        m_fault = NotADisc;
        return;
    }
    m_promised = number(volume, 80) * Sector;
    m_rootPlace = number(volume, 156 + 2) * Sector;
    m_rootSize = number(volume, 156 + 10);
}

QByteArray DiscImage::readAt(qint64 place, qint64 size) { return m_file.seek(place) ? m_file.read(size) : QByteArray(); }

QByteArray DiscImage::read(const DiscFile &file, qint64 most) { return readAt(file.start, most < 0 ? file.size : std::min(most, file.size)); }

void DiscImage::walk(qint64 place, qint64 size, const QString &above, int depth, QList<DiscFile> &found) {
    if (depth > DeepestFolder || size > LargestFolder)
        return;
    const QByteArray folder = readAt(place, size);
    // Each entry starts with its own length and never crosses a sector; a 0 fills the rest of one up
    for (qint64 sector = 0; sector < folder.size(); sector += Sector) {
        const qint64 end = std::min<qint64>(sector + Sector, folder.size());
        for (qint64 at = sector; at + 33 < end && folder[at]; at += uchar(folder[at])) {
            const QByteArray name = folder.mid(at + 33, uchar(folder[at + 32]));
            if (name == QByteArray(1, '\0') || name == "\1")           // the folder itself and the one above
                continue;
            const DiscFile entry{above + QString::fromLatin1(name.split(';').first()), number(folder, at + 2) * Sector, number(folder, at + 10)};
            if (folder[at + 25] & 2)
                walk(entry.start, entry.size, entry.path + u'/', depth + 1, found);
            else
                found << entry;
        }
    }
}

QList<DiscFile> DiscImage::files() {
    QList<DiscFile> found;
    if (m_fault == None)
        walk(m_rootPlace, m_rootSize, {}, 0, found);
    std::sort(found.begin(), found.end(), [](const DiscFile &a, const DiscFile &b) { return a.start < b.start; });
    return found;
}

// An archive has its members' places and sizes first, then where the list of their names is: 48 bytes each, 32 of them the name. Some
// archives keep that last address just before the first member instead.
QList<DiscFile> DiscImage::members(const DiscFile &archive) {
    enum { NameRow = 48, NameSize = 32, MostMembers = 1 << 16 };
    const QByteArray head = readAt(archive.start, 8);
    const quint32 count = number(head, 4);
    if (!head.startsWith("AFS") || count == 0 || count > MostMembers)
        return {};
    const QByteArray table = readAt(archive.start + 8, 8 * (qint64(count) + 1));
    quint32 namesAt = number(table, 8 * count);
    if (!namesAt)
        namesAt = number(readAt(archive.start + number(table, 0) - 8, 4), 0);
    const QByteArray names = readAt(archive.start + namesAt, qint64(count) * NameRow);
    QList<DiscFile> all;
    for (quint32 i = 0; i < count; i++)
        all << DiscFile{archive.path + u'/' + QLatin1String(names.mid(i * NameRow, NameSize).constData()), archive.start + number(table, 8 * i), number(table, 8 * i + 4)};
    return all;
}

std::optional<DiscFile> DiscImage::findMember(const DiscFile &archive, const QString &name) {
    for (const DiscFile &file : members(archive))
        if (file.path.section(u'/', -1).compare(name, Qt::CaseInsensitive) == 0)
            return file;
    return {};
}

void DiscImage::open(const DiscFile &file, int depth, QList<DiscFile> &found) {
    const QList<DiscFile> inside = depth < DeepestFolder ? members(file) : QList<DiscFile>();
    if (inside.isEmpty())
        found << file;
    for (const DiscFile &member : inside)
        open(member, depth + 1, found);
}

QList<DiscFile> DiscImage::membersOfAll() {
    QList<DiscFile> found;
    for (const DiscFile &file : files())
        open(file, 0, found);
    return found;
}

std::optional<DiscFile> DiscImage::find(const QString &path) {
    const QList<DiscFile> all = files();
    for (const DiscFile &file : all) {
        if (path.compare(file.path, Qt::CaseInsensitive) == 0)
            return file;
        if (!path.startsWith(file.path + u'/', Qt::CaseInsensitive))
            continue;
        std::optional<DiscFile> here = file;
        for (const QString &member : path.mid(file.path.size() + 1).split(u'/'))
            if (here)
                here = findMember(*here, member);
        return here;
    }
    return {};
}
