// Takes the saves out of a PS2 memory card kept as one file, as PCSX2 does (Mcd001.ps2). Nothing is ever written to such a file.
//
// The card has a file system of its own: clusters of two pages, a table that says which cluster follows which (found through a second table,
// whose clusters the first page lists), and folders of 512-byte entries. An image may keep the 16 bytes that follow each page; 12 of
// them are checks, 3 for every 128 bytes, and all that is read is held against them.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

struct CardFile {
    QString name;
    QDateTime changed;
    QByteArray bytes;
};
struct CardSave {
    QString name;             // of its folder: BISLPM-65428NETBIO
    QList<CardFile> files;
};

class CardImage {
public:
    explicit CardImage(const QString &path);

    // The saves whose names begin with `code`. Nothing when this is no card, or when any part on the way to them is damaged.
    bool isCard() const { return m_clusterSize != 0; }
    std::optional<QList<CardSave>> saves(const QString &code) const;

private:
    struct Entry;
    QByteArray cluster(quint32 number, qint64 needed) const;          // of its bytes, the first `needed` have to be sound
    quint32 word(quint32 clusterNumber, quint32 index) const;
    QByteArray chain(quint32 first, qint64 size) const;
    QList<Entry> folder(quint32 first, quint32 count) const;

    QByteArray m_image;
    int m_pageSize = 0, m_pageStep = 0, m_pagesPerCluster = 0;
    int m_clusterSize = 0;
    mutable bool m_isSound = false;                            // until something that was read is wrong
    quint32 m_clusters = 0, m_firstData = 0, m_root = 0;
};
