// What is behind the pages: one of the game's pictures by chance, another at each start, or what the player has chosen.
#pragma once

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QtQmlIntegration>

class Backdrop : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString chosen READ chosen WRITE choose NOTIFY changed)       // random, film, or a picture's name (artwork.h)
public:
    explicit Backdrop(QSettings *store, QObject *parent = nullptr) : QObject(parent), m_store(store) {}

    QString chosen() const;
    void choose(const QString &what);
    // The pictures that can be shown with these discs. File 2's come first; File 1's are for those who have only that
    Q_INVOKABLE QStringList pictures(bool hasFirst, bool hasSecond) const;
    // The picture to show now; empty for the film
    Q_INVOKABLE QString picture(bool hasFirst, bool hasSecond);

signals:
    void changed();

private:
    QSettings *m_store;
    QString m_drawn;                      // by chance, for as long as the launcher runs
};
