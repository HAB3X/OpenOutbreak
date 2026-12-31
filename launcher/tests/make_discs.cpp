// make_discs FOLDER: files for the lists of events that are not what the launcher can play.
#include "made_discs.h"

#include <QDir>
#include <QFile>

// A disc that says it is as large as the real one
static QByteArray cutOff() {
    QByteArray image = gameDisc("SLPM_654.28");
    put(image, 16 * Sector + 80, 4'698'767'360 / Sector);
    return image;
}

int main(int count, char **arguments) {
    if (count != 2)
        return 2;
    const QDir folder(QString::fromLocal8Bit(arguments[1]));
    const QList<Made> files{{"american.iso", gameDisc("SLUS_207.65")}, {"european2.iso", gameDisc("SLES_533.19")}, {"changed.iso", gameDisc("SLPM_654.28")},
                            {"another-game.iso", gameDisc("SLPM_123.45")}, {"cut-off.iso", cutOff()},
                            {"no-disc.iso", QByteArray(100000, 'x')}, {"no-card.ps2", "hello"}, {"alone.cue", "FILE \"gone.bin\" BINARY\n"}};
    for (const Made &made : files) {
        QFile file(folder.filePath(QString::fromLatin1(made.name)));
        if (!file.open(QIODevice::WriteOnly) || file.write(made.bytes) != made.bytes.size())
            return 1;
        if (made.name == "cut-off.iso" && !file.resize(1'900'000'000))          // takes no room on the disk
            return 1;
    }
    return 0;
}
