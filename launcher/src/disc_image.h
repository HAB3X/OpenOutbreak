// Reads a player's disc image: an ISO 9660 file system in sectors of 2,048 bytes, and the archives (AFS) in it. Unlike platform/disc.c, which
// stops the game when something is wrong, every fault here is an answer, because the launcher has to say it in words.
#pragma once

#include <QFile>
#include <QList>
#include <QString>

#include <functional>
#include <optional>

struct DiscFile {
    QString path;            // in the image: "NETBIO01.DAT/adxsnd.afs/PS2select.sfd"
    qint64 start = 0, size = 0;
};

class DiscImage {
public:
    enum Fault { None, Gone, Folder, Unreadable, NoBinFile, RawSectors, NotADisc };

    // A .cue stands for the .bin it names.
    explicit DiscImage(const QString &path);

    Fault fault() const { return m_fault; }
    QString reason() const { return m_file.errorString(); }
    qint64 size() const { return m_file.size(); }
    qint64 promisedSize() const { return m_promised; }       // what the image says of itself

    QList<DiscFile> files();                                  // every file of the file system, in the order of their places
    QList<DiscFile> membersOfAll();                           // the same, with the files in every archive in its place
    std::optional<DiscFile> find(const QString &path);        // also inside archives
    QByteArray read(const DiscFile &file, qint64 most = -1);  // shorter than asked when the image ends too early

private:
    QByteArray readAt(qint64 place, qint64 size);
    void walk(qint64 place, qint64 size, const QString &above, int depth, QList<DiscFile> &found);
    QList<DiscFile> members(const DiscFile &archive);
    void open(const DiscFile &file, int depth, QList<DiscFile> &found);
    std::optional<DiscFile> findMember(const DiscFile &archive, const QString &name);

    QFile m_file;
    Fault m_fault = None;
    qint64 m_promised = 0, m_rootPlace = 0, m_rootSize = 0;
};
