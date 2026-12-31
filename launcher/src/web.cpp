#include "web.h"

#include <QElapsedTimer>
#include <QFile>

#include <algorithm>
#include <memory>

extern "C" {
#include "../../network/secure_line.h"
}

namespace {
enum { HttpsDoor = 443, MostHead = 32 * 1024, MostLine = 64, MostMoves = 4, Rest = 5, Silence = 20'000 };      // the last two in milliseconds

struct Closer {
    void operator()(SecureLine *line) const { secure_close(line); }
};

#if LAUNCHER_TEST_UPDATES
// A build for tests asks a stand-in on this computer in place of every server, and nothing else: OPENOUTBREAK_TEST_UPDATES="DOOR CERTIFICATE". Without that it asks nobody.
bool placeOf(const QByteArray &, Address *place) {
    const QByteArray given = qgetenv("OPENOUTBREAK_TEST_UPDATES");
    const qsizetype space = given.indexOf(' ');
    QFile file(QString::fromUtf8(given.mid(space + 1)));
    if (space < 1 || !file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray certificate = file.readAll();
    network_stay_here();
    secure_trust_here(certificate.constData(), int32_t(certificate.size()));
    *place = {THIS_COMPUTER, given.first(space).toUShort()};
    return place->port != 0;
}
#else
bool placeOf(const QByteArray &name, Address *place) {
    network_allow_outside(true);
    place->port = HttpsDoor;
    return network_look_up(name.constData(), &place->host);
}
#endif

// One question and its answer.
void ask(const QUrl &url, WebAnswer *answer, const WebAnswer::Taker &take, const std::function<bool()> &stops) {
    const QByteArray name = url.host(QUrl::FullyEncoded).toLatin1();
    const QByteArray question = "GET " + url.toEncoded(QUrl::RemoveScheme | QUrl::RemoveAuthority | QUrl::RemoveFragment) + " HTTP/1.1\r\nHost: " + name +
                                "\r\nUser-Agent: OpenOutbreak\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n";
    Address place{};
    if (!placeOf(name, &place) || stops())
        return;
    const std::unique_ptr<SecureLine, Closer> line(secure_open(place, name.constData(), nullptr));
    bool isAsked = false;
    QElapsedTimer silence;
    silence.start();
    while (!stops() && silence.elapsed() < Silence) {
        const SecureState state = secure_look(line.get());
        if (state != SECURE_OPENING && state != SECURE_OPEN && !isAsked)            // also when nobody vouches for the certificate
            return;
        if (state == SECURE_OPEN && !isAsked)
            isAsked = secure_send(line.get(), question.constData(), int32_t(question.size()));
        char bytes[16 * 1024];
        const int32_t size = isAsked ? secure_receive(line.get(), bytes, sizeof bytes) : 0;
        if (size > 0) {
            silence.restart();
            const WebAnswer::State how = answer->read(QByteArrayView(bytes, size), take);
            if (how == WebAnswer::Whole || how == WebAnswer::Broken)
                return;
        } else if (isAsked && secure_look(line.get()) != SECURE_OPEN) {
            return;
        } else {
            network_rest(Rest);
        }
    }
}
}

bool isOurPlace(const QUrl &url) {
    const QString name = url.host();
    return url.isValid() && url.scheme() == QLatin1String("https") && url.userInfo().isEmpty() && url.port(HttpsDoor) == HttpsDoor &&
           (name == QLatin1String("github.com") || name == QLatin1String("api.github.com") || name.endsWith(QLatin1String(".githubusercontent.com")));
}

bool webIsThere() {
#if LAUNCHER_TEST_UPDATES
    if (qEnvironmentVariableIsEmpty("OPENOUTBREAK_TEST_UPDATES"))
        return false;
#endif
    return secure_is_possible();
}

bool fetch(const QUrl &url, qint64 most, const WebAnswer::Taker &take, const std::function<bool()> &stops) {
    QUrl at = url;
    for (int moves = 0; moves <= MostMoves && isOurPlace(at) && !stops(); moves++) {
        WebAnswer answer(most);
        ask(at, &answer, take, stops);
        if (answer.status() == 200)
            return answer.state() == WebAnswer::Whole;
        if (answer.status() < 301 || answer.status() > 308 || answer.movedTo().isEmpty())
            return false;
        at = at.resolved(QUrl::fromEncoded(answer.movedTo(), QUrl::StrictMode));
    }
    return false;
}

// ---- The answer

WebAnswer::State WebAnswer::read(QByteArrayView bytes, const Taker &take) {
    if (m_state == Whole || m_state == Broken)
        return m_state;
    m_rest.append(bytes);
    if (m_state == Head)
        readHead();
    if (m_state != Body)
        return m_state;
    if (m_size < 0) {
        readPieces(take);
    } else {
        const qint64 size = std::min<qint64>(m_rest.size(), m_size - m_given);
        give(QByteArrayView(m_rest).first(size), take);
        m_rest.clear();
        if (m_state == Body && m_given == m_size)
            m_state = Whole;
    }
    return m_state;
}

void WebAnswer::readHead() {
    const qsizetype end = m_rest.indexOf("\r\n\r\n");
    if (end < 0 || end > MostHead) {
        if (m_rest.size() > MostHead)
            m_state = Broken;
        return;
    }
    const QList<QByteArray> lines = m_rest.first(end).split('\n');
    m_rest.remove(0, end + 4);
    m_state = Broken;
    if (!lines[0].startsWith("HTTP/1.") || lines[0].size() < 12)
        return;
    m_status = lines[0].mid(9, 3).toInt();
    bool isInPieces = false;
    for (const QByteArray &line : lines.mid(1)) {
        const qsizetype colon = line.indexOf(':');
        const QByteArray name = line.left(std::max<qsizetype>(0, colon)).toLower(), value = line.mid(colon + 1).trimmed();
        if (name == "content-length") {
            bool isNumber = false;
            const qint64 size = value.toLongLong(&isNumber);
            if (!isNumber || size < 0 || (m_size >= 0 && m_size != size))
                return;
            m_size = size;
        } else if (name == "transfer-encoding") {
            isInPieces = value.toLower() == "chunked";
            if (!isInPieces)
                return;
        } else if (name == "content-encoding" && value.toLower() != "identity") {
            return;
        } else if (name == "location") {
            m_movedTo = value;
        }
    }
    if (m_status != 200)
        return;
    // Without either, an answer that was cut off could not be told from a whole one
    if (isInPieces ? m_size >= 0 : m_size < 0 || m_size > m_most)
        return;
    m_state = Body;
}

void WebAnswer::readPieces(const Taker &take) {
    while (m_state == Body) {
        if (m_piece > 0) {
            const qint64 size = std::min<qint64>(m_rest.size(), m_piece);
            if (size == 0)
                return;
            give(QByteArrayView(m_rest).first(size), take);
            m_rest.remove(0, size);
            m_piece -= size;
            m_isAfterPiece = m_piece == 0;
            continue;
        }
        const qsizetype end = m_rest.indexOf("\r\n");
        if (end < 0) {
            if (m_rest.size() > (m_isAtEnd ? MostHead : MostLine))
                m_state = Broken;
            return;
        }
        const QByteArray line = m_rest.first(end);
        m_rest.remove(0, end + 2);
        if (m_isAtEnd) {                      // more lines of the head may follow the last piece, up to an empty one
            if (line.isEmpty())
                m_state = Whole;
        } else if (m_isAfterPiece) {
            m_isAfterPiece = false;
            if (!line.isEmpty())
                m_state = Broken;
        } else {
            bool isNumber = false;
            m_piece = line.left(line.indexOf(';') < 0 ? line.size() : line.indexOf(';')).trimmed().toLongLong(&isNumber, 16);
            if (!isNumber || m_piece < 0 || m_piece > m_most)
                m_state = Broken;
            m_isAtEnd = m_piece == 0;
        }
    }
}

void WebAnswer::give(QByteArrayView bytes, const Taker &take) {
    m_given += bytes.size();
    if (m_given > m_most || (!bytes.isEmpty() && !take(bytes)))
        m_state = Broken;
}
