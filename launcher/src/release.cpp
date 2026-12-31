#include "release.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace {
#if defined(Q_OS_MACOS)
const char *const ending = "macOS.zip";
#elif defined(Q_OS_WINDOWS)
const char *const ending = "Windows-x64.zip";
#elif defined(Q_PROCESSOR_ARM)
const char *const ending = "Linux-arm64.tar.gz";
#else
const char *const ending = "Linux-x86_64.tar.gz";
#endif
enum { MostNotes = 6000, MostLines = 60 };

bool isLetter(QChar c) {
    // Signs that turn the direction of the letters after them, or are not seen, could make a text look like another
    return c == u'\n' || (c.category() != QChar::Other_Control && c.category() != QChar::Other_Format && c.category() != QChar::Other_PrivateUse && c.category() != QChar::Other_NotAssigned);
}
}

std::optional<Version> Version::read(const QString &tag) {
    static const QRegularExpression form(QStringLiteral("\\Av(\\d{1,4})\\.(\\d{1,4})\\.(\\d{1,4})(?:-([a-z]{1,10})(\\d{1,3})?)?\\z"));
    const auto found = form.match(tag);
    if (!found.hasMatch())
        return {};
    Version version;
    for (int i = 0; i < 3; i++)
        version.numbers[i] = found.captured(i + 1).toInt();
    version.stage = found.captured(4);
    version.stageNumber = found.captured(5).isEmpty() ? 1 : found.captured(5).toInt();
    return version;
}

bool Version::isNewerThan(const Version &other) const {
    if (!std::equal(numbers, numbers + 3, other.numbers))
        return std::lexicographical_compare(other.numbers, other.numbers + 3, numbers, numbers + 3);
    if (stage.isEmpty() || other.stage.isEmpty())
        return stage.isEmpty() && !other.stage.isEmpty();
    return stage == other.stage && stageNumber > other.stageNumber;
}

QString Version::words() const {
    QString words = QStringLiteral("%1.%2.%3").arg(numbers[0]).arg(numbers[1]).arg(numbers[2]);
    if (!stage.isEmpty())
        words += u' ' + stage;
    if (stageNumber > 1)
        words += QStringLiteral(" %1").arg(stageNumber);
    return words;
}

QString systemsFile(const QString &tag) { return QStringLiteral("OpenOutbreak-%1-%2").arg(tag.mid(1), QLatin1String(ending)); }

QString plainNotes(const QString &markdown) {
    static const QRegularExpression link(QStringLiteral("!?\\[([^\\]\n]*)\\]\\([^)\n]*\\)")), marks(QStringLiteral("\\*\\*|__|`|<[^>\n]*>")),
        heading(QStringLiteral("^#+ +")), point(QStringLiteral("^\\s*[-*+] +"));
    QString text = markdown.left(4 * MostNotes);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.removeIf([](QChar c) { return !isLetter(c); });
    text.replace(link, QStringLiteral("\\1")).remove(marks);
    QStringList lines;
    for (QString line : text.split(u'\n')) {
        line.remove(heading).replace(point, QStringLiteral("\u2022 "));
        line = line.trimmed();
        if (!line.isEmpty() || (!lines.isEmpty() && !lines.last().isEmpty()))        // never two empty ones
            lines << line;
        if (lines.size() == MostLines)
            break;
    }
    return lines.join(u'\n').left(MostNotes).trimmed();
}

std::optional<Release> newestRelease(const QByteArray &answer, const Version &own) {
    std::optional<Release> newest;
    for (const QJsonValue &value : QJsonDocument::fromJson(answer).array()) {
        const QJsonObject one = value.toObject();
        Release release;
        release.tag = one.value(QStringLiteral("tag_name")).toString();
        const std::optional<Version> version = Version::read(release.tag);
        if (!version || !version->isNewerThan(own) || (newest && !version->isNewerThan(newest->version)) || one.value(QStringLiteral("draft")).toBool())
            continue;
        if (own.stage.isEmpty() && (!version->stage.isEmpty() || one.value(QStringLiteral("prerelease")).toBool()))
            continue;
        release.version = *version;
        release.file = systemsFile(release.tag);
        for (const QJsonValue &asset : one.value(QStringLiteral("assets")).toArray())
            if (asset.toObject().value(QStringLiteral("name")).toString() == release.file)
                release.size = asset.toObject().value(QStringLiteral("size")).toInteger();
        if (release.size <= 0 || release.size > LargestDownload)
            continue;
        release.notes = plainNotes(one.value(QStringLiteral("body")).toString());
        newest = release;
    }
    return newest;
}

std::optional<QByteArray> sumOf(const QByteArray &sums, const QString &file) {
    for (const QByteArray &line : sums.split('\n')) {
        const QByteArray sum = QByteArray::fromHex(line.left(64));
        if (line.size() > 66 && sum.size() == 32 && line.mid(64, 2) == "  " && QString::fromUtf8(line.mid(66)).trimmed() == file)
            return sum;
    }
    return {};
}
