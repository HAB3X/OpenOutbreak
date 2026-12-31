// How the player wants to read the window: size of letters, contrast, movement. What the player has not
// chosen follows the computer's own setting.
#pragma once

#include <QObject>
#include <QSettings>
#include <QtQmlIntegration>

class Reading : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int letters READ letters NOTIFY changed)             // percent: 100, 125, 150 or 200
    Q_PROPERTY(bool isHighContrast READ isHighContrast NOTIFY changed)
    Q_PROPERTY(bool moves READ moves NOTIFY changed)
public:
    explicit Reading(QSettings *store, QObject *parent = nullptr);

    int letters() const;
    bool isHighContrast() const;
    bool moves() const;

    Q_INVOKABLE void changeLetters(int by);                         // 1 larger, -1 smaller; 0 the next, and after the largest the smallest
    Q_INVOKABLE void turn(const QString &name, bool on);            // contrast or stillness

signals:
    void changed();

private:
    bool isOn(const QString &name, bool computers) const;
    QSettings *m_store;
};
