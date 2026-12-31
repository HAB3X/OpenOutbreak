// make_cards CARD FOLDER: memory cards for the lists, made from a real one. They are written without the check bytes after each page, as some
// programs do: file2.ps2 has a save of File 2, both.ps2 one of each game, no-main-file.ps2 a save that has lost its main file, copied-page.ps2
// (with check bytes) a page of the save in another's place.
#include "made_saves.h"

#include <QDir>
#include <QFile>

namespace {
constexpr int Page = 512, Step = 528, Entry = 512, Cluster = 1024;
constexpr quint32 InUse = 0x80000000u, Last = 0xFFFFFFFFu;

struct Card {
    QByteArray bytes;             // without check bytes
    quint32 number(qsizetype at) const { return qFromLittleEndian<quint32>(bytes.constData() + at); }
    void put(qsizetype at, quint32 value) { qToLittleEndian(value, bytes.data() + at); }
    qsizetype data(quint32 cluster) const { return (qsizetype(cluster) + number(0x34)) * Cluster; }
    qsizetype next(quint32 cluster) const { return qsizetype(number(qsizetype(number(0x50)) * Cluster + cluster / 256 * 4)) * Cluster + cluster % 256 * 4; }

    // A folder with one file in clusters that nothing uses, and its line in the root's third or fourth place
    void add(int line, const QByteArray &name, const QByteArray &file, quint32 from) {
        const auto entry = [this](qsizetype at, quint16 mode, quint32 size, quint32 first, const QByteArray &called) {
            bytes.replace(at, Entry, QByteArray(Entry, '\0'));
            qToLittleEndian(mode, bytes.data() + at);
            put(at + 4, size);
            put(at + 0x10, first);
            bytes.replace(at + 0x40, called.size(), called);
        };
        const quint32 clusters = quint32((file.size() + Cluster - 1) / Cluster);
        entry(line < 4 ? data(2) + (line - 2) * Entry : 0, 0x8427, 3, from, name);
        entry(data(from), 0x8427, 0, 0, ".");
        entry(data(from) + Entry, 0x8427, 0, 0, "..");
        entry(data(from + 1), 0x8417, quint32(file.size()), from + 2, name);
        put(next(from), InUse | (from + 1));
        put(next(from + 1), Last);
        for (quint32 i = 0; i < clusters; i++)
            put(next(from + 2 + i), i + 1 == clusters ? Last : InUse | (from + 3 + i));
        bytes.replace(data(from + 2), file.size(), file);
        put(data(0) + 4, quint32(line + 1));
    }
};
}

int main(int count, char **arguments) {
    if (count != 3)
        return 2;
    QFile source(QString::fromLocal8Bit(arguments[1]));
    if (!source.open(QIODevice::ReadOnly))
        return 1;
    const QByteArray whole = source.readAll();
    const QDir folder(QString::fromLocal8Bit(arguments[2]));
    const auto write = [&folder](const char *name, const QByteArray &bytes) {
        QFile file(folder.filePath(QLatin1String(name)));
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    Card card;
    for (qsizetype at = 0; at < whole.size(); at += Step)
        card.bytes += whole.mid(at, Page);
    constexpr quint32 Free = 6000;                          // far behind what the real card uses
    Card file2 = card, both = card, empty = card;
    file2.add(2, "BISLPM-65692OB2", savedFile2(), Free);
    both.add(3, "BISLPM-65692OB2", savedFile2(), Free);
    empty.add(2, "BISLPM-65428NETBIO", "an icon", Free);
    empty.bytes.replace(empty.data(Free + 1) + 0x40, 18, QByteArray("icon00.ico").leftJustified(18, '\0'));
    QByteArray copied = whole;
    qsizetype page = 0;                                     // the first of the save's main file: it starts with the game's mark
    while (page < whole.size() && whole.mid(page, 2) != QByteArray("\x56\x67"))
        page += Step;
    const QByteArray other = whole.mid(page + 20 * Step, Step);
    if (other.size() != Step || other == whole.mid(page + 10 * Step, Step))
        return 1;                                           // a copy that changes nothing would test nothing
    copied.replace(page + 10 * Step, Step, other);
    return write("file2.ps2", file2.bytes) && write("both.ps2", both.bytes) && write("no-main-file.ps2", empty.bytes) && write("copied-page.ps2", copied) ? 0 : 1;
}
