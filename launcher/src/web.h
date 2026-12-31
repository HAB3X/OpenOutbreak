// A file from the web, over https alone, by the network code that the game's login uses (network/secure_line.h): the system judges the certificate. It waits, so it is for a
// thread of its own. Only the places that GitHub's releases come from are asked, and all that is said to them is the program's plain name.
#pragma once

#include <QByteArray>
#include <QUrl>

#include <functional>

// What a server answers, read piece by piece. It knows nothing of lines, so that the tests can feed it.
class WebAnswer {
public:
    using Taker = std::function<bool(QByteArrayView)>;       // false: no more of it
    enum State { Head, Body, Whole, Broken };

    explicit WebAnswer(qint64 most) : m_most(most) {}
    State read(QByteArrayView bytes, const Taker &take);     // `take` is given the contents of a good answer (200) only
    State state() const { return m_state; }
    int status() const { return m_status; }
    QByteArray movedTo() const { return m_movedTo; }

private:
    void readHead();
    void readPieces(const Taker &take);
    void give(QByteArrayView bytes, const Taker &take);

    const qint64 m_most;                      // bytes that the contents may have
    State m_state = Head;
    QByteArray m_rest, m_movedTo;             // came, and not read yet
    int m_status = 0;
    qint64 m_size = -1, m_given = 0;          // of the contents; -1: they come in pieces that each say how long they are
    qint64 m_piece = 0;                       // still to come of the present one; 0: the next line says how long the next one is
    bool m_isAfterPiece = false, m_isAtEnd = false;
};

bool isOurPlace(const QUrl &url);
// Whether all of it came. False too when `stops` says so, when it is larger than `most`, or when nothing comes for a while.
bool fetch(const QUrl &url, qint64 most, const WebAnswer::Taker &take, const std::function<bool()> &stops);
bool webIsThere();                            // false when this build may not look, or the system lacks what it takes
