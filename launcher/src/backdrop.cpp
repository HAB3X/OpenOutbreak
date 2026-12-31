#include "backdrop.h"

#include "artwork.h"

#include <QRandomGenerator>

namespace {
const QString chosenKey = QStringLiteral("background/chosen"), lastKey = QStringLiteral("background/last"), byChance = QStringLiteral("random"), theFilm = QStringLiteral("film");
}

QString Backdrop::chosen() const {
    const QString kept = m_store->value(chosenKey, byChance).toString();
    return kept == theFilm || artworkOf(kept).game ? kept : byChance;
}

void Backdrop::choose(const QString &what) {
    if (what == chosen())
        return;
    m_store->setValue(chosenKey, what);
    emit changed();
}

QStringList Backdrop::pictures(bool hasFirst, bool hasSecond) const { return hasSecond ? artworksOf(2) : hasFirst ? artworksOf(1) : QStringList(); }

QString Backdrop::picture(bool hasFirst, bool hasSecond) {
    const QStringList all = pictures(hasFirst, hasSecond);
    const QString now = chosen();
    if (now == theFilm || all.isEmpty())
        return {};
    if (all.contains(now))
        return now;
    if (!all.contains(m_drawn)) {
        QStringList others = all;
        others.removeOne(m_store->value(lastKey).toString());         // never the same twice in a row
        m_drawn = others[QRandomGenerator::global()->bounded(others.size())];
        m_store->setValue(lastKey, m_drawn);
    }
    return m_drawn;
}
