// Putting a memory card image from another PS2 program (PCSX2's .ps2 files) in as a game's own card, so a player's saves come
// with them. The game keeps its card as memcards/port0.ps2 in its settings folder: 16,384 pages of 528 bytes (a page's 512
// bytes of data, then its spare area with the ECC), the layout PCSX2 uses too (ps2-native-runtime's mc2.cpp has the format).
#pragma once

#include <QString>

// The size of a card image the game can use, in bytes
constexpr qint64 CardImageBytes = 16384 * 528;

// What is wrong with `file` as a card image, in words for the player; empty when it can be used. Only the size and the first
// 28 bytes (the format's name) are checked: the game checks the rest when it reads the card.
QString CardImageProblem(const QString& file);

// Makes `file` the game's card. The card it replaces is moved to memcards/backups under the game's own backup name ("port0
// 2026-10-22 20-50-15.ps2"), so nothing is lost. On a false result `error` says why and the game's card is as it was.
bool ImportCard(const QString& file, const QString& settingsFolder, QString& error);
