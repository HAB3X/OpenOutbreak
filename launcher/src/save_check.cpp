#include "save_check.h"

#include <QCryptographicHash>
#include <QtEndian>

#include <algorithm>

namespace {
constexpr char File1[] = "BISLPM-65428", File2[] = "BISLPM-65692";

quint16 word(const QByteArray &bytes, qsizetype place) { return qFromLittleEndian<quint16>(bytes.constData() + place); }

// The game changes each 2-byte word of a save with a key that moves on after every word, and writes down the sum of the plain ones
bool sumFits(const QByteArray &bytes, qsizetype start, qsizetype headSize, qsizetype words) {
    if (bytes.size() < start + headSize + 2 * words)
        return false;
    quint32 key = word(bytes, start + 2);
    quint16 sum = 0;
    for (qsizetype i = 0; i < words; i++) {
        sum += word(bytes, start + headSize + 2 * i) ^ quint16(key);
        key = std::max<quint32>(key, 1) * 0xB0 % 0xFF53;
    }
    return sum == word(bytes, start + 4);
}

// File 1's save is one block with a mark in front
bool isSoundFile1(const QByteArray &bytes) {
    constexpr quint16 Mark = 0x6756;
    constexpr qsizetype Size = 0x3FCC8, Words = 130652;
    return bytes.size() == Size && word(bytes, 0) == Mark && sumFits(bytes, 0, 8, Words);
}

// File 2's has three: options and records, the game left part way, and the update. The first is always written; another may never have been.
bool isSoundFile2(const QByteArray &bytes) {
    struct Part { qsizetype start, size; };
    constexpr Part parts[] = {{0, 0x2030}, {0x2030, 0x84D0}, {0xA500, 0x10050}};
    return std::all_of(std::begin(parts), std::end(parts), [&bytes](const Part &part) {
        const QByteArrayView all = QByteArrayView(bytes).sliced(std::min(part.start, bytes.size())).first(std::clamp<qsizetype>(bytes.size() - part.start, 0, part.size));
        const bool isUnused = part.start > 0 && all.size() == part.size && std::all_of(all.begin(), all.end(), [](char c) { return c == 0; });
        return isUnused || sumFits(bytes, part.start, 16, (part.size - 16) / 2);
    });
}

// What the PS2's card screen shows for File 1's save. A translation by fans changes the title and nothing else.
bool isSoundIcon1(const CardFile &file) {
    constexpr qsizetype Title = 0xC0, TitleSize = 0x44;
    if (file.name == QLatin1String("icon.sys")) {
        if (file.bytes.size() != 964)
            return false;
        const QByteArray title = file.bytes.mid(Title, TitleSize);
        if (QCryptographicHash::hash(title, QCryptographicHash::Sha1).toHex() != "28ca6d4ad1ea1b05893a94b34527273e4160ec06") {
            // Latin letters only, in one byte or in the wide form of two, then nothing but zeros
            qsizetype at = 0;
            while (at < title.size() && title[at])
                if (const uchar c = uchar(title[at]); c >= 0x20 && c < 0x7F)
                    at++;
                else if ((c == 0x81 || c == 0x82) && at + 1 < title.size() && uchar(title[at + 1]) >= 0x40)
                    at += 2;
                else
                    return false;
            if (title.mid(at).count('\0') != title.size() - at)
                return false;
        }
        QByteArray rest = file.bytes;
        rest.replace(Title, TitleSize, QByteArray(TitleSize, '\0'));
        return QCryptographicHash::hash(rest, QCryptographicHash::Sha1).toHex() == "2412d144413e7993ef69e8f008c1651c6e47ffe0";
    }
    const QByteArray sum = QCryptographicHash::hash(file.bytes, QCryptographicHash::Sha1).toHex();
    return (file.name == QLatin1String("icon00.ico") && sum == "b961b6603cca3456a99e91f7cf0973940e72906c") || (file.name == QLatin1String("icon01.ico") && sum == "7dde044e95f539a3ee68688eed39a606730393da");
}
}

SaveVerdict judge(const CardSave &save) {
    const auto main = std::find_if(save.files.begin(), save.files.end(), [&save](const CardFile &file) { return file.name == save.name; });
    if (main == save.files.end())
        return SaveVerdict::NotASave;
    const bool isFile1 = save.name.startsWith(QLatin1String(File1));
    bool isSound = isFile1 ? isSoundFile1(main->bytes) : save.name.startsWith(QLatin1String(File2)) && isSoundFile2(main->bytes);
    for (const CardFile &file : save.files)
        isSound = isSound && (&file == &*main || (isFile1 ? isSoundIcon1(file) : !file.bytes.isEmpty()));
    return isSound ? SaveVerdict::Sound : SaveVerdict::Damaged;
}
