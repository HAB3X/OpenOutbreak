// Reads a whole disc image once, beside everything else the launcher does, and compares each file with the disc's list of checksums
// (launcher/discs, made by tools/disc_checksums.py).
#pragma once

#include <QStringList>
#include <QThread>

#include <atomic>

class DiscCheck : public QThread {
    Q_OBJECT
public:
    enum Result { Whole, Different, Unreadable, Stopped };
    Q_ENUM(Result)

    DiscCheck(const QString &path, const QString &serial, QObject *parent = nullptr);
    ~DiscCheck() override;

    Result result() const { return m_result; }             // once it has finished
    QStringList differing() const { return m_differing; }  // the files that are not as on the disc

signals:
    void progressed(qint64 done, qint64 all);

protected:
    void run() override;

private:
    const QString m_path, m_serial;
    QStringList m_differing;
    Result m_result = Stopped;
};
