// Looks for disc images of the two games in the folders where people keep them. On a Mac the system asks the player for each of these
// folders, so this runs only when the player wants it.
#pragma once

#include <QThread>

class Finder : public QThread {
    Q_OBJECT
public:
    explicit Finder(const QStringList &folders, QObject *parent = nullptr) : QThread(parent), m_folders(folders) {}
    ~Finder() override;
    static QStringList usualFolders();
    static bool mayBeADisc(const QString &name);       // by the end of its name

signals:
    void found(const QString &path);

protected:
    void run() override;

private:
    const QStringList m_folders;
};
