// The game's own painted pictures, from the player's disc image while the launcher runs. Nothing of them is kept. File 2's disc has scenes and pictures of
// the cast, which fill the window; File 1's has people and creatures on a plain ground, which is taken away, so that they stand on ours.
#pragma once

#include <QImage>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QStringList>

struct Artwork {
    enum Way { Fills, AtTheRight, Stands };      // cut to the window; in full height, its own black going on to the left; alone on our ground
    int game = 0;                  // on whose disc it is: 1 or 2
    int number = 0;                // pri_g117.tex, gallery01.tm2
    Way way = Fills;
    QPointF middle{0.5, 0.5};      // the part that has to be seen, from 0 to 1
    QRect cut{};                   // the part that is used, in the picture's dots: without lettering that would stand behind the menu. Empty for all of it
    QString name() const { return QStringLiteral("%1/%2").arg(game).arg(number); }
};

// All pictures of a game, by name
QStringList artworksOf(int game);
// The one of this name; its game is 0 when there is none
Artwork artworkOf(const QString &name);
// Its picture, ready to be shown: enlarged with care, or small for a list. Null when the image does not have it.
QImage readArtwork(const QString &disc, const Artwork &artwork, bool isSmall);
