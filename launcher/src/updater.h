// A newer version: looks for one when the launcher starts, and gets it when the player says so. Without a connection, or when the answer is not what it should be, nothing is seen.
#pragma once

#include "installed.h"
#include "release.h"

#include <QObject>
#include <QSettings>
#include <QThread>
#include <QtQmlIntegration>

#include <atomic>
#include <functional>
#include <memory>

struct UpdaterOptions {
    bool looks = true;                        // false: this start asks nobody, whatever the player has chosen
    QStringList forNextStart;                 // the launcher's options, when it starts again
    std::function<bool()> isBusy;             // a game is open, or something else that must not be cut off
    std::function<void()> quit;
    std::function<void(const QUrl &)> openPage;
};

class Updater : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool on READ isOn WRITE setOn NOTIFY changed)        // whether it looks
    Q_PROPERTY(QString state READ state NOTIFY changed)             // found, loading, installing, ready, failed, or nothing
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(QString notes READ notes NOTIFY changed)
    Q_PROPERTY(double part READ part NOTIFY progressed)             // of the download, 0 to 1
public:
    Updater(const Version &own, UpdaterOptions options, QSettings *store, QObject *parent = nullptr);
    ~Updater() override;

    void begin(bool isUpdated);                                     // looks, and clears away what the last update has left
    void cameUp();                                                  // the first picture of this version is on the screen
    void notUpdated();                                              // the new version did not start, and this one is back
    bool isOn() const;
    void setOn(bool on);
    QString state() const { return m_state; }
    QString version() const { return m_release.version.words(); }
    QString notes() const { return m_release.notes; }
    double part() const { return m_part; }

    Q_INVOKABLE void update();                                      // or the releases page, where this program cannot be exchanged
    Q_INVOKABLE void restart();                                     // when it is ready
    Q_INVOKABLE void stop();                                        // a download
    Q_INVOKABLE void later();                                       // until the next start
    Q_INVOKABLE void openPage();

signals:
    void changed();
    void progressed();

private:
    void look();
    void get();
    void got(bool isGood);
    void become(const QString &state);
    void work(const std::function<void(const std::function<bool()> &stops)> &what);       // on a thread; one at a time
    void endWork();
    void clearSoon(const installed::Place &place);

    const Version m_own;
    const UpdaterOptions m_options;
    QSettings *m_store;
    Release m_release;
    std::optional<installed::Place> m_place;
    QString m_state;
    double m_part = 0;
    std::unique_ptr<QThread> m_thread, m_clearing;
    std::shared_ptr<std::atomic_bool> m_stops;
};
