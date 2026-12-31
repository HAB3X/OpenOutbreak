#include "updater.h"

#include "web.h"

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QLockFile>
#include <QUrl>

#include <utility>

namespace {
const QString Look = QStringLiteral("updates/look"), Tried = QStringLiteral("updates/tried"), Failed = QStringLiteral("updates/failed");         // names, in launcher.ini
const QString Page = QStringLiteral("https://github.com/HAB3X/OpenOutbreak/releases");
const QString List = QStringLiteral("https://api.github.com/repos/HAB3X/OpenOutbreak/releases?per_page=10");
enum { LargestList = 2'000'000, LargestSums = 64 * 1024, LookFor = 20'000, StopWithin = 500 };               // bytes, and milliseconds

std::optional<QByteArray> small(const QUrl &url, qint64 most, const std::function<bool()> &stops) {
    QByteArray all;
    QElapsedTimer clock;
    clock.start();
    const bool isGood = fetch(url, most, [&all](QByteArrayView bytes) { all.append(bytes); return true; }, [&] { return stops() || clock.elapsed() > LookFor; });
    return isGood ? std::optional(all) : std::nullopt;
}

QUrl fileOf(const Release &release, const QString &file) { return QUrl(Page + QStringLiteral("/download/%1/%2").arg(release.tag, file)); }

// The file, when it is the one that the same release names in its list of sums
bool load(const Release &release, const QString &to, const std::function<void(double)> &progress, const std::function<bool()> &stops) {
    const std::optional<QByteArray> sums = small(fileOf(release, QStringLiteral("SHA256SUMS.txt")), LargestSums, stops), wanted = sums ? sumOf(*sums, release.file) : std::nullopt;
    QFile file(to);
    if (!wanted || !file.open(QIODevice::WriteOnly))
        return false;
    QCryptographicHash sum(QCryptographicHash::Sha256);
    const bool isWhole = fetch(fileOf(release, release.file), release.size, [&](QByteArrayView bytes) {
        sum.addData(bytes);
        const bool isWritten = file.write(bytes.data(), bytes.size()) == bytes.size();
        progress(double(file.pos()) / double(release.size));
        return isWritten;
    }, stops);
    return isWhole && file.pos() == release.size && sum.result() == *wanted && file.flush();
}
}

Updater::Updater(const Version &own, UpdaterOptions options, QSettings *store, QObject *parent) : QObject(parent), m_own(own), m_options(std::move(options)), m_store(store) {}

Updater::~Updater() {
    endWork();
    if (m_clearing)
        m_clearing->wait();
}

// ---- Looking

void Updater::begin(bool isUpdated) {
    // Not while the version before this one waits to hear that this one has started
    if (const auto place = installed::place(); place && !isUpdated)
        clearSoon(*place);
    if (isOn())
        look();
}

void Updater::cameUp() {
    if (const auto place = installed::place()) {
        installed::tellStarted(*place);
        clearSoon(*place);
    }
}

void Updater::clearSoon(const installed::Place &place) {
    m_clearing.reset(QThread::create([place] { installed::clearAway(place); }));
    m_clearing->start(QThread::LowPriority);
}

void Updater::notUpdated() { m_store->setValue(Failed, m_store->value(Tried)); }

bool Updater::isOn() const { return m_store->value(Look, true).toBool(); }

void Updater::setOn(bool on) {
    if (on == isOn())
        return;
    m_store->setValue(Look, on);
    if (on)
        look();
    else if (m_state != QLatin1String("installing"))
        later();
    emit changed();
}

void Updater::look() {
    if (!m_options.looks || !m_state.isEmpty() || !webIsThere())
        return;
    work([this](const std::function<bool()> &stops) {
        const std::optional<QByteArray> answer = small(QUrl(List), LargestList, stops);
        const std::optional<Release> release = answer ? newestRelease(*answer, m_own) : std::nullopt;
        if (release && !stops())
            QMetaObject::invokeMethod(this, [this, release] {
                m_release = *release;
                become(QStringLiteral("found"));
            });
    });
}

// ---- Getting it

void Updater::update() {
    if (m_state != QLatin1String("found") && m_state != QLatin1String("failed"))
        return;
    m_place = installed::place();
    if (m_clearing)
        m_clearing->wait();                   // it is about the same folder
    if (m_place && m_store->value(Failed) != m_release.tag && installed::makeWorkFolder(*m_place))
        get();
    else
        openPage();                           // where it cannot be done here, or has not worked before
}

void Updater::get() {
    m_part = 0;
    become(QStringLiteral("loading"));
    work([this, release = m_release, place = *m_place](const std::function<bool()> &stops) {
        int last = -1;
        const auto progress = [this, &last](double part) {
            if (const int percent = int(100 * part); std::exchange(last, percent) != percent)
                QMetaObject::invokeMethod(this, [this, part] { m_part = part; emit progressed(); });
        };
        bool isGood = load(release, place.work + QStringLiteral("/download"), progress, stops);
        if (isGood)
            QMetaObject::invokeMethod(this, [this] { become(QStringLiteral("installing")); });
        isGood = isGood && installed::unpack(place, stops);
        if (!stops())
            QMetaObject::invokeMethod(this, [this, isGood] { got(isGood); });
    });
}

void Updater::got(bool isGood) {
    if (!isGood) {
        become(QStringLiteral("failed"));
        installed::clearAway(*m_place);
        return;
    }
    become(QStringLiteral("ready"));
    restart();
}

void Updater::restart() {
    if (m_state != QLatin1String("ready") || m_options.isBusy())
        return;
    m_store->setValue(Tried, m_release.tag);
    const std::optional<QStringList> own = installed::playersOwn(*m_place);
    if (own && installed::beginSwap(*m_place, *own, m_options.forNextStart))
        m_options.quit();
    else
        become(QStringLiteral("failed"));
}

void Updater::stop() {
    if (m_state != QLatin1String("loading"))
        return;
    endWork();
    installed::clearAway(*m_place);
    become(QStringLiteral("found"));
}

void Updater::later() {
    endWork();
    become({});
}

void Updater::openPage() { m_options.openPage(QUrl(Page)); }

// ---- The thread

void Updater::become(const QString &state) {
    m_state = state;
    emit changed();
}

void Updater::work(const std::function<void(const std::function<bool()> &)> &what) {
    endWork();
    m_stops = std::make_shared<std::atomic_bool>(false);
    m_thread.reset(QThread::create([what, stops = m_stops] { what([stops] { return stops->load(); }); }));
    m_thread->start();
}

void Updater::endWork() {
    if (!m_thread)
        return;
    *m_stops = true;
    // The system can take many seconds to find out that it knows no name. Nobody waits for that: the thread then ends by itself, or with the program
    if (!m_thread->wait(StopWithin))
        connect(m_thread.get(), &QThread::finished, m_thread.release(), &QObject::deleteLater);
    m_thread.reset();
}
