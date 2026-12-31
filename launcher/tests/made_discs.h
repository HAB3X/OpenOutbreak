// Small disc images for the tests: the least that an ISO 9660 image needs, with the names a PS2 disc has.
#pragma once

#include <QByteArray>
#include <QList>
#include <QtEndian>

inline constexpr int Sector = 2048;

inline void put(QByteArray &to, qsizetype at, quint32 value) { qToLittleEndian(value, to.data() + at); }

struct Made { QByteArray name, bytes; };

// The least of an ISO 9660 image: its description in sector 16, one folder in 17, then the files
inline QByteArray discOf(const QList<Made> &files) {
    QByteArray image(18 * Sector, '\0'), folder;
    for (const Made &file : files) {
        const qsizetype place = image.size() / Sector;
        QByteArray row(33 + file.name.size() + (file.name.size() + 1) % 2, '\0');
        row[0] = char(row.size());
        put(row, 2, quint32(place));
        put(row, 10, quint32(file.bytes.size()));
        row[32] = char(file.name.size());
        row.replace(33, file.name.size(), file.name);
        folder += row;
        image += file.bytes + QByteArray((Sector - file.bytes.size() % Sector) % Sector, '\0');
    }
    image.replace(16 * Sector + 1, 5, "CD001");
    put(image, 16 * Sector + 80, quint32(image.size() / Sector));
    put(image, 16 * Sector + 156 + 2, 17);
    put(image, 16 * Sector + 156 + 10, Sector);
    image.replace(17 * Sector, folder.size(), folder);
    return image;
}

inline QByteArray gameDisc(const QByteArray &program) {
    return discOf({{"SYSTEM.CNF;1", "BOOT2 = cdrom0:\\" + program + ";1\r\nVER = 1.00\r\n"}, {program + ";1", "not the real one"}});
}
