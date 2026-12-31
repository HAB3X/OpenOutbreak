#include "dates.h"

#include <QLocale>

namespace {
// No game of 2003 ran in PCSX2 before this year. An older date comes from a console's clock that nobody had set.
constexpr int FirstYearToBelieve = 2010;

QString american(const QDateTime &when, const QString &form) { return QLocale(QLocale::English, QLocale::UnitedStates).toString(when, form); }

bool isBelieved(const QDateTime &when) { return when.isValid() && when.date().year() >= FirstYearToBelieve && when.date() <= QDate::currentDate(); }

QString inWords(const QDateTime &when, int detail) {
    if (!isBelieved(when))
        return {};
    const qint64 days = when.date().daysTo(QDate::currentDate());
    const QString time = american(when, detail > 1 ? QStringLiteral(", h:mm:ss AP") : QStringLiteral(", h:mm AP"));
    if (days < 2)
        return (days == 0 ? QStringLiteral("Today") : QStringLiteral("Yesterday")) + time;
    return american(when, QStringLiteral("MMM d, yyyy")) + (detail > 0 ? time : QString());
}
}

QString dateInWords(const QDateTime &when) { return inWords(when, 0); }

QStringList datesInWords(const QList<QDateTime> &all) {
    QStringList words;
    for (const QDateTime &when : all) {
        int detail = 0;
        const auto readsTheSame = [&](const QDateTime &other) { return other != when && inWords(other, detail) == inWords(when, detail); };
        while (detail < 2 && std::any_of(all.begin(), all.end(), readsTheSame))
            detail++;
        words << inWords(when, detail);
    }
    return words;
}
