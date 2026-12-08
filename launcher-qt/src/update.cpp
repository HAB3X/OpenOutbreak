#include "update.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

namespace
{
struct Parsed
{
    QList<int> numbers;
    // A "-text" after the numbers marks a test build, older than the same numbers without it
    bool test = false;
    QString text;
};

Parsed Parse(QString version)
{
    version = version.trimmed();
    if (version.startsWith(QLatin1Char('v')) || version.startsWith(QLatin1Char('V')))
    {
        version.remove(0, 1);
    }
    Parsed parsed;
    const int dash = version.indexOf(QLatin1Char('-'));
    if (dash >= 0)
    {
        parsed.test = true;
        parsed.text = version.mid(dash + 1);
        version.truncate(dash);
    }
    for (const QString& part : version.split(QLatin1Char('.')))
    {
        parsed.numbers.append(part.toInt());
    }
    return parsed;
}

int Sign(int value) { return value < 0 ? -1 : value > 0 ? 1 : 0; }
}

int CompareVersions(const QString& a, const QString& b)
{
    const Parsed x = Parse(a), y = Parse(b);
    const int count = qMax(x.numbers.size(), y.numbers.size());
    for (int i = 0; i < count; i++)
    {
        const int left = i < x.numbers.size() ? x.numbers[i] : 0;
        const int right = i < y.numbers.size() ? y.numbers[i] : 0;
        if (left != right)
        {
            return left < right ? -1 : 1;
        }
    }
    if (x.test != y.test)
    {
        return x.test ? -1 : 1;
    }
    return Sign(QString::compare(x.text, y.text));
}

std::optional<ReleaseInfo> NewerRelease(const QByteArray& releasesJson, const QString& current, bool includePrereleases)
{
    const QJsonDocument document = QJsonDocument::fromJson(releasesJson);
    if (!document.isArray())
    {
        return std::nullopt;
    }
    std::optional<ReleaseInfo> best;
    for (const QJsonValue& value : document.array())
    {
        const QJsonObject object = value.toObject();
        const QString tag = object.value(QStringLiteral("tag_name")).toString();
        if (tag.isEmpty() || object.value(QStringLiteral("draft")).toBool())
        {
            continue;
        }
        ReleaseInfo release;
        release.prerelease = object.value(QStringLiteral("prerelease")).toBool();
        if (release.prerelease && !includePrereleases)
        {
            continue;
        }
        release.version = tag.startsWith(QLatin1Char('v')) ? tag.mid(1) : tag;
        release.name = object.value(QStringLiteral("name")).toString();
        release.notes = object.value(QStringLiteral("body")).toString().trimmed();
        release.url = object.value(QStringLiteral("html_url")).toString();
        if (CompareVersions(release.version, current) <= 0)
        {
            continue;
        }
        if (!best || CompareVersions(release.version, best->version) > 0)
        {
            best = release;
        }
    }
    return best;
}

UpdateChecker::UpdateChecker(const QString& repository, const QString& current, bool includePrereleases, QObject* parent)
    : QObject(parent), m_repository(repository), m_current(current), m_includePrereleases(includePrereleases)
{
}

UpdateChecker::~UpdateChecker()
{
    if (m_process && m_process->state() != QProcess::NotRunning)
    {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

void UpdateChecker::Start()
{
    if (m_process)
    {
        return;
    }
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || exitCode != 0)
        {
            return;
        }
        if (const std::optional<ReleaseInfo> release = NewerRelease(m_process->readAllStandardOutput(), m_current,
                                                                    m_includePrereleases))
        {
            emit Found(*release);
        }
    });
    // A missing curl is not a problem worth showing: the check just doesn't happen
    connect(m_process, &QProcess::errorOccurred, this, [](QProcess::ProcessError) {});
    m_process->start(QStringLiteral("curl"),
                     {QStringLiteral("--silent"), QStringLiteral("--fail"), QStringLiteral("--location"),
                      QStringLiteral("--max-time"), QStringLiteral("15"), QStringLiteral("--header"),
                      QStringLiteral("Accept: application/vnd.github+json"), QStringLiteral("--header"),
                      QStringLiteral("User-Agent: OpenOutbreak-launcher"),
                      QStringLiteral("https://api.github.com/repos/%1/releases?per_page=10").arg(m_repository)});
}
