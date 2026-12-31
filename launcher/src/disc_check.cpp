#include "disc_check.h"

#include "disc_image.h"

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QHash>

namespace {
constexpr qint64 Piece = 1 << 22;
constexpr int TellEvery = 50;            // milliseconds

struct Expected { qint64 size; QByteArray sha1; };

QHash<QString, Expected> listOf(const QString &serial) {
    QFile list(QStringLiteral(":/discs/%1.tsv").arg(serial));
    QHash<QString, Expected> files;
    if (!list.open(QIODevice::ReadOnly))
        qFatal("no list of checksums for %s", qPrintable(serial));
    while (!list.atEnd()) {
        const QList<QByteArray> row = list.readLine().trimmed().split('\t');
        if (row.size() == 3 && !row[0].startsWith('#'))
            files.insert(QString::fromLatin1(row[0]), {row[1].toLongLong(), row[2]});
    }
    return files;
}
}

DiscCheck::DiscCheck(const QString &path, const QString &serial, QObject *parent)
    : QThread(parent), m_path(path), m_serial(QString(serial).replace(u'\u2011', u'-')) {}

DiscCheck::~DiscCheck() {
    requestInterruption();
    wait();
}

void DiscCheck::run() {
    DiscImage image(m_path);
    QHash<QString, Expected> expected = listOf(m_serial);
    qint64 all = 0, done = 0;
    for (const Expected &file : std::as_const(expected))
        all += file.size;
    m_result = image.fault() == DiscImage::None ? Whole : Unreadable;
    QElapsedTimer since;
    since.start();
    for (const DiscFile &file : image.files()) {
        const auto wanted = expected.constFind(file.path);
        if (wanted == expected.constEnd() || wanted->size != file.size)
            continue;                                      // stays in the list, or is no file of the disc
        QCryptographicHash sum(QCryptographicHash::Sha1);
        for (qint64 at = 0; at < file.size; at += Piece) {
            if (isInterruptionRequested()) {
                m_result = Stopped;
                return;
            }
            const qint64 size = std::min(Piece, file.size - at);
            const QByteArray bytes = image.read({file.path, file.start + at, size});
            if (bytes.size() != size) {
                m_result = Unreadable;
                return;
            }
            sum.addData(bytes);
            done += size;
            if (since.elapsed() >= TellEvery) {
                emit progressed(done, all);
                since.restart();
            }
        }
        if (sum.result().toHex() == wanted->sha1)
            expected.erase(wanted);
    }
    m_differing = expected.keys();
    m_differing.sort();
    if (m_result == Whole && !m_differing.isEmpty())
        m_result = Different;
    emit progressed(all, all);
}
