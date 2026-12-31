// A save of File 2 as the game writes one, with its third part never used: there is no real one to test with.
#pragma once

#include <QByteArray>
#include <QtEndian>

#include <algorithm>

inline QByteArray savedFile2() {
    QByteArray bytes(0x1A550, '\0');
    const auto put16 = [&bytes](qsizetype at, quint16 value) { qToLittleEndian(value, bytes.data() + at); };
    struct Part { qsizetype start, size; };
    for (const Part &part : {Part{0, 0x2030}, Part{0x2030, 0x84D0}}) {
        quint32 key = 0x1234;
        quint16 sum = 0;
        put16(part.start + 2, quint16(key));
        for (qsizetype at = part.start + 16; at < part.start + part.size; at += 2) {
            const quint16 plain = quint16(at * 7);
            sum += plain;
            put16(at, plain ^ quint16(key));
            key = std::max<quint32>(key, 1) * 0xB0 % 0xFF53;
        }
        put16(part.start + 4, sum);
    }
    return bytes;
}
