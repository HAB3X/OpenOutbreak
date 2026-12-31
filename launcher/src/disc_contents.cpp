#include "disc_contents.h"

#include "../../drawing/decode.h"
#include "../../drawing/texture_name.h"
#include "disc_image.h"
#include "model_check.h"

#include <QDataStream>
#include <QFile>
#include <QtEndian>

namespace {
constexpr quint32 KeptVersion = 1;
constexpr qint64 LargestFile = 8 << 20;

quint32 number(QByteArrayView bytes, qsizetype at) { return at + 4 <= bytes.size() ? qFromLittleEndian<quint32>(bytes.constData() + at) : 0; }
quint16 small(QByteArrayView bytes, qsizetype at) { return at + 2 <= bytes.size() ? qFromLittleEndian<quint16>(bytes.constData() + at) : 0; }

std::optional<DiscContents> readKept(const QString &path, const QString &mark) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QDataStream in(&file);
    quint32 version = 0;
    QString of;
    DiscContents contents;
    in >> version >> of;
    if (version != KeptVersion || of != mark)
        return {};
    qsizetype characters = 0;
    in >> contents.textures >> characters;
    for (qsizetype i = 0; i < characters && in.status() == QDataStream::Ok; i++) {
        DiscCharacter one;
        in >> one.file >> one.skeleton;
        contents.characters << one;
    }
    return in.status() == QDataStream::Ok ? std::optional(contents) : std::nullopt;
}

void keep(const QString &path, const QString &mark, const DiscContents &contents) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return;                                            // it is read from the disc again the next time
    QDataStream out(&file);
    out << KeptVersion << mark << contents.textures << qsizetype(contents.characters.size());
    for (const DiscCharacter &one : contents.characters)
        out << one.file << one.skeleton;
}
}

// Words of 16 bits: one whose bits say which of the next 16 are plain. The others copy: 5 bits how many, 11 bits from how far back, 0 back for zeros. A count
// of 0 stands before a longer one, and 0 and 0 end it.
std::optional<QByteArray> unpackGameFile(QByteArrayView packed, qsizetype most, bool *hasEnd) {
    QByteArray out;
    qsizetype at = 0;
    const auto next = [&](quint16 *word) {
        *word = small(packed, at);
        at += 2;
        return at <= packed.size();
    };
    if (hasEnd)
        *hasEnd = false;
    const auto cutOff = [&] { return hasEnd ? std::optional(out) : std::nullopt; };
    for (quint16 plain; next(&plain);)
        for (int bit = 15; bit >= 0; bit--) {
            quint16 word;
            if (!next(&word))
                return cutOff();
            if (!(plain >> bit & 1)) {
                out.append(reinterpret_cast<const char *>(&word), 2);
                continue;
            }
            quint16 count = word >> 11;
            const qsizetype back = word & 0x7FF;
            if (!count && !next(&count))
                return cutOff();
            if (!count && !back) {
                if (hasEnd)
                    *hasEnd = true;
                return out;
            }
            if (2 * back > out.size() || out.size() + 2 * count > most)
                return {};
            for (int i = 0; i < count; i++)
                out.append(back ? out.mid(out.size() - 2 * back, 2) : QByteArray(2, '\0'));
        }
    return cutOff();
}

QByteArray packGameFile(QByteArrayView plain) {
    constexpr int GroupBytes = 32;
    QByteArray out;
    qsizetype at = 0;
    for (; plain.size() - at >= GroupBytes; at += GroupBytes)
        out.append(QByteArray(2, '\0')).append(plain.sliced(at, GroupBytes));
    QByteArray last = plain.sliced(at).toByteArray();
    last.append(QByteArray(last.size() % 2, '\0'));
    const quint16 end = quint16(0x8000 >> last.size() / 2);
    return out.append(reinterpret_cast<const char *>(&end), 2).append(last).append(QByteArray(4, '\0'));
}

bool texturesIn(const QByteArray &tim2, QSet<quint64> *sums, int *count) {
    static const QByteArray noColours(1024, '\0');
    for (qsizetype at = tim2.indexOf("TIM2"); at >= 0; at = tim2.indexOf("TIM2", at)) {
        const int pictures = small(tim2, at + 6);
        at += tim2.size() > at + 5 && tim2[at + 5] ? 128 : 16;
        for (int i = 0; i < pictures; i++) {
            const qint64 size = number(tim2, at), dots = number(tim2, at + 8), head = small(tim2, at + 12);
            const int kind = at + 20 <= tim2.size() ? tim2[at + 19] : 0, width = small(tim2, at + 20), height = small(tim2, at + 22);
            if (size <= 0 || at + size > tim2.size() || head + dots > size)
                return false;
            const int format = kind == 4 ? FORMAT_4 : kind == 5 ? FORMAT_8 : FORMAT_32;
            TextureName name;
            if (format != FORMAT_32 && texture_bytes(format, width, height) <= dots &&
                texture_name(format, width, height, reinterpret_cast<const uint8_t *>(tim2.constData() + at + head), reinterpret_cast<const uint8_t *>(noColours.constData()), &name))
                sums->insert(name.dots);
            if (count)
                ++*count;
            at += size;
        }
    }
    return true;
}

std::optional<DiscContents> contentsOf(const QString &image, const QString &kept, const QString &mark, const std::function<bool(double)> &goesOn) {
    if (auto known = readKept(kept, mark))
        return known;
    DiscImage disc(image);
    if (disc.fault() != DiscImage::None)
        return {};
    DiscContents contents;
    const QList<DiscFile> all = disc.membersOfAll();
    for (qsizetype i = 0; i < all.size(); i++) {
        const DiscFile &file = all[i];
        const QString kind = file.path.section(u'.', -1).toLower(), name = file.path.section(u'/', -1).toUpper();
        if (file.size > LargestFile || !QStringList{"nbd", "sld", "tm2", "tex"}.contains(kind))
            continue;
        if (!goesOn(double(i) / double(all.size())))
            return {};
        const QByteArray bytes = disc.read(file);
        if (kind == QLatin1String("nbd")) {
            const Bundle bundle = readBundle(bytes);
            for (const QByteArray &texture : bundle.textures)
                texturesIn(texture, &contents.textures);
            if (!bundle.skeleton.isEmpty() && (name.startsWith(u'P') || name.startsWith(u'N')))
                contents.characters << DiscCharacter{name, bundle.skeleton};
        } else if (bytes.first(std::min<qsizetype>(16, bytes.size())).contains("TIM2")) {
            texturesIn(bytes.startsWith("TIM2") ? bytes : unpackGameFile(bytes).value_or(QByteArray()), &contents.textures);
        } else {
            texturesIn(bytes, &contents.textures);
        }
    }
    keep(kept, mark, contents);
    return contents;
}
