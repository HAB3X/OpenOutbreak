// What the launcher remembers between runs (its own launcher.ini, in Layout::launcherFolder): which games the wizard has
// set up (their disc image, language and settings folder), the game chosen last, and the online DNS server if one was set.
// The games' own settings stay in the games' files; the launcher only reads and changes them through the games.
#pragma once

#include "games.h"

#include <QSettings>
#include <QString>

#include <memory>
#include <optional>

enum class Language
{
    English,
    Japanese,
};

struct Installation
{
    QString disc;
    Language language = Language::English;
    // The game's settings folder, as its --disc-check printed it
    QString settingsFolder;
};

class Store
{
public:
    explicit Store(const QString& folder);

    std::optional<Installation> Installed(Game game) const;
    void SetInstalled(Game game, const Installation& installation);
    bool AnyInstalled() const;

    // The game shown on the Play page when the launcher opens
    Game LastGame() const;
    void SetLastGame(Game game);

    // The DNS server given to the games (--dns); empty for the games' own (obsrv.org's)
    QString Dns() const;
    void SetDns(const QString& dns);

    // Whether the launcher looks for a newer release when it opens (on unless the player turned it off), whether that includes
    // test builds (off), and the one version the player chose to skip
    bool CheckForUpdates() const;
    void SetCheckForUpdates(bool on);
    bool UpdateTestBuilds() const;
    void SetUpdateTestBuilds(bool on);
    QString SkippedVersion() const;
    void SetSkippedVersion(const QString& version);

    QString FilePath() const;

private:
    std::unique_ptr<QSettings> m_settings;
};
