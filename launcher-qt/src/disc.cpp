#include "disc.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

#include <optional>

namespace
{
// An English fan translation of File 2 v1.03 (the code the same, the text and its pointer tables changed): seen on the
// development Mac, docs/launcher.md. Named so the player is told what it is rather than "another version"
const char* const File2FanTranslationSha1 = "c22e4b0fdff93039a5b44ccc1ce85ead8391bb0b";

constexpr qint64 SectorData = 2048;

// A disc image's 2048-byte data sectors: an .iso, or a raw image of 2352-byte sectors (MODE1 or MODE2 form 1, recognised
// by the sync pattern every raw sector starts with)
class DiscImage
{
public:
    // Empty when it opened; otherwise why not
    QString Open(const QString& path)
    {
        QString image = path;
        if (path.endsWith(QLatin1String(".cue"), Qt::CaseInsensitive))
        {
            image = BinFromCue(path);
            if (image.isEmpty())
            {
                return QStringLiteral("its .cue file names no .bin file that exists beside it.");
            }
        }
        m_file.setFileName(image);
        if (!m_file.open(QIODevice::ReadOnly))
        {
            return QStringLiteral("it can't be opened: %1.").arg(m_file.errorString());
        }
        const QByteArray head = m_file.read(16);
        static const QByteArray sync = QByteArray::fromHex("00ffffffffffffffffffff00");
        if (head.size() == 16 && head.left(12) == sync)
        {
            m_sectorSize = 2352;
            m_dataOffset = static_cast<unsigned char>(head[15]) == 2 ? 24 : 16;
        }
        return {};
    }

    std::optional<QByteArray> Read(quint32 sector, qint64 bytes)
    {
        QByteArray out;
        out.reserve(bytes);
        while (out.size() < bytes)
        {
            if (!m_file.seek(static_cast<qint64>(sector) * m_sectorSize + m_dataOffset))
            {
                return std::nullopt;
            }
            const QByteArray part = m_file.read(std::min(SectorData, bytes - out.size()));
            if (part.isEmpty())
            {
                return std::nullopt;
            }
            out += part;
            sector++;
        }
        return out;
    }

private:
    static QString BinFromCue(const QString& cue)
    {
        QFile file(cue);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            return {};
        }
        static const QRegularExpression fileLine(QStringLiteral("^\\s*FILE\\s+\"?([^\"]+?)\"?\\s+BINARY"),
                                                 QRegularExpression::CaseInsensitiveOption);
        QTextStream in(&file);
        while (!in.atEnd())
        {
            const QRegularExpressionMatch match = fileLine.match(in.readLine());
            if (match.hasMatch())
            {
                const QString bin = QFileInfo(cue).dir().filePath(match.captured(1));
                return QFileInfo::exists(bin) ? bin : QString();
            }
        }
        return {};
    }

    QFile m_file;
    qint64 m_sectorSize = SectorData;
    qint64 m_dataOffset = 0;
};

quint32 Le32(const QByteArray& bytes, int at)
{
    const auto* p = reinterpret_cast<const unsigned char*>(bytes.constData() + at);
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<quint32>(p[3]) << 24);
}

struct Extent
{
    quint32 sector;
    quint32 size;
};

// A file in the root directory by its name (without ";1"), case ignored
std::optional<Extent> FindInRoot(DiscImage& disc, const QByteArray& pvd, const QString& name)
{
    // The root directory's record is at 156 in the primary volume descriptor: its extent at +2, its size at +10
    const Extent root{Le32(pvd, 156 + 2), Le32(pvd, 156 + 10)};
    const std::optional<QByteArray> directory = disc.Read(root.sector, root.size);
    if (!directory)
    {
        return std::nullopt;
    }
    int at = 0;
    while (at < directory->size())
    {
        const int length = static_cast<unsigned char>((*directory)[at]);
        if (length == 0)
        {
            // Records don't cross sectors: the rest of this one is padding
            at = (at / SectorData + 1) * SectorData;
            continue;
        }
        if (at + 33 > directory->size())
        {
            break;
        }
        const int nameLength = static_cast<unsigned char>((*directory)[at + 32]);
        QString entry = QString::fromLatin1(directory->mid(at + 33, nameLength));
        entry = entry.section(QLatin1Char(';'), 0, 0);
        if (entry.compare(name, Qt::CaseInsensitive) == 0)
        {
            return Extent{Le32(*directory, at + 2), Le32(*directory, at + 10)};
        }
        at += length;
    }
    return std::nullopt;
}

QString Refusal(const QString& reason) { return QStringLiteral("This disc image can't be used: %1").arg(reason); }
}

DiscVerdict IdentifyDisc(const QString& path)
{
    DiscVerdict verdict;
    DiscImage disc;
    if (const QString problem = disc.Open(path); !problem.isEmpty())
    {
        verdict.text = Refusal(problem);
        return verdict;
    }
    const std::optional<QByteArray> pvd = disc.Read(16, SectorData);
    if (!pvd || pvd->mid(1, 5) != "CD001")
    {
        verdict.text = Refusal(QStringLiteral("it isn't a PS2 disc image (an .iso, or a .cue with its .bin)."));
        return verdict;
    }
    const std::optional<Extent> cnfExtent = FindInRoot(disc, *pvd, QStringLiteral("SYSTEM.CNF"));
    const std::optional<QByteArray> cnf = cnfExtent ? disc.Read(cnfExtent->sector, cnfExtent->size) : std::nullopt;
    static const QRegularExpression boot(QStringLiteral("BOOT2\\s*=\\s*cdrom0:\\\\?([^;\\r\\n]+)"));
    const QRegularExpressionMatch bootMatch = cnf ? boot.match(QString::fromLatin1(*cnf)) : QRegularExpressionMatch();
    if (!bootMatch.hasMatch())
    {
        verdict.text = Refusal(QStringLiteral("it isn't a PS2 game disc (it has no SYSTEM.CNF that starts a program)."));
        return verdict;
    }
    const QString executable = bootMatch.captured(1).trimmed();
    const GameInfo* info = nullptr;
    for (const GameInfo& candidate : AllGames())
    {
        if (executable.compare(QLatin1String(candidate.executable), Qt::CaseInsensitive) == 0)
        {
            info = &candidate;
        }
    }
    if (info == nullptr)
    {
        QString which = QStringLiteral("another game's disc");
        if (executable.startsWith(QLatin1String("SLUS"), Qt::CaseInsensitive))
        {
            which = QStringLiteral("a North American disc");
        }
        else if (executable.startsWith(QLatin1String("SLES"), Qt::CaseInsensitive))
        {
            which = QStringLiteral("a European disc");
        }
        verdict.text = Refusal(QStringLiteral("it's %1 (it starts %2). Only the Japanese releases are supported: "
                                              "Biohazard Outbreak (SLPM-65428) and File 2 (SLPM-65692, version 1.03).")
                                   .arg(which, executable));
        return verdict;
    }
    verdict.recognised = true;
    verdict.game = info->game;
    const std::optional<Extent> programExtent = FindInRoot(disc, *pvd, executable);
    const std::optional<QByteArray> program =
        programExtent ? disc.Read(programExtent->sector, programExtent->size) : std::nullopt;
    if (!program)
    {
        verdict.text = Refusal(QStringLiteral("its program %1 can't be read: the image may be incomplete.").arg(executable));
        return verdict;
    }
    const QByteArray sha1 = QCryptographicHash::hash(*program, QCryptographicHash::Sha1).toHex();
    if (sha1 == info->sha1)
    {
        verdict.supported = true;
        verdict.text = QStringLiteral("%1 (%2, version %3).")
                           .arg(QLatin1String(info->title), QLatin1String(info->code), QLatin1String(info->discVersion));
        return verdict;
    }
    if (sha1 == File2FanTranslationSha1)
    {
        verdict.text = Refusal(QStringLiteral("it's an English fan translation of %1, not the original Japanese disc. "
                                              "This launcher makes its own English patch from the original disc "
                                              "(%2, version %3): use an image of that.")
                                   .arg(QLatin1String(info->title), QLatin1String(info->code),
                                        QLatin1String(info->discVersion)));
        return verdict;
    }
    verdict.text = Refusal(QStringLiteral("it's %1, but its program %2 isn't the one on the original disc (%3, version %4): "
                                          "it's another version of the game, or a modified or fan-translated copy.")
                               .arg(QLatin1String(info->title), executable, QLatin1String(info->code),
                                    QLatin1String(info->discVersion)));
    return verdict;
}

namespace
{
void Collect(const QDir& folder, int depth, qint64 minBytes, QStringList& found)
{
    const QFileInfoList files = folder.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
    for (const QFileInfo& file : files)
    {
        const QString suffix = file.suffix().toLower();
        if (suffix == QLatin1String("iso") || suffix == QLatin1String("img"))
        {
            if (file.size() >= minBytes)
            {
                found << file.absoluteFilePath();
            }
        }
        else if (suffix == QLatin1String("cue"))
        {
            // The .cue stands for its .bin (the one named like it, which is the usual case)
            const QFileInfo bin(file.absolutePath() + QLatin1Char('/') + file.completeBaseName() + QStringLiteral(".bin"));
            if (bin.isFile() && bin.size() >= minBytes)
            {
                found << file.absoluteFilePath();
            }
        }
        else if (suffix == QLatin1String("bin") && file.size() >= minBytes)
        {
            const QFileInfo cue(file.absolutePath() + QLatin1Char('/') + file.completeBaseName() + QStringLiteral(".cue"));
            if (!cue.isFile())
            {
                found << file.absoluteFilePath();
            }
        }
    }
    if (depth <= 0)
    {
        return;
    }
    for (const QFileInfo& sub : folder.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name))
    {
        // Not into an app or a bundle: the game's own folders hold no disc image the player made
        if (sub.isSymLink() || sub.suffix().toLower() == QLatin1String("app"))
        {
            continue;
        }
        Collect(QDir(sub.absoluteFilePath()), depth - 1, minBytes, found);
    }
}
}

QStringList FindDiscImages(const QStringList& folders, int depth, qint64 minBytes)
{
    QStringList found;
    for (const QString& folder : folders)
    {
        if (QFileInfo(folder).isDir())
        {
            Collect(QDir(folder), depth, minBytes, found);
        }
    }
    found.removeDuplicates();
    return found;
}

QStringList UsualDiscFolders()
{
    QStringList folders;
    for (const QStandardPaths::StandardLocation place :
         {QStandardPaths::DownloadLocation, QStandardPaths::DocumentsLocation, QStandardPaths::DesktopLocation,
          QStandardPaths::MoviesLocation})
    {
        folders << QStandardPaths::writableLocation(place);
    }
    folders << QDir::homePath() + QStringLiteral("/Games") << QDir::homePath() + QStringLiteral("/ISOs");
    folders.removeDuplicates();
    return folders;
}
