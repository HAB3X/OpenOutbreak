// What of the player's disc a mod can take the place of: its textures, by the sum that packs name them by (drawing/texture_name.h), and its characters, by
// their skeletons. Reading a whole disc for this takes some seconds, so it is kept in a file.
#pragma once

#include <QByteArray>
#include <QList>
#include <QSet>
#include <QString>

#include <functional>
#include <optional>

struct DiscCharacter {
    QString file;                  // P05_00.NBD
    QByteArray skeleton;           // the whole of it, as in the file
};

struct DiscContents {
    QSet<quint64> textures;
    QList<DiscCharacter> characters;
};

// `kept`: the file for the next time; `mark` changes when the image does. `goesOn` is told how far
// it is, 0 to 1, and stops it when it answers false. Nothing then, and when the image cannot be read.
std::optional<DiscContents> contentsOf(const QString &image, const QString &kept, const QString &mark, const std::function<bool(double)> &goesOn);

// The packing of the game's files. Nothing when the data is cut off or grows past `most`. `hasEnd`: when given, data without its end mark counts too, and this says so.
std::optional<QByteArray> unpackGameFile(QByteArrayView packed, qsizetype most = 4 << 20, bool *hasEnd = nullptr);
// The same form, without making anything smaller.
QByteArray packGameFile(QByteArrayView plain);
// The sums of all pictures in one file's TIM2 parts. False when a part does not fit the file.
bool texturesIn(const QByteArray &tim2, QSet<quint64> *sums, int *count = nullptr);
