#include "reading.h"

#include <QAccessibilityHints>
#include <QGuiApplication>
#include <QStyleHints>

#include <algorithm>

namespace {
const QList<int> sizes{100, 125, 150, 200};
const QString lettersKey = QStringLiteral("reading/letters");
const QAccessibilityHints *hints() { return QGuiApplication::styleHints()->accessibility(); }
}

Reading::Reading(QSettings *store, QObject *parent) : QObject(parent), m_store(store) {
    connect(hints(), &QAccessibilityHints::contrastPreferenceChanged, this, &Reading::changed);
    connect(hints(), &QAccessibilityHints::motionPreferenceChanged, this, &Reading::changed);
}

int Reading::letters() const {
    const int kept = m_store->value(lettersKey, sizes.first()).toInt();
    return sizes.contains(kept) ? kept : sizes.first();
}

void Reading::changeLetters(int by) {
    const qsizetype now = sizes.indexOf(letters()), last = sizes.size() - 1;
    m_store->setValue(lettersKey, sizes[by ? std::clamp<qsizetype>(now + by, 0, last) : (now + 1) % sizes.size()]);
    emit changed();
}

bool Reading::isOn(const QString &name, bool computers) const { return m_store->value(QStringLiteral("reading/") + name, computers).toBool(); }

bool Reading::isHighContrast() const { return isOn(QStringLiteral("contrast"), hints()->contrastPreference() == Qt::ContrastPreference::HighContrast); }

bool Reading::moves() const { return !isOn(QStringLiteral("stillness"), hints()->motionPreference() == Qt::MotionPreference::ReducedMotion); }

void Reading::turn(const QString &name, bool on) {
    m_store->setValue(QStringLiteral("reading/") + name, on);
    emit changed();
}
