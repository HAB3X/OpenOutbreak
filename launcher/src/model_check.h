// Reads a character's file (.NBD): packed textures, the model and its skeleton. The game trusts every number in it, so a file from anywhere but the disc is
// checked to the last corner before the game gets it.
#pragma once

#include <QByteArray>
#include <QList>

struct Bundle {
    QList<QByteArray> textures;    // unpacked, each a TIM2 file
    QByteArray model, skeleton;
    bool isWhole = false;          // every section lies in the file and every texture could be unpacked
    bool lacksEnd = false;         // of a packed texture: the game would read on into what follows
};

Bundle readBundle(const QByteArray &file);
// Whether the game can use it: every size and place in the file, every number of a corner, a bone and a material.
bool isSoundCharacter(const QByteArray &file);
// Whether a model with this skeleton can take the place of the disc's: all its bones are there, with the same numbers and parents. The disc's may have more:
// the game lends them (platform/mods.c).
bool fitsSkeleton(const QByteArray &skeleton, const QByteArray &onDisc);
// The file with its textures packed anew, for one that lacks an end.
QByteArray withEnds(const QByteArray &file);
