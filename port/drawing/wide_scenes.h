/* How wide the scenes of the game may be shown: the moments in which its own cameras tell something, with black bars above and below. Decided by eye from
   pictures of every shot of the scenes that were played, at 21:9. A shot keeps one width from its first picture to its last. A scene without a row shows
   no more than on a TV. */
#ifndef WIDE_SCENES_H
#define WIDE_SCENES_H

#include "port/drawing/wide_cameras.h"

enum { ITS_END = 0xFFFF };

typedef struct WideShot {
    u16 scenario;
    u8 scene, part;                         /* gMsgWork.a and b */
    u16 from, to, widest;                   /* by the scene's clock, in 60ths of a second. The first row that fits counts. */
} WideShot;

static const WideShot wide_shots[] = {
    {1, 33, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* the police car in front of the bar: black only in windows */
    {1, 9, 0, 0, ITS_END, AS_WIDE_AS_21_9},             /* the policeman at the gate in the street */
    {1, 11, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* the policeman behind the apartment */
    {1, 13, 3, 95, 133, 2000},                          /* the man in front of the tanker: its wall ends at the right */
    {1, 13, 3, 0, ITS_END, AS_WIDE_AS_21_9},            /* the same scene: night sky */
    {1, 18, 1, 0, ITS_END, AS_WIDE_AS_21_9},            /* the megaphone in front of the hotel */
    {1, 18, 2, 0, ITS_END, AS_WIDE_AS_21_9},            /* everybody gets into the van */
    {1, 20, 1, 0, ITS_END, AS_WIDE_AS_21_9},            /* on the footbridge: night outside */
    {1, 23, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* the detonator: night sky */
    {1, 34, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* the time is over: he stands in the dark */
    {2, 0, 2, 415, 609, 1900},                          /* Hellfire: down the alley; at its start the wall ends at the right */
    {2, 0, 2, 0, ITS_END, AS_WIDE_AS_21_9},             /* the rest of that scene: night sky */
    {2, 2, 0, 0, ITS_END, AS_WIDE_AS_21_9},             /* the dying fireman in the boiler room */
    {35, 15, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* Below Freezing Point: over the bridge in the main shaft, and the bee */
    {35, 20, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* the frozen hand at the control panel */
    {41, 1, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* Decisions, decisions: George finds the letter in the shelter */
    {41, 2, 6, 0, ITS_END, AS_WIDE_AS_21_9},            /* the university at night */
    {41, 3, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* Greg's note in the study behind the deer */
    {41, 42, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* the machine loses its power */
    {41, 5, 0, 564, 911, 1500},                         /* Greg from behind: the lit floor has an edge on both sides */
    {41, 5, 0, 0, ITS_END, AS_WIDE_AS_21_9},            /* the rest of that scene */
    {41, 29, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* Thanatos in front of the gate */
    {41, 30, 1, 0, ITS_END, AS_WIDE_AS_21_9},           /* the helicopter, with the names of who made the scenarios: night sky */
    {41, 31, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* Thanatos jumps down once more */
    {28, 11, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* The Hive: the chain comes off the boat, walls and the grating */
    {28, 13, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* the boat's engine from above */
    {28, 12, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* the boat through the canal, walls or dark on both sides */
    {28, 15, 0, 0, ITS_END, AS_WIDE_AS_21_9},           /* the way out through the water: walls; the dark strip at the left lies between two of them */
    {6, 1, 2, 0, ITS_END, AS_WIDE_AS_21_9},             /* End of the Road: Kevin and the others wait in the corridor */
};

#endif
