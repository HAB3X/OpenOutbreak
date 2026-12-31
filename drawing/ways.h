// The way of something from where one step left it to where the next one did. A matrix is kept as the game has it: place * matrix, so its rows are
// where x, y, z and 1 go.
//
// A matrix is taken apart into a size, a turn and a place. The turn goes evenly along the shortest way round, never number by number, which
// would make a limb thinner on its way.
#pragma once

#include <stdbool.h>

typedef enum {
    // About the point that stays where it is: a bone about its joint. A mesh's bones have their middle far from that joint, and it must not matter.
    WAY_ABOUT_JOINT,
    // Straight on while it turns: what flies, falls or lies about.
    WAY_STRAIGHT,
} WayKind;

typedef struct Way {
    float from[4][4], to[4][4];
    bool still;                         // both are the same
    bool turns;                         // else nothing is known of its turn, and its numbers are mixed: it has no size at one end
    // Twice as many digits as the game's: rooms lie a hundred metres from the middle of the world, and the last digit of a turn is a millimetre there.
    double turn_from[4], turn_to[4];    // quaternions, the second on the nearer side
    double size_from[3][3], size_to[3][3];
    double half_angle;                  // of the turn, in radians
    double pivot[3], along[3];           // WAY_ABOUT_JOINT: from the place to the point that stays, and what is left of the move
} Way;

Way way_between(const float from[4][4], const float to[4][4], WayKind kind);
// At 0 it is `from` and at 1 it is `to`, to the last digit.
void way_at(const Way *way, float part, float result[4][4]);
// How far it turns, in degrees.
float way_turn(const Way *way);
// How far it takes this point of the thing.
float way_length(const Way *way, const float point[3]);

float mixed(float from, float to, float part);
