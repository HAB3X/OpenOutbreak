// Dates as the player reads them. Nothing comes back for a date that cannot be believed.
#pragma once

#include <QDateTime>
#include <QList>
#include <QStringList>

QString dateInWords(const QDateTime &when);                       // Today, 9:14 PM; Yesterday, 9:14 PM; Dec 26, 2026
QStringList datesInWords(const QList<QDateTime> &all);            // with the time, and with seconds, where two would read the same
