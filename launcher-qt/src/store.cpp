#include "store.h"

#include <QDir>

Store::Store(const QString& folder)
{
    QDir().mkpath(folder);
    m_settings = std::make_unique<QSettings>(QDir(folder).filePath(QStringLiteral("launcher.ini")), QSettings::IniFormat);
}

std::optional<Installation> Store::Installed(Game game) const
{
    const QString group = QLatin1String(Info(game).id) + QLatin1Char('/');
    const QString disc = m_settings->value(group + QStringLiteral("disc")).toString();
    if (disc.isEmpty())
    {
        return std::nullopt;
    }
    Installation installation;
    installation.disc = disc;
    installation.language = m_settings->value(group + QStringLiteral("language")).toString() == QLatin1String("japanese")
                                ? Language::Japanese
                                : Language::English;
    installation.settingsFolder = m_settings->value(group + QStringLiteral("settings")).toString();
    return installation;
}

void Store::SetInstalled(Game game, const Installation& installation)
{
    const QString group = QLatin1String(Info(game).id) + QLatin1Char('/');
    m_settings->setValue(group + QStringLiteral("disc"), installation.disc);
    m_settings->setValue(group + QStringLiteral("language"), installation.language == Language::Japanese
                                                                  ? QStringLiteral("japanese")
                                                                  : QStringLiteral("english"));
    m_settings->setValue(group + QStringLiteral("settings"), installation.settingsFolder);
    m_settings->sync();
}

bool Store::AnyInstalled() const
{
    for (const GameInfo& info : AllGames())
    {
        if (Installed(info.game))
        {
            return true;
        }
    }
    return false;
}

Game Store::LastGame() const
{
    Game game = Game::File1;
    GameFromId(m_settings->value(QStringLiteral("launcher/game")).toString(), game);
    return game;
}

void Store::SetLastGame(Game game)
{
    m_settings->setValue(QStringLiteral("launcher/game"), QLatin1String(Info(game).id));
    m_settings->sync();
}

QString Store::Dns() const { return m_settings->value(QStringLiteral("online/dns")).toString(); }

void Store::SetDns(const QString& dns)
{
    m_settings->setValue(QStringLiteral("online/dns"), dns.trimmed());
    m_settings->sync();
}

bool Store::CheckForUpdates() const { return m_settings->value(QStringLiteral("updates/check"), true).toBool(); }

void Store::SetCheckForUpdates(bool on)
{
    m_settings->setValue(QStringLiteral("updates/check"), on);
    m_settings->sync();
}

bool Store::UpdateTestBuilds() const { return m_settings->value(QStringLiteral("updates/testBuilds"), false).toBool(); }

void Store::SetUpdateTestBuilds(bool on)
{
    m_settings->setValue(QStringLiteral("updates/testBuilds"), on);
    m_settings->sync();
}

QString Store::SkippedVersion() const { return m_settings->value(QStringLiteral("updates/skipped")).toString(); }

void Store::SetSkippedVersion(const QString& version)
{
    m_settings->setValue(QStringLiteral("updates/skipped"), version);
    m_settings->sync();
}

QString Store::FilePath() const { return m_settings->fileName(); }
