#include "game_settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

namespace {
QRegularExpression lineOf(const QString &name) {
    return QRegularExpression(QStringLiteral(R"(^[ \t]*%1[ \t=]+(\w+)[^\n]*$)").arg(name), QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
}

QString contents(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}
}

QString gameSetting(const QString &file, const QString &name, const QString &otherwise) {
    QString value = otherwise;
    for (const auto &match : lineOf(name).globalMatch(contents(file)))
        value = match.captured(1).toLower();               // as for the game, the last line counts and capitals do not
    return value;
}

bool setGameSetting(const QString &file, const QString &name, const QString &value) {
    QString text = contents(file);
    const QString wanted = name + QStringLiteral(" = ") + value;
    const QRegularExpression line = lineOf(name);
    if (text.contains(line))
        text.replace(line, wanted);
    else
        text += (text.isEmpty() || text.endsWith(u'\n') ? QString() : QStringLiteral("\n")) + wanted + u'\n';
    QDir().mkpath(QFileInfo(file).path());
    QSaveFile saved(file);
    return saved.open(QIODevice::WriteOnly) && saved.write(text.toUtf8()) >= 0 && saved.commit();
}
