// The two lines of the game's own settings.txt (docs/SETTINGS.md) that the launcher shows and changes too: `language` and `original_mode`. The game can change
// both while it runs. The rest of the file is left as it is.
#pragma once

#include <QString>

QString gameSetting(const QString &file, const QString &name, const QString &otherwise);      // `otherwise`: when the file does not say
bool setGameSetting(const QString &file, const QString &name, const QString &value);
