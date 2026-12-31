// make_mods DISC DISC_2 FOLDER: mods for the lists, with nothing of other people in them. "Made Pack" has flat coloured pictures under the names of three textures of the
// disc, one of them as PNG, a damaged PNG under the name of a fourth, two under names of none, and a program that nobody may start; "Small Pack" has one of
// the three in another colour, notes.txt has nothing of the game, and one.dds is a picture alone; "Third Pack" has another
// texture of File 1 and "Second Pack" one of File 2; "friend.nbd" is a character of the disc itself under another name.
#include "disc_contents.h"
#include "disc_image.h"

#include "../../drawing/decode.h"
#include "../../drawing/texture_name.h"

#include <QBuffer>
#include <QDir>
#include <QImage>
#include <QtEndian>

namespace {
bool write(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

// 256 by 256 dots of one colour, packed as DXT5, with every smaller copy
QByteArray flatPicture(quint16 colour) {
    QByteArray made(128, '\0');
    const auto put = [&made](int at, quint32 value) { qToLittleEndian(value, made.data() + at); };
    made.replace(0, 4, "DDS ");
    put(4, 124), put(12, 256), put(16, 256), put(28, 9), put(76, 32), put(80, 4);
    made.replace(84, 4, "DXT5");
    QByteArray block(16, '\0');
    block[0] = block[1] = char(255);
    qToLittleEndian(colour, block.data() + 8);
    qToLittleEndian(colour, block.data() + 10);
    for (int size = 256; size > 0; size /= 2)
        made += block.repeated(std::max(1, size / 4) * std::max(1, size / 4));
    return made;
}

// The game's own name for the only picture of a packed file
QString nameOf(const QByteArray &tim2) {
    const auto number = [&tim2](int at) { return qFromLittleEndian<quint32>(tim2.constData() + at); };
    const int at = tim2[5] ? 128 : 16;
    const qsizetype head = number(at + 12) & 0xFFFF, dots = number(at + 8);
    const int format = tim2[at + 19] == 4 ? FORMAT_4 : FORMAT_8, width = int(number(at + 20) & 0xFFFF), height = int(number(at + 20) >> 16);
    QByteArray palette = tim2.mid(at + head + dots, format == FORMAT_4 ? 64 : 1024);
    for (qsizetype i = 3; i < palette.size(); i += 4) {                  // as the game brings them from 0 to 255 down to 0 to 128
        const int alpha = uchar(palette[i]);
        palette[i] = char(alpha == 255 ? 128 : alpha ? std::max(1, alpha / 2) : 0);
    }
    TextureName name;
    const auto *bytes = reinterpret_cast<const uint8_t *>(tim2.constData());
    if (!texture_name(format, width, height, bytes + at + head, reinterpret_cast<const uint8_t *>(palette.constData()), &name))
        return {};
    return QStringLiteral("%1-%2-%3").arg(name.dots, 0, 16).arg(name.colours, 0, 16).arg(name.form, 8, 16, QLatin1Char('0'));
}
}

int main(int count, char **arguments) {
    if (count != 4)
        return 2;
    DiscImage disc(QString::fromLocal8Bit(arguments[1]));
    const QString folder = QString::fromLocal8Bit(arguments[3]) + u'/', pack = folder + QStringLiteral("Made Pack/SLPM-65428/replacements/");
    bool good = true;
    QImage blue(256, 256, QImage::Format_RGBA8888);
    blue.fill(Qt::blue);
    QByteArray png;
    QBuffer buffer(&png);
    blue.save(&buffer, "PNG");
    for (int i = 0; i < 4; i++) {
        const auto file = disc.find(QStringLiteral("NETBIO00.DAT/r001.afs/r001_%1.sld").arg(QStringList{"463", "d95", "615", "d07"}[i]));
        const auto picture = file ? unpackGameFile(disc.read(*file)) : std::nullopt;
        if (i == 0 && picture)
            good = write(folder + QStringLiteral("Small Pack/") + nameOf(*picture) + QStringLiteral(".dds"), flatPicture(0x07FF));
        good = good && picture && write(pack + nameOf(*picture) + (i < 2 ? QStringLiteral(".dds") : QStringLiteral(".png")), i < 2 ? flatPicture(quint16(0xF800 >> 5 * i)) : i == 2 ? png : png.first(png.size() / 2));
    }
    good = good && write(pack + QStringLiteral("1111111111111111-2222222222222222-00005dd4.dds"), flatPicture(0xFFFF)) &&
           write(pack + QStringLiteral("3333333333333333-4444444444444444-00005dd4.dds"), flatPicture(0xFFFF)) && write(folder + QStringLiteral("Made Pack/program.exe"), "MZ") && write(folder + QStringLiteral("notes.txt"), "a shopping list") && write(folder + QStringLiteral("one.dds"), flatPicture(0xFFFF));
    const auto alone = [&folder](DiscImage &of, const QString &file, const QString &pack, quint16 colour) {
        const auto found = of.find(file);
        const auto picture = found ? unpackGameFile(of.read(*found)) : std::nullopt;
        return picture && write(folder + pack + nameOf(*picture) + QStringLiteral(".dds"), flatPicture(colour));
    };
    DiscImage second(QString::fromLocal8Bit(arguments[2]));
    good = good && alone(disc, QStringLiteral("NETBIO00.DAT/r001.afs/r001_402.sld"), QStringLiteral("Third Pack/"), 0xFFE0) &&
           (second.fault() != DiscImage::None || alone(second, QStringLiteral("NETBIO00.DAT/r006.afs/r006_g52.sld"), QStringLiteral("Second Pack/SLPM-65692/replacements/"), 0x07E0));
    const auto file = disc.find(QStringLiteral("NETBIO00.DAT/romdata.afs/P05_00.NBD"));
    return good && file && write(folder + QStringLiteral("friend.nbd"), disc.read(*file)) ? 0 : 1;
}
