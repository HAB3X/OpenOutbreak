#include "mod_adder.h"

#include "../../drawing/pack_picture.h"
#include "../../drawing/packed_picture.h"
#include "../../drawing/texture_name.h"
#include "archive.h"
#include "disc_contents.h"
#include "model_check.h"

#include <QCollator>
#include <QCryptographicHash>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QThreadPool>
#include <QUuid>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <tuple>

namespace {
constexpr double Looking = 0.3, Unpacked = 0.6;           // so far is the bar when that is done
constexpr int MostFiles = 60000;
constexpr int LargestSide = 8192, AtOnce = 4;                 // of a PNG file, which is unpacked in memory; and how many of them together
constexpr qint64 LargestPicture = 400ll << 20, LargestModel = 8ll << 20, RoomToSpare = 1ll << 30;

const QString damagedCharacter = QStringLiteral("Damaged Character File"), unsupported = QStringLiteral("Unsupported Mod"), nothingFits = QStringLiteral("Nothing in it belongs to Outbreak."), damaged = QStringLiteral("Damaged Archive"),
              unfinished = QStringLiteral("Download Not Finished"), noSpace = QStringLiteral("Not Enough Space"), notAdded = QStringLiteral("Couldn\u2019t Add Mod");

QString ending(const QString &path) { return QFileInfo(path).suffix().toLower(); }
bool isArchive(const QString &path) { return QStringList{"zip", "7z", "rar"}.contains(ending(path)); }
bool isUnfinished(const QString &path) { return QStringList{"download", "crdownload", "part", "partial", "opdownload"}.contains(ending(path)); }
QString withoutEnding(const QString &path) { return QFileInfo(path).completeBaseName(); }

bool isPicture(const QString &path) { return ending(path) == QLatin1String("dds") || ending(path) == QLatin1String("png"); }

// Brings a picture into the form the game reads. A PNG file is packed as DXT5, with its smaller copies; one that is packed already is only looked through.
// False when it is no sound picture or cannot be written: the game shows the disc's own then.
bool makeReady(const QString &from, const QString &to, bool mayMove) {
    if (ending(from) == QLatin1String("dds")) {
        const char *fault = nullptr;
        PackedPicture picture = packed_picture_read(QFile::encodeName(from).constData(), &fault);
        packed_picture_free(&picture);
        return !fault && (mayMove ? QFile::rename(from, to) : QFile::copy(from, to));
    }
    QImageReader reader(from, "png");
    const QSize size = reader.size();                      // from its head, before anything is unpacked
    if (!size.isValid() || size.width() > LargestSide || size.height() > LargestSide)
        return false;
    const QImage seen = reader.read().convertToFormat(QImage::Format_RGBA8888);
    if (seen.isNull())
        return false;
    uint32_t bytes = 0;
    const std::unique_ptr<uint8_t, decltype(&std::free)> packed(pack_picture(seen.constBits(), seen.width(), seen.height(), &bytes), &std::free);
    QFile file(to);
    return packed && file.open(QIODevice::WriteOnly) && file.write(reinterpret_cast<const char *>(packed.get()), bytes) == bytes && file.flush();
}

// A sum of a file's first part and its size, which is enough to tell pictures apart
QByteArray startOf(const QString &path) {
    constexpr qint64 Start = 1 << 16;
    QFile file(path);
    QCryptographicHash sum(QCryptographicHash::Sha1);
    if (file.open(QIODevice::ReadOnly))
        sum.addData(file.read(Start) + QByteArray::number(file.size()));
    return sum.result().toHex();
}

// How far two skeletons of the same size are apart, for the order of what a model could replace
double distance(const QByteArray &a, const QByteArray &b) {
    qint64 differing = 0;
    for (qsizetype i = 0; i < a.size(); i++)
        differing += a[i] != b[i];
    return a.size() == b.size() ? double(differing) : 1e12;
}
}

struct ModAdder::Found {
    QList<ArchiveFile> textures, models;
    qint64 size = 0;
    bool isPacked = false;
};

ModAdder::ModAdder(const QString &source, const QString &home, const QList<DiscToMatch> &discs, QObject *parent)
    : QThread(parent), m_source(source), m_home(home), m_discs(discs) {}

ModAdder::~ModAdder() {
    requestInterruption();
    wait();
}

bool ModAdder::isMeant(const QString &path) {
    return (QFileInfo(path).isDir() && !QFileInfo(path).isBundle()) || isArchive(path) || isUnfinished(path) || QStringList{"nbd", "dds", "png"}.contains(ending(path));
}

QString ModAdder::nameOf(const QString &path) {
    const QFileInfo file(path);
    if (isUnfinished(path))
        return nameOf(file.completeBaseName());
    return file.isDir() || !file.suffix().size() || (!isArchive(path) && !isPicture(path) && ending(path) != QLatin1String("nbd")) ? file.fileName() : file.completeBaseName();
}

bool ModAdder::isWholeMod(const QString &path) { return isMeant(path) && !isPicture(path) && !isUnfinished(path); }

bool ModAdder::fail(const QString &title, const QString &words) {
    m_title = title;
    m_words = words;
    return false;
}

void ModAdder::run() {
    m_mod.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_mod.name = m_mod.source = nameOf(m_source);
    if (!QDir().mkpath(ready()))
        fail(notAdded, QStringLiteral("Check disk space and folder permissions."));
    else if (!add(ready()))
        QDir(ready()).removeRecursively();
}

bool ModAdder::add(const QString &folder) {
    Found found;
    if (!look(&found) || !bring(found, folder))
        return false;
    makePreview(folder);
    return !isInterruptionRequested() || fail({});
}

// What could be a texture or a model, by names alone
bool ModAdder::look(Found *found) {
    if (isUnfinished(m_source))
        return fail(unfinished, QStringLiteral("Add it again when the download is complete."));
    if (isPicture(m_source) && !QFileInfo(m_source).isDir())
        return fail(unsupported, QStringLiteral("Add the whole pack."));
    QList<ArchiveFile> files;
    const QFileInfo source(m_source);
    if (source.isDir()) {
        for (QDirIterator all(m_source, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories); all.hasNext() && files.size() <= MostFiles && !isInterruptionRequested();) {
            const QFileInfo file = all.nextFileInfo();
            files << ArchiveFile{file.filePath(), file.size()};
        }
    } else if (isArchive(m_source)) {
        bool isWhole = false;
        const auto listed = listArchive(m_source, &isWhole, [this] { return isInterruptionRequested(); });
        if (!listed || !isWhole)
            return fail(damaged, QStringLiteral("Download it again."));
        files = *listed;
        found->isPacked = true;
    } else {
        files << ArchiveFile{m_source, source.size()};
    }
    if (files.size() > MostFiles)
        return fail(unsupported, QStringLiteral("Too many files."));
    QSet<quint64> textures;
    for (const DiscToMatch &disc : m_discs)
        if (const auto contents = contentsOf(disc.image, disc.kept, disc.mark, [this](double part) { emit progressed(Looking * part); return !isInterruptionRequested(); }))
            textures += contents->textures;
    QSet<QString> seen;
    for (const ArchiveFile &file : std::as_const(files)) {
        TextureName name;
        const QString base = withoutEnding(file.path).toLower();
        if (TakesCharacters && ending(file.path) == QLatin1String("nbd") && file.size <= LargestModel) {
            found->models << file;
        } else if (isPicture(file.path) && file.size <= LargestPicture && texture_name_read(base.toLatin1().constData(), &name) && !seen.contains(base)) {
            seen << base;
            m_mod.texturesSeen++;
            if (textures.contains(name.dots))
                found->textures << file;
        }
    }
    for (const QList<ArchiveFile> &some : {found->textures, found->models})
        for (const ArchiveFile &file : some)
            found->size += file.size;
    if (found->textures.isEmpty() && found->models.isEmpty())
        return fail(unsupported, whyNothingFits(files));
    if (const qint64 needed = (found->isPacked ? 2 : 1) * found->size + RoomToSpare; QStorageInfo(m_home).bytesAvailable() < needed)
        return fail(noSpace, QStringLiteral("%1 GB needed.").arg(double(needed) / 1e9, 0, 'f', 1));
    return true;
}

// Packs keep their pictures in a folder with the number of the disc they were made for: SLPM-65692/replacements
QString ModAdder::whyNothingFits(const QList<ArchiveFile> &files) const {
    static const QRegularExpression number(QStringLiteral("(?:^|/)(SL[PUE][SM])[-_](\\d{3})\\.?(\\d{2})/"));
    static const QHash<QString, int> games{{"SLPM65428", 1}, {"SLUS20765", 1}, {"SLES51589", 1}, {"SLPM65692", 2}, {"SLUS20984", 2}, {"SLES53319", 2}};
    bool isCharacter = false;
    for (const ArchiveFile &file : files) {
        const auto found = number.match(file.path);
        const int game = found.hasMatch() ? games.value(found.captured(1) + found.captured(2) + found.captured(3)) : 0;
        if (game && std::none_of(m_discs.begin(), m_discs.end(), [game](const DiscToMatch &disc) { return disc.game == game; }))
            return QStringLiteral("This pack is for File %1. Add that disc first.").arg(game);
        isCharacter = isCharacter || ending(file.path) == QLatin1String("nbd");
    }
    return isCharacter && !TakesCharacters ? QStringLiteral("Characters aren\u2019t supported yet.") : nothingFits;
}

bool ModAdder::bring(const Found &found, const QString &folder) {
    QString from;
    if (found.isPacked) {
        from = folder + QStringLiteral("/unpacked");
        QDir().mkpath(from);
        const auto tell = [this, &found](qint64 written) {
            emit progressed(Looking + (Unpacked - Looking) * double(written) / double(std::max<qint64>(found.size, 1)));
            return !isInterruptionRequested();
        };
        if (!unpackArchive(m_source, found.textures + found.models, from, tell))
            return isInterruptionRequested() ? fail({}) : fail(damaged, QStringLiteral("Download it again."));
    }
    const bool good = sort(found, from, folder);
    if (found.isPacked)
        QDir(from).removeRecursively();
    return good;
}

// Puts what is sound in its place: textures/NAME.dds and models/NUMBER.nbd. From an archive it is moved, from the player's own folder copied.
bool ModAdder::sort(const Found &found, const QString &from, const QString &folder) {
    const auto place = [&](const ArchiveFile &file) { return found.isPacked ? from + u'/' + file.path : file.path; };
    QDir().mkpath(folder + QStringLiteral("/textures"));
    QDir().mkpath(folder + QStringLiteral("/models"));
    QHash<int, DiscContents> discs;
    for (const DiscToMatch &disc : m_discs)
        if (auto contents = contentsOf(disc.image, disc.kept, disc.mark, [this](double) { return !isInterruptionRequested(); }))
            discs.insert(disc.game, *contents);
    // Packing PNG files takes the processor a while, so several are made ready at once
    std::atomic<qint64> done = 0;
    std::atomic<bool> isFull = false;
    QList<char> isReady(found.textures.size(), 0);
    const auto target = [&folder](const ArchiveFile &file) { return folder + QStringLiteral("/textures/") + withoutEnding(file.path).toLower() + QStringLiteral(".dds"); };
    QThreadPool pool;
    pool.setMaxThreadCount(AtOnce);
    char *const ready = isReady.data();
    for (qsizetype i = 0; i < found.textures.size(); i++)
        pool.start([&, i] {
            const ArchiveFile &file = found.textures[i];
            if (isInterruptionRequested() || isFull)
                return;
            ready[i] = makeReady(place(file), target(file), found.isPacked);
            if (!ready[i])
                QFile::remove(target(file));
            isFull = isFull || QStorageInfo(m_home).bytesAvailable() < RoomToSpare / 4;
            done += file.size;
        });
    while (!pool.waitForDone(100))
        emit progressed((found.isPacked ? Unpacked : Looking) + (1 - (found.isPacked ? Unpacked : Looking)) * double(done) / double(std::max<qint64>(found.size, 1)));
    if (isInterruptionRequested())
        return fail({});
    if (isFull)
        return fail(notAdded, QStringLiteral("Check disk space and folder permissions."));
    for (qsizetype i = 0; i < found.textures.size(); i++) {
        if (!isReady[i])
            continue;
        const QString name = withoutEnding(found.textures[i].path).toLower();
        m_mod.textures << name;
        m_mod.size += QFileInfo(target(found.textures[i])).size();
        TextureName read;
        texture_name_read(name.toLatin1().constData(), &read);
        for (auto disc = discs.cbegin(); disc != discs.cend(); disc++)
            if (disc->textures.contains(read.dots))
                m_mod.games << disc.key();
    }
    QStringList contents = m_mod.textures;
    for (QString &name : contents)
        name += QString::fromLatin1(startOf(folder + QStringLiteral("/textures/") + name + QStringLiteral(".dds")));
    bool isAnyDamaged = false;
    for (const ArchiveFile &file : found.models) {
        QFile given(place(file));
        if (!given.open(QIODevice::ReadOnly))
            continue;
        QByteArray bytes = given.readAll();
        const Bundle bundle = readBundle(bytes);
        if (bundle.lacksEnd)
            bytes = withEnds(bytes);
        if (!isSoundCharacter(bytes)) {
            isAnyDamaged = true;
            continue;
        }
        ModModel model{QStringLiteral("models/%1.nbd").arg(m_mod.models.size()), {}, {}};
        QHash<QString, double> fitting;
        QSet<QString> onFirst;
        for (auto disc = discs.cbegin(); disc != discs.cend(); disc++)
            for (const DiscCharacter &one : disc->characters) {
                if (!fitting.contains(one.file) && fitsSkeleton(bundle.skeleton, one.skeleton))
                    fitting.insert(one.file, distance(bundle.skeleton, one.skeleton));
                if (fitting.contains(one.file)) {
                    m_mod.games << disc.key();
                    if (disc.key() == 1)
                        onFirst << one.file;
                }
            }
        if (fitting.isEmpty())
            continue;
        // Its file's own name says whom it replaces, or else whose skeleton it has: one of the eight before other people, and one of File 1 before one that only File 2 has
        const QString own = QFileInfo(file.path).fileName().toUpper();
        const auto rank = [&](const QString &name) { return std::tuple(name != own, !onFirst.contains(name), !name.startsWith(u'P'), fitting[name], name); };
        model.canReplace = fitting.keys();
        model.replaces = *std::min_element(model.canReplace.begin(), model.canReplace.end(), [&rank](const QString &a, const QString &b) { return rank(a) < rank(b); });
        QCollator byNumber;
        byNumber.setNumericMode(true);
        std::sort(model.canReplace.begin(), model.canReplace.end(), [&byNumber](const QString &a, const QString &b) {
            return a[0] != b[0] ? a[0] == u'P' : byNumber.compare(a, b) < 0;
        });
        QFile kept(folder + u'/' + model.file);
        if (!kept.open(QIODevice::WriteOnly) || kept.write(bytes) != bytes.size())
            return fail(notAdded, QStringLiteral("Check disk space and folder permissions."));
        contents << QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
        m_mod.models << model;
        m_mod.size += bytes.size();
    }
    contents.sort();
    m_mod.content = QCryptographicHash::hash(contents.join(u'\n').toUtf8(), QCryptographicHash::Sha1).toHex();
    if (m_mod.textures.isEmpty() && m_mod.models.isEmpty() && isAnyDamaged)
        return fail(damagedCharacter);
    if (m_mod.textures.isEmpty() && m_mod.models.isEmpty())
        return fail(unsupported, nothingFits);
    emit progressed(1);
    return true;
}

// One of its textures, small. Not the first that comes: one that is solid and not of a single colour
void ModAdder::makePreview(const QString &folder) const {
    constexpr int Size = 256;
    QImage best;
    qint64 most = -1;
    for (qsizetype i = 0; i < std::min<qsizetype>(24, m_mod.textures.size()); i++) {
        const char *fault = nullptr;
        PackedPicture picture = packed_picture_read(QFile::encodeName(folder + QStringLiteral("/textures/") + m_mod.textures[i] + QStringLiteral(".dds")).constData(), &fault);
        if (fault)
            continue;
        while (picture.levels > 1 && std::max(picture.width, picture.height) > Size)
            packed_picture_drop_largest(&picture);
        QImage seen(picture.width, picture.height, QImage::Format_RGBA8888);
        packed_picture_dots(&picture, seen.bits());
        packed_picture_free(&picture);
        qint64 colour = 0;
        bool isSolid = true;
        for (int y = 0; y < seen.height(); y += 4)
            for (int x = 0; x < seen.width(); x += 4) {
                const QColor dot = seen.pixelColor(x, y);
                colour += dot.saturation() * dot.value();
                isSolid = isSolid && dot.alpha() >= 120;
            }
        if (isSolid && seen.width() == seen.height() && colour > most) {
            most = colour;
            best = seen.convertToFormat(QImage::Format_RGB888);
        }
    }
    if (!best.isNull())
        best.save(folder + QStringLiteral("/preview.png"));
}
