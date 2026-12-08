// Telling the player a newer release is out. The launcher asks GitHub's public release list for the project (one request, no
// account, nothing about the player sent) and, when a release is newer than this launcher and the player hasn't skipped it,
// shows its name and notes with a button to its download page. It never downloads or installs anything itself.
//
// The request is made by the system's curl (macOS, Windows 10 and later, and most Linux have one), so the launcher needs no
// network library of its own. When curl is missing or the request fails, nothing is shown.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

#include <optional>

class QProcess;

struct ReleaseInfo
{
    // "0.2.1" or "0.3.0-rc1": the release's tag without a leading v
    QString version;
    QString name;
    // The release's notes as the project wrote them (Markdown, shown as plain text)
    QString notes;
    // The release's page on GitHub
    QString url;
    bool prerelease = false;
};

// -1, 0 or 1 as version `a` is older than, the same as or newer than `b`. A version is numbers separated by dots, with an
// optional "-text" after them: "0.3.0-rc1" is older than "0.3.0" and newer than "0.2.9". A leading v is ignored.
int CompareVersions(const QString& a, const QString& b);

// The newest release in GitHub's release list (the JSON of /repos/OWNER/REPO/releases) that is newer than `current`. Drafts
// are never offered; test builds (pre-releases) only when `includePrereleases`. Nothing when there is none or the JSON isn't a
// release list.
std::optional<ReleaseInfo> NewerRelease(const QByteArray& releasesJson, const QString& current, bool includePrereleases);

class UpdateChecker : public QObject
{
    Q_OBJECT

public:
    // `repository` is "OWNER/REPO"; `current` this launcher's version
    UpdateChecker(const QString& repository, const QString& current, bool includePrereleases, QObject* parent = nullptr);
    ~UpdateChecker() override;

    void Start();

signals:
    // A newer release was found (never emitted when there is none, or the request failed)
    void Found(const ReleaseInfo& release);

private:
    QString m_repository;
    QString m_current;
    bool m_includePrereleases;
    QProcess* m_process = nullptr;
};
