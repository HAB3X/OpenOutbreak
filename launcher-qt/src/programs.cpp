#include "programs.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

namespace
{
// A settings call reads two small files and prints; a disc check reads a few sectors. Far longer means a stuck program
constexpr int ProgramTimeoutMs = 30000;
}

QString ProgramResult::Problem() const
{
    const QString all = errors + QString::fromUtf8(output);
    const QStringList lines = all.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QString last = lines.isEmpty() ? QStringLiteral("the program gave no reason (exit status %1)").arg(status)
                                   : lines.last().trimmed();
    if (last.startsWith(QLatin1String("[ps2] ")))
    {
        last = last.mid(6);
    }
    return last;
}

ProgramResult GamePrograms::Run(Game game, const QStringList& arguments) const
{
    ProgramResult result;
    QProcess process;
    process.start(m_layout.ProgramPath(game), SettingsOption(game) + arguments);
    if (!process.waitForStarted())
    {
        result.errors = QStringLiteral("%1 didn't start: %2").arg(m_layout.ProgramPath(game), process.errorString());
        return result;
    }
    if (!process.waitForFinished(ProgramTimeoutMs))
    {
        process.kill();
        process.waitForFinished();
        result.errors = QStringLiteral("%1 didn't answer within %2 seconds")
                            .arg(m_layout.ProgramPath(game))
                            .arg(ProgramTimeoutMs / 1000);
        return result;
    }
    result.output = process.readAllStandardOutput();
    result.errors = QString::fromUtf8(process.readAllStandardError());
    result.status = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    return result;
}

QStringList GamePrograms::SettingsOption(Game game) const
{
    if (m_layout.gameSettingsRoot.isEmpty())
    {
        return {};
    }
    return {QStringLiteral("--settings"), QDir(m_layout.gameSettingsRoot).filePath(QLatin1String(Info(game).id))};
}

bool GamePrograms::CheckDisc(Game game, const QString& disc, QString& settingsFolder, QString& error) const
{
    const ProgramResult result =
        Run(game, {QStringLiteral("--disc"), disc, QStringLiteral("--disc-check"), QStringLiteral("--headless")});
    const QStringList lines = QString::fromUtf8(result.output).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (result.status != 0 || lines.size() < 2)
    {
        error = result.Problem();
        return false;
    }
    settingsFolder = lines[1].trimmed();
    return true;
}

bool GameMenu::Load(QString& error)
{
    const ProgramResult result = m_programs.Run(m_game, {QStringLiteral("--menu-json")});
    if (result.status != 0)
    {
        error = QStringLiteral("The settings couldn't be read: %1").arg(result.Problem());
        return false;
    }
    QJsonParseError parse;
    const QJsonDocument document = QJsonDocument::fromJson(result.output, &parse);
    if (document.isNull())
    {
        error = QStringLiteral("The settings couldn't be read: the game's answer isn't JSON (%1)").arg(parse.errorString());
        return false;
    }
    QList<MenuPage> pages;
    for (const QJsonValue& pageValue : document.object().value(QStringLiteral("pages")).toArray())
    {
        const QJsonObject pageObject = pageValue.toObject();
        MenuPage page;
        page.title = pageObject.value(QStringLiteral("title")).toString();
        for (const QJsonValue& rowValue : pageObject.value(QStringLiteral("rows")).toArray())
        {
            const QJsonObject o = rowValue.toObject();
            MenuRow row;
            row.label = o.value(QStringLiteral("label")).toString();
            row.description = o.value(QStringLiteral("description")).toString();
            row.kind = o.value(QStringLiteral("kind")).toString();
            row.group = o.value(QStringLiteral("group")).toString();
            row.value = o.value(QStringLiteral("value")).toInt();
            row.minimum = o.value(QStringLiteral("minimum")).toInt();
            row.maximum = o.value(QStringLiteral("maximum")).toInt();
            row.action = o.value(QStringLiteral("action")).toInt(-1);
            for (const QJsonValue& choice : o.value(QStringLiteral("choices")).toArray())
            {
                row.choices << choice.toString();
            }
            for (const QJsonValue& key : o.value(QStringLiteral("keys")).toArray())
            {
                row.keys << key.toString();
            }
            page.rows << row;
        }
        pages << page;
    }
    if (pages.isEmpty())
    {
        error = QStringLiteral("The settings couldn't be read: the game listed no pages");
        return false;
    }
    m_pages = pages;
    return true;
}

const MenuPage* GameMenu::Page(const QString& title) const
{
    for (const MenuPage& page : m_pages)
    {
        if (page.title == title)
        {
            return &page;
        }
    }
    return nullptr;
}

bool GameMenu::Set(const QString& page, const QString& row, int value, QString& error)
{
    const ProgramResult result =
        m_programs.Run(m_game, {QStringLiteral("--menu-set"), page, row, QString::number(value)});
    if (result.status != 0)
    {
        error = QStringLiteral("%1 couldn't be changed: %2").arg(row, result.Problem());
        return false;
    }
    return Load(error);
}

bool GameMenu::Bind(int action, int slot, const QString& key, QString& error)
{
    const ProgramResult result = m_programs.Run(
        m_game, {QStringLiteral("--menu-bind"), QString::number(action), QString::number(slot), key});
    if (result.status != 0)
    {
        error = QStringLiteral("That key couldn't be used: %1").arg(result.Problem());
        return false;
    }
    return Load(error);
}
