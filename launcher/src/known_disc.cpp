#include "known_disc.h"

#include "disc_image.h"
#include "game_run.h"

#include <QCryptographicHash>
#include <QRegularExpression>

namespace {
struct Release {
    const char *program;      // the file the disc starts with; its name is the disc's number
    int file;
    const char *from;         // where it was sold, as the player reads it
    bool readable;            // the launcher and, for File 1, the game know its contents
    const char *sha1;         // of the program, when only one version will do
};
constexpr Release releases[] = {
    {"SLPM_654.28", 1, "Japanese", true, "0211217647e5ad47aec97073feb8b8f9265d361b"},
    {"SLPM_656.92", 2, "Japanese", true, "5c82ff5cabe85ddea2a92fbd4e70cbe630dcaa9e"},
    {"SLUS_207.65", 1, "North American", false, nullptr},
    {"SLUS_209.84", 2, "North American", false, nullptr},
    {"SLES_515.89", 1, "European", false, nullptr},
    {"SLES_533.19", 2, "European", false, nullptr},
};
// SLPM_654.28 to SLPM-65428, with a hyphen that no line breaks at
QString serialOf(QString program) { return program.replace(u'_', u'\u2011').remove(u'.'); }

// The start and the end of a path say the most: ~/Games/…/Biohazard Outbreak.iso
QString shortened(const QString &path) {
    constexpr int Most = 56, End = 34;
    return path.size() <= Most ? path : path.left(Most - End - 1) + u'\u2026' + path.right(End);
}

DiscVerdict refusal(DiscImage &image, const QString &path) {
    using V = DiscVerdict;
    const QString unsupported = QStringLiteral("Unsupported Format");
    switch (image.fault()) {
    case DiscImage::Gone:
        return {V::Gone, 0, {}, QStringLiteral("Disc Image Missing"), QStringLiteral("Last location: %1").arg(shortened(withoutTheHomeFolder(path)))};
    case DiscImage::Folder:
        return {V::NotAnImage, 0, {}, unsupported, QStringLiteral("Folders aren\u2019t supported. Select an ISO or BIN/CUE file.")};
    case DiscImage::Unreadable:
        return {V::NotAnImage, 0, {}, QStringLiteral("Can\u2019t Open File"), image.reason()};
    case DiscImage::NoBinFile:
        return {V::NotAnImage, 0, {}, QStringLiteral("Missing BIN File"), QStringLiteral("Keep the BIN and CUE files in the same folder.")};
    case DiscImage::RawSectors:          // a CUE's BIN can be like this, so it is not named here
        return {V::NotAnImage, 0, {}, unsupported, QStringLiteral("Use an ISO disc image.")};
    default:
        return {V::NotAnImage, 0, {}, unsupported, QStringLiteral("Use an ISO or BIN/CUE disc image.")};
    }
}
}

DiscVerdict identifyDisc(const QString &path) {
    using V = DiscVerdict;
    DiscImage image(path);
    if (image.fault() != DiscImage::None)
        return refusal(image, path);
    const DiscVerdict other{V::OtherGame, 0, {}, QStringLiteral("Unsupported Disc"), QStringLiteral("This isn\u2019t Biohazard Outbreak.")};
    const auto start = image.find(QStringLiteral("SYSTEM.CNF"));
    static const QRegularExpression line(QStringLiteral(R"(BOOT2\s*=\s*cdrom0:\\?([\w.]+))"));
    const auto match = line.match(start ? QString::fromLatin1(image.read(*start, 4096)) : QString());
    if (!match.hasMatch())
        return other;
    const QString program = match.captured(1).toUpper(), serial = serialOf(program);
    const Release *release = nullptr;
    for (const Release &r : releases)
        if (program == QLatin1String(r.program))
            release = &r;
    if (!release)
        return other;

    if (image.size() < image.promisedSize())
        return {V::NotComplete, release->file, serial, QStringLiteral("Incomplete Disc Image"),
                QStringLiteral("Expected %1 GB, found %2 GB.").arg(image.promisedSize() / 1e9, 0, 'f', 2).arg(image.size() / 1e9, 0, 'f', 2)};
    if (!release->readable)
        return {V::KnownNotYet, release->file, serial, QStringLiteral("Unsupported Region"),
                QStringLiteral("This is the %1 version (%2). Only the Japanese version is supported.").arg(QLatin1String(release->from), serial)};
    const auto code = image.find(program);
    const QByteArray sum = code ? QCryptographicHash::hash(image.read(*code), QCryptographicHash::Sha1).toHex() : QByteArray();
    if (sum != release->sha1)
        return {V::Changed, release->file, serial, QStringLiteral("Disc Image Modified"), QStringLiteral("Only original, unmodified disc images are supported.")};
    return {V::Plays, release->file, serial, {}, {}};
}

void rememberDisc(QSettings *store, const QString &path, const DiscVerdict &verdict) {
    store->setValue(QStringLiteral("disc%1/path").arg(verdict.file), path);
    store->setValue(QStringLiteral("disc%1/serial").arg(verdict.file), verdict.serial);
}
