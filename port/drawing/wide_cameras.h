/* What each camera of a room may show in a picture wider than the TV's. A set often ends just beside the game's own picture. And a camera's list leaves out parts
   of the room: some because they cannot be seen from it on a TV, but some because they stand in front of the camera. The rows were decided by eye, one by
   one, from the pictures and numbers of tools/wide_rooms.py. A camera without a row shows no more than on a TV. */
#ifndef WIDE_CAMERAS_H
#define WIDE_CAMERAS_H

enum { AS_WIDE_AS_21_9 = 2333, AS_WIDE_AS_16_9 = 1778, AS_ON_A_TV = 1333 };     /* thousandths of the height */
enum { MOST_OPENED = 17 };

typedef struct WideCamera {
    u16 scenario;
    u8 room, variant, camera;
    u16 widest;
    u8 opened[1 + MOST_OPENED];             /* how many parts that the camera's list leaves out are shown, and which */
} WideCamera;

static const WideCamera wide_cameras[] = {
    /* scenario, room, variant, camera, widest, opened parts */
    /* Outbreak. No rows: room 1 camera 9, 8 camera 3 and 13 camera 3 look into nothing on a TV already, and no played way has shown them. */
    {1, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 0, 8, 1968, {0}},                                   /* set ends */
    {1, 1, 1, 0, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 1, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 1, 1, 3, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 1, 1, 5, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 6, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 7, AS_WIDE_AS_21_9, {0}},                        /* complete: night behind the windows, as on a TV */
    {1, 1, 1, 8, 1968, {0}},                                   /* set ends */
    {1, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 3, 0, 0, 1651, {0}},                                   /* set ends */
    {1, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 4, 0, 0, AS_ON_A_TV, {0}},                             /* a lamp without its holder */
    {1, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 0, 1522, {0}},                                   /* set ends */
    {1, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete, looked at in play: the sweep stands where nobody can */
    {1, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 6, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 7, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 8, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 9, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 5, 0, 10, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 5, 0, 11, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 5, 0, 12, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 5, 0, 13, 2245, {0}},                                  /* set ends */
    {1, 5, 0, 14, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 5, 0, 15, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 6, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 6, 0, 4, AS_ON_A_TV, {0}},                             /* nothing behind the shutters */
    {1, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete: empty places as on a TV */
    {1, 7, 0, 1, AS_ON_A_TV, {0}},                             /* set ends */
    {1, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 8, 0, 0, AS_ON_A_TV, {0}},                             /* set ends */
    {1, 8, 0, 1, 1937, {0}},                                   /* set ends */
    {1, 8, 0, 2, AS_ON_A_TV, {0}},                             /* set ends */
    {1, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {1, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 10, 0, 1, 1459, {0}},                                  /* set ends */
    {1, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 11, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {1, 11, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {1, 11, 0, 12, 1437, {0}},                                 /* set ends */
    {1, 11, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {1, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 12, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 12, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {1, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 2, 1383, {0}},                                  /* set ends */
    {1, 14, 0, 3, AS_ON_A_TV, {0}},                            /* set ends */
    {1, 14, 0, 4, 1397, {0}},                                  /* set ends */
    {1, 14, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 8, 1857, {0}},                                  /* set ends */
    {1, 14, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 14, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {1, 14, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {1, 14, 0, 12, 1593, {0}},                                 /* set ends */
    {1, 14, 0, 13, 1441, {0}},                                 /* set ends */
    {1, 15, 0, 0, 1897, {0}},                                  /* set ends */
    {1, 15, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 16, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the lift's floor is empty, as on a TV */
    {1, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: the lift's floor is empty, as on a TV */
    {1, 16, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 17, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 17, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 17, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 17, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: the lift's floor is empty, as on a TV */
    {1, 17, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: night behind the window, as on a TV */
    {1, 18, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 18, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 18, 0, 2, 1928, {0}},                                  /* set ends */
    {1, 18, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 18, 0, 4, 1754, {0}},                                  /* set ends */
    {1, 18, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 19, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 19, 0, 1, AS_WIDE_AS_21_9, {17, 7, 8, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43}}, /* complete with the houses at the right */
    {1, 19, 0, 2, 1406, {0}},                                  /* set ends */
    {1, 20, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 0, 1, 1758, {0}},                                  /* set ends */
    {1, 20, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 0, 3, AS_WIDE_AS_16_9, {0}},                       /* set ends */
    {1, 20, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 1, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 1, 1, 1758, {0}},                                  /* set ends */
    {1, 20, 1, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 1, 3, AS_WIDE_AS_16_9, {0}},                       /* set ends */
    {1, 20, 1, 4, AS_WIDE_AS_21_9, {0}},                       /* complete, and nearly black */
    {1, 20, 2, 0, 1741, {0}},                                  /* set ends */
    {1, 20, 2, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 2, 2, 2299, {0}},                                  /* set ends */
    {1, 20, 2, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 2, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 20, 2, 5, 2299, {0}},                                  /* set ends */
    {1, 20, 2, 6, 2071, {0}},                                  /* set ends */
    {1, 20, 2, 7, 1897, {0}},                                  /* set ends */
    {1, 21, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 21, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 21, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 21, 1, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 21, 1, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 21, 1, 2, 1464, {0}},                                  /* set ends */
    {1, 22, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 3, 1526, {0}},                                  /* set ends */
    {1, 22, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 6, 1379, {0}},                                  /* set ends */
    {1, 22, 0, 7, 1674, {0}},                                  /* set ends */
    {1, 22, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 22, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 0, 1843, {0}},                                  /* set ends */
    {1, 23, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 2, 1955, {0}},                                  /* set ends */
    {1, 23, 0, 3, 1611, {0}},                                  /* set ends */
    {1, 23, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 23, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {1, 24, 0, 0, 1674, {0}},                                  /* set ends */
    {1, 24, 0, 1, 1928, {0}},                                  /* set ends */
    {1, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky, as on a TV */
    {1, 24, 0, 3, 1650, {0}},                                  /* set ends */
    {1, 24, 0, 4, 1674, {0}},                                  /* set ends */
    {1, 25, 0, 0, AS_WIDE_AS_16_9, {0}},                       /* set ends */
    {1, 25, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {1, 25, 0, 2, AS_WIDE_AS_16_9, {0}},                       /* complete: empty places as on a TV */
    {1, 25, 0, 3, 1688, {0}},                                  /* set ends */
    {1, 25, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    /* The hive. No rows, for they look into nothing on a TV already: room 2, camera 2; room 4, camera 3; room 9, camera 5; room 22, camera 5;
             room 32, camera 2; room 33, variant 1, camera 4; room 34, camera 3. */
    {28, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete from the stairs; empty only from beyond their upper end, where nobody gets */
    {28, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {28, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 4, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {28, 4, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 5, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 6, 0, 1, 1571, {0}},                                  /* set ends */
    {28, 6, 0, 2, 1553, {0}},                                  /* set ends */
    {28, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* the buttons of the lift, on black as on a TV */
    {28, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 8, 0, 7, AS_ON_A_TV, {0}},                            /* set ends */
    {28, 9, 0, 0, 1629, {0}},                                  /* set ends */
    {28, 9, 0, 1, 1915, {0}},                                  /* set ends */
    {28, 9, 0, 2, 1357, {0}},                                  /* set ends */
    {28, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {28, 9, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* the buttons of the lift, on black as on a TV */
    {28, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 11, 0, 0, 1848, {0}},                                 /* set ends */
    {28, 11, 0, 1, 1857, {0}},                                 /* set ends */
    {28, 11, 0, 2, 1553, {0}},                                 /* set ends */
    {28, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 11, 1, 0, 1848, {0}},                                 /* set ends */
    {28, 11, 1, 1, 1857, {0}},                                 /* set ends */
    {28, 11, 1, 2, 1566, {0}},                                 /* set ends */
    {28, 11, 1, 3, 2250, {0}},                                 /* set ends */
    {28, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 12, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 12, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 12, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 12, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 12, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 14, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 16, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 16, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 16, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 22, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 22, 0, 1, 1406, {0}},                                 /* set ends */
    {28, 22, 0, 2, AS_ON_A_TV, {0}},                           /* set ends */
    {28, 22, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 22, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {28, 24, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 24, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 25, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 25, 0, 1, 1638, {0}},                                 /* set ends */
    {28, 25, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 25, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {28, 26, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 26, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 27, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 27, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 27, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 27, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 28, 0, 0, AS_ON_A_TV, {0}},                           /* set ends */
    {28, 28, 0, 1, AS_ON_A_TV, {0}},                           /* set ends */
    {28, 28, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 28, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 28, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 28, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 29, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 30, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 30, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 30, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 30, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {28, 30, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 31, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 31, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 32, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 32, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 32, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {28, 32, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 32, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 32, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 33, 1, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {28, 34, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {28, 34, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {28, 34, 0, 2, 1379, {0}},                                 /* set ends */
    {28, 34, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {28, 34, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    /* Hellfire. Every camera has a row. */
    {2, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {2, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {2, 27, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 27, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 27, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 27, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {2, 27, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 28, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 28, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 0, AS_ON_A_TV, {0}},                            /* set ends */
    {2, 29, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 29, 0, 10, 1669, {0}},                                 /* set ends */
    {2, 29, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 14, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete: down through the burnt floor */
    {2, 29, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 21, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 22, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 29, 0, 23, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 30, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 30, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 30, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 30, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 30, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 31, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 32, 0, 0, AS_WIDE_AS_16_9, {0}},                       /* set ends */
    {2, 32, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 32, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 32, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 32, 0, 4, 1433, {0}},                                  /* set ends */
    {2, 32, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 33, 0, 0, 1388, {0}},                                  /* set ends */
    {2, 33, 0, 1, 1441, {0}},                                  /* set ends */
    {2, 33, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 34, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 34, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 34, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 34, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {2, 35, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 35, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 36, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 36, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 36, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 36, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 37, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 37, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 37, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 37, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 38, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 38, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 38, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 38, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 40, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 40, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 40, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 40, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 40, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 41, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 41, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 41, 0, 2, 2116, {0}},                                  /* set ends */
    {2, 41, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 42, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 42, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 43, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 43, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 43, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 43, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 43, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 44, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 44, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 44, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 44, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 45, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 46, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 47, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 48, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 48, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 48, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 48, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 49, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 49, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 50, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 50, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 50, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 50, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 51, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 51, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {2, 51, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky, as on a TV */
    {2, 51, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    /* Decisions, decisions. No rows, for they look into nothing on a TV already: room 1, camera 4; room 10, cameras 5, 13 and 16; room 36, cameras 2 and 5;
             room 37, cameras 1 and 3; room 54, camera 6; room 57, camera 2; room 80, camera 14; room 93, camera 0; room 95, camera 2. Room 73 has no script:
             nobody comes there. */
    {41, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 3, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 5, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {41, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {41, 6, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {41, 6, 0, 7, 1776, {0}},                                  /* set ends */
    {41, 6, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {41, 6, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 6, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 6, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 6, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the tunnel ends in the dark, as on a TV */
    {41, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: the tunnel ends in the dark, as on a TV */
    {41, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {41, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {41, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 10, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 10, 0, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 36, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {41, 37, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 37, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 37, 0, 4, 1803, {0}},                                 /* set ends */
    {41, 37, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 37, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 38, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 38, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 38, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: the tunnel ends in the dark, as on a TV */
    {41, 38, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 38, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: the tunnel ends in the dark, as on a TV */
    {41, 38, 0, 5, 2178, {0}},                                 /* set ends */
    {41, 50, 0, 0, AS_ON_A_TV, {0}},                           /* set ends */
    {41, 50, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 50, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 50, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 50, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 51, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 51, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 52, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 52, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 52, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 54, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 54, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 55, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 55, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 55, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 55, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 55, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 56, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 56, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 56, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 56, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 57, 0, 0, AS_ON_A_TV, {0}},                           /* a wall in front of the camera ends */
    {41, 57, 0, 1, 2000, {0}},                                 /* set ends */
    {41, 57, 0, 3, AS_WIDE_AS_21_9, {1, 25}},                  /* complete with the wall at the right */
    {41, 58, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 58, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 59, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 59, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 59, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 59, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 60, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 60, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 60, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 60, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 60, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 61, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 61, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 61, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 61, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 61, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 61, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 61, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 62, 0, 0, AS_ON_A_TV, {0}},                           /* set ends */
    {41, 63, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 63, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 63, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 63, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 63, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete: empty places as on a TV */
    {41, 63, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 65, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 65, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 70, 0, 0, 1857, {0}},                                 /* set ends; as variant 1 */
    {41, 70, 0, 1, 1669, {0}},                                 /* set ends */
    {41, 70, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 70, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 70, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 70, 1, 0, 1857, {0}},                                 /* set ends */
    {41, 70, 1, 1, 1669, {0}},                                 /* set ends */
    {41, 70, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 70, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 70, 1, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 1, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 70, 1, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: the sky is the clear colour, as on a TV */
    {41, 71, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 71, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 71, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 71, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 71, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 1, 2169, {0}},                                 /* set ends */
    {41, 72, 0, 2, 1900, {0}},                                 /* set ends */
    {41, 72, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 72, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 12, 1482, {0}},                                /* set ends */
    {41, 72, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 72, 0, 19, 1397, {0}},                                /* set ends */
    {41, 74, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 74, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 76, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 76, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 76, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 76, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 76, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {41, 76, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 77, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 77, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 77, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 1, 1816, {0}},                                 /* set ends */
    {41, 78, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 78, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 78, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* the buttons of the lift, on black as on a TV */
    {41, 78, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 80, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 80, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 19, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 20, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 21, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 22, AS_WIDE_AS_21_9, {0}},                     /* complete: empty places as on a TV */
    {41, 80, 0, 23, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 24, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 80, 0, 25, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {41, 81, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 81, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 81, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 81, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 81, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 82, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 82, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 82, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 82, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 82, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 83, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 83, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 84, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 84, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 84, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 84, 0, 3, 1459, {0}},                                 /* set ends */
    {41, 84, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 85, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 85, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 85, 0, 2, 1406, {0}},                                 /* set ends */
    {41, 85, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 85, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 85, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 86, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 87, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 88, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 88, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 88, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 88, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 89, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 2, 2160, {0}},                                 /* set ends */
    {41, 91, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 91, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 93, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 93, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 93, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 93, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 93, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 94, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 94, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 94, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* the buttons of the lift, on black as on a TV */
    {41, 95, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 95, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 96, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 0, 1660, {0}},                                 /* set ends */
    {41, 97, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 97, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 98, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 98, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 98, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {41, 98, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {41, 98, 0, 4, AS_ON_A_TV, {0}},                           /* set ends */
    /* Below freezing point. No rows, for they look into nothing on a TV already: room 15, camera 1; room 20, camera 2; room 28, variant 1, camera 5. */
    {35, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the tunnel ends in the dark, as on a TV */
    {35, 1, 0, 1, 1718, {0}},                                  /* set ends */
    {35, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {35, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 2, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 2, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 4, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 6, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 8, 0, 255, AS_WIDE_AS_16_9, {0}},                     /* at a door: the wall ends at the upper right */
    {35, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places as on a TV */
    {35, 9, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {35, 9, 0, 9, 1383, {0}},                                  /* set ends */
    {35, 9, 0, 10, 2080, {0}},                                 /* set ends */
    {35, 9, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 9, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 10, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 13, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 15, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 17, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 17, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {35, 18, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 19, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 19, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 19, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 19, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 20, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 20, 0, 1, AS_ON_A_TV, {0}},                           /* set ends */
    {35, 21, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 21, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 21, 0, 2, 2227, {0}},                                 /* set ends */
    {35, 22, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 22, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 23, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 24, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 25, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 26, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 26, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {35, 26, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 26, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 26, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {35, 26, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 26, 0, 6, 1968, {0}},                                 /* set ends */
    {35, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 27, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 28, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 30, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 32, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 32, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 32, 0, 2, 1665, {0}},                                 /* set ends */
    {35, 32, 0, 3, 1758, {0}},                                 /* set ends */
    {35, 32, 0, 4, 1850, {0}},                                 /* set ends */
    {35, 32, 0, 5, 1955, {0}},                                 /* set ends */
    {35, 32, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: empty places as on a TV */
    {35, 32, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 32, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {35, 32, 0, 9, 1696, {0}},                                 /* set ends */
    /* File 2: Wild Things */
    {40, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete, from the middle and both ends of its way: wall, street and house go on; night sky */
    {40, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: the zoo's gate between its walls; night sky */
    /* No rows, for they look into nothing on a TV already: room 3, camera 8; room 7, camera 8; room 7, camera 9; room 7, camera 10; room 7, camera
       11; room 19, camera 9; room 19, camera 12; room 23, camera 8; room 24, camera 8; room 27, camera 4; room 27, variant 1,
       camera 4. */
    {40, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 1, 0, 9, 1794, {0}},                                  /* set ends */
    {40, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 2, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 3, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 0, 4, 1424, {0}},                                  /* set ends */
    {40, 4, 0, 5, 2031, {0}},                                  /* set ends */
    {40, 4, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 4, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 4, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 1, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 1, 1, 2107, {0}},                                  /* set ends */
    {40, 4, 1, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 1, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 1, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 4, 1, 5, 2031, {0}},                                  /* set ends */
    {40, 4, 1, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 5, 0, 1, 1370, {0}},                                  /* set ends */
    {40, 5, 0, 2, 1401, {0}},                                  /* set ends */
    {40, 5, 0, 3, AS_ON_A_TV, {0}},                            /* set ends */
    {40, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 5, 0, 5, AS_ON_A_TV, {0}},                            /* set ends */
    {40, 6, 0, 0, 1477, {0}},                                  /* set ends */
    {40, 6, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 6, 0, 6, AS_ON_A_TV, {0}},                            /* set ends */
    {40, 6, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 6, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 6, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {40, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 7, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {40, 8, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 8, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 12, 0, 1, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 12, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 12, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 12, 0, 10, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 12, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 12, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 12, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 12, 0, 14, 1571, {0}},                                /* set ends */
    {40, 12, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 12, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 12, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 12, 0, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 14, 0, 1, 1348, {0}},                                 /* set ends */
    {40, 14, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 14, 0, 3, 2258, {0}},                                 /* set ends */
    {40, 15, 0, 0, 2241, {0}},                                 /* set ends */
    {40, 15, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 0, 0, 2200, {0}},                                 /* set ends */
    {40, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 16, 0, 2, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 16, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 16, 0, 5, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 16, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 0, 7, 1540, {0}},                                 /* set ends */
    {40, 16, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 0, 10, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 0, 11, 1410, {0}},                                /* set ends */
    {40, 16, 0, 12, 1495, {0}},                                /* set ends */
    {40, 16, 0, 13, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 16, 0, 15, 1531, {0}},                                /* set ends */
    {40, 16, 0, 16, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 0, 17, 1919, {0}},                                /* set ends */
    {40, 16, 0, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 16, 0, 19, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 0, 20, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 16, 1, 0, 2200, {0}},                                 /* set ends */
    {40, 16, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 16, 1, 2, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 16, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 16, 1, 5, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 16, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 1, 7, 1540, {0}},                                 /* set ends */
    {40, 16, 1, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 1, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 16, 1, 10, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 1, 11, 1410, {0}},                                /* set ends */
    {40, 16, 1, 12, 1495, {0}},                                /* set ends */
    {40, 16, 1, 13, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 1, 14, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 16, 1, 15, 1531, {0}},                                /* set ends */
    {40, 16, 1, 16, AS_ON_A_TV, {0}},                          /* set ends */
    {40, 16, 1, 17, 1919, {0}},                                /* set ends */
    {40, 16, 1, 18, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 16, 1, 19, 1531, {0}},                                /* set ends */
    {40, 18, 0, 0, 1343, {0}},                                 /* set ends */
    {40, 18, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 18, 0, 7, AS_ON_A_TV, {0}},                           /* looks into nothing on a TV already */
    {40, 18, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 19, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 19, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 21, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 21, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 21, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 21, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 23, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 2, 1401, {0}},                                 /* set ends */
    {40, 23, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 23, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 0, 1669, {0}},                                 /* set ends */
    {40, 24, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 24, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 15, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 24, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {40, 25, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 2, AS_WIDE_AS_16_9, {0}},                      /* set ends */
    {40, 25, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 25, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 25, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 25, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 26, 0, 0, 1428, {0}},                                 /* set ends */
    {40, 26, 0, 1, 1339, {0}},                                 /* set ends */
    {40, 26, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 26, 0, 3, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 26, 0, 4, 1464, {0}},                                 /* set ends */
    {40, 26, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 26, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 26, 0, 7, 1339, {0}},                                 /* set ends */
    {40, 26, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 26, 0, 9, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 26, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 1, AS_ON_A_TV, {0}},                           /* set ends */
    {40, 27, 1, 2, AS_WIDE_AS_16_9, {0}},                      /* set ends */
    {40, 27, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {40, 27, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {40, 27, 1, 9, 1616, {0}},                                 /* set ends */
    {40, 27, 1, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky and shining floors as on a TV */
    /* File 2: the training ground. No rows, for they look into nothing on a TV already: room 1, camera 9; room 13, camera 3. */
    {20, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {20, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {20, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {20, 5, 0, 0, 1522, {0}},                                  /* set ends */
    {20, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 2, AS_ON_A_TV, {0}},                            /* looks into nothing on a TV already */
    {20, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 14, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 5, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 11, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {20, 11, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {20, 11, 0, 12, 1437, {0}},                                /* set ends */
    {20, 11, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {20, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {20, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 3, AS_ON_A_TV, {0}},                           /* the set ends inside the TV's part already */
    {20, 14, 0, 4, 1397, {0}},                                 /* set ends */
    {20, 14, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 7, 1526, {0}},                                 /* set ends */
    {20, 14, 0, 8, 1857, {0}},                                 /* set ends */
    {20, 14, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {20, 14, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {20, 14, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {20, 14, 0, 12, 1593, {0}},                                /* set ends */
    {20, 14, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete */
    /* File 2: Underbelly. No rows: camera 7 of room 31, and 2, 3, 7 and 9 of its variant 3. The sweep stands where nobody can, and no played way has shown them. */
    {10, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 3, 0, 1, 1906, {0}},                                  /* a gap behind the railing */
    {10, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 3, 0, 3, AS_ON_A_TV, {0}},                            /* a hole under the stairs */
    {10, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 7, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {10, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: the hole in the floor is there on a TV as well */
    {10, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 11, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 15, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 16, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 16, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 16, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 17, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 18, 0, 0, AS_WIDE_AS_21_9, {1, 7}},                   /* complete with the stairs behind the railing */
    {10, 18, 0, 1, AS_WIDE_AS_21_9, {2, 7, 8}},                /* the same, with both stairs */
    {10, 18, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 18, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: the hole beside the alarm is there on a TV as well */
    {10, 22, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 22, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 22, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 22, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 22, 1, 9, AS_WIDE_AS_21_9, {0}},                      /* the same */
    {10, 22, 1, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 22, 1, 11, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 22, 1, 12, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 24, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 24, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 25, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 30, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: night behind the windows, as on a TV */
    {10, 30, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: night behind the windows, as on a TV */
    {10, 30, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: night behind the windows, as on a TV */
    {10, 30, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: night behind the windows, as on a TV */
    {10, 30, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: night behind the windows, as on a TV */
    {10, 31, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete, looked at in play: the sweep stands where nobody can */
    {10, 31, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 31, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 3, AS_WIDE_AS_21_9, {0}},                      /* the same */
    {10, 31, 1, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 1, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 31, 2, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 3, AS_WIDE_AS_21_9, {0}},                      /* the same */
    {10, 31, 2, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 9, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 2, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 31, 3, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 8, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {10, 31, 3, 10, AS_WIDE_AS_21_9, {0}},                     /* complete */
    {10, 32, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: the shafts in the floor are empty on a TV as well */
    {10, 32, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: the shafts in the floor are empty on a TV as well */
    {10, 32, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: the shafts in the floor are empty on a TV as well */
    {10, 32, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: the shafts in the floor are empty on a TV as well */
    /* File 2: Flashback, the views that the played way shows */
    {26, 1, 0, 0, AS_ON_A_TV, {0}},                            /* left: the wood beside the cabin ends */
    {26, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 3, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 3, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 3, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 3, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 3, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 3, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 4, 0, 0, 2294, {0}},                                  /* left: a strip of the wood */
    {26, 4, 0, 1, 1522, {0}},                                  /* right: the wood behind the fallen tree ends */
    {26, 4, 0, 2, 1970, {0}},                                  /* right: the rock under the bridge ends */
    {26, 4, 0, 3, 2169, {0}},                                  /* right: the wood ends */
    {26, 5, 0, 0, 1580, {0}},                                  /* right: no trees behind the slope */
    {26, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and mist between things, as on a TV */
    {26, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and mist between things, as on a TV */
    {26, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 6, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 6, 0, 4, 1486, {0}},                                  /* right: a strip of floor below the stairs */
    {26, 6, 0, 5, 1861, {0}},                                  /* right: the floor ends */
    {26, 6, 0, 6, 1883, {0}},                                  /* right: the wall beside the window ends */
    {26, 6, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 7, 0, 0, 1580, {0}},                                  /* right: a crack between the floor and the wall */
    {26, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 8, 0, 0, 1736, {0}},                                  /* right: the wall behind the barricade */
    {26, 8, 0, 1, AS_ON_A_TV, {0}},                            /* left: the wall beside the camera */
    {26, 8, 0, 2, AS_ON_A_TV, {0}},                            /* right: the wall beside the cupboard */
    {26, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places behind the window, as on a TV */
    {26, 9, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 1, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 1, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 1, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 9, 1, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: empty places behind the window, as on a TV */
    {26, 9, 1, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {26, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 11, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 12, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 14, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 14, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 15, 0, 2, 1879, {0}},                                 /* right: a hole above the root */
    {26, 15, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 15, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 15, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 16, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 16, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 17, 1, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 19, 0, 0, 1379, {0}},                                 /* left: a hole in the ceiling */
    {26, 19, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 20, 0, 0, 1980, {0}},                                 /* right: the wall behind the pillar; cracks as on a TV */
    {26, 20, 0, 2, 1486, {0}},                                 /* right: the floor behind the wall in front of the camera */
    {26, 20, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 20, 1, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 21, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 21, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 21, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 21, 0, 3, 1575, {0}},                                 /* left: the wall ends */
    {26, 21, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 21, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 22, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 22, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 22, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 22, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 22, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 23, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 23, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 24, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 24, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 24, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 24, 1, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 24, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 25, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 25, 0, 1, 1937, {0}},                                 /* right: a gap beside the wall */
    {26, 25, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 25, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 25, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 26, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 26, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 26, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 26, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 26, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 26, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 26, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    {26, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {26, 27, 1, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and mist between things, as on a TV */
    /* File 2: Elimination 1, the rooms its script shows. No row, for it looks into nothing on a TV already: room 1, camera 14. */
    {29, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {29, 1, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 21, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 22, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 23, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 24, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 1, 0, 25, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {29, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    /* File 2: Showdown 1. No rows, for they look into nothing on a TV already: room 2, camera 4; room 4, camera 14. */
    {21, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 1, 0, 2, 1665, {0}},                                  /* set ends */
    {21, 1, 0, 3, 1758, {0}},                                  /* set ends */
    {21, 1, 0, 4, 1450, {0}},                                  /* set ends */
    {21, 1, 0, 5, 1955, {0}},                                  /* set ends */
    {21, 1, 0, 6, AS_ON_A_TV, {0}},                            /* a hole of the TV's own picture would grow */
    {21, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 1, 0, 9, 1696, {0}},                                  /* set ends */
    {21, 1, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 1, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 2, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 3, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 4, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 21, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 22, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 23, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 4, 0, 24, AS_WIDE_AS_21_9, {0}},                      /* complete: the roof is missing, as on a TV */
    {21, 4, 0, 25, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {21, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {21, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    /* File 2: Elimination 3, the rooms its script shows. No row, for it looks into nothing on a TV already: room 1, camera 9. */
    {27, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {27, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {27, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: windows and shining floors as on a TV */
    {27, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {27, 2, 0, 0, 1580, {0}},                                  /* set ends */
    {27, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    /* File 2: Elimination 2, the rooms its script shows. No rows, for they look into nothing on a TV already: room 1, camera 5; room 1, camera 8. */
    {30, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky and wet street as on a TV */
    {30, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky and wet street as on a TV */
    {30, 1, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky and wet street as on a TV */
    {30, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky and wet street as on a TV */
    {30, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {30, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {30, 1, 0, 7, 1777, {0}},                                  /* set ends */
    {30, 1, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky and wet street as on a TV */
    {30, 1, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: night sky and wet street as on a TV */
    {30, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {30, 15, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {30, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {30, 15, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {30, 15, 0, 4, 1433, {0}},                                 /* set ends */
    {30, 15, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    /* File 2: Showdown 2. No row for 7.4, for it looks into nothing. */
    {22, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 1, AS_ON_A_TV, {0}},                            /* a hole of the TV's own picture would grow */
    {22, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 7, 1526, {0}},                                  /* set ends */
    {22, 6, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {22, 6, 0, 10, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {22, 6, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 14, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {22, 6, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {22, 6, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {22, 6, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {22, 6, 0, 20, 1388, {0}},                                 /* set ends */
    {22, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {22, 7, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {22, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {22, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {22, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {22, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {22, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {22, 9, 0, 1, 1778, {0}},                                  /* set ends */
    {22, 9, 0, 2, 1778, {0}},                                  /* set ends */
    {22, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {22, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {22, 9, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {22, 9, 0, 6, 1778, {0}},                                  /* set ends */
    {22, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 6, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {22, 10, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {22, 10, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 15, AS_ON_A_TV, {0}},                          /* a hole of the TV's own picture would grow */
    {22, 10, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {22, 10, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    /* File 2: Showdown 3. Rooms 2 to 5 are those of Showdown 1 and 6 to 10 those of Showdown 2, with the same cameras. No row for 7.4, for it looks into nothing. */
    {23, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 1, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 1, 0, 2, 1665, {0}},                                  /* set ends */
    {23, 1, 0, 3, 1758, {0}},                                  /* set ends */
    {23, 1, 0, 4, 1450, {0}},                                  /* set ends */
    {23, 1, 0, 5, 1955, {0}},                                  /* set ends */
    {23, 1, 0, 6, AS_ON_A_TV, {0}},                            /* a hole of the TV's own picture would grow */
    {23, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 1, 0, 9, 1696, {0}},                                  /* set ends */
    {23, 1, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 1, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 2, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 3, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 4, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 21, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 22, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 23, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 4, 0, 24, AS_WIDE_AS_21_9, {0}},                      /* complete: the roof is missing, as on a TV */
    {23, 4, 0, 25, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 1, AS_ON_A_TV, {0}},                            /* a hole of the TV's own picture would grow */
    {23, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 7, 1526, {0}},                                  /* set ends */
    {23, 6, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {23, 6, 0, 10, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {23, 6, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 14, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {23, 6, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {23, 6, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 6, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete: windows and shining floors as on a TV */
    {23, 6, 0, 20, 1388, {0}},                                 /* set ends */
    {23, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {23, 7, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete: sky and shining floors as on a TV */
    {23, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {23, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {23, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {23, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: the shafts in the floor are empty on a TV as well */
    {23, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {23, 9, 0, 1, 1778, {0}},                                  /* set ends */
    {23, 9, 0, 2, 1778, {0}},                                  /* set ends */
    {23, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {23, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {23, 9, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: sky as on a TV */
    {23, 9, 0, 6, 1778, {0}},                                  /* set ends */
    {23, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 6, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {23, 10, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 8, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 9, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 10, 0, 10, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 11, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 12, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 13, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 14, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 15, AS_ON_A_TV, {0}},                          /* a hole of the TV's own picture would grow */
    {23, 10, 0, 16, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 10, 0, 17, AS_WIDE_AS_21_9, {0}},                     /* complete: sky as on a TV */
    {23, 11, 0, 0, 2196, {0}},                                 /* set ends */
    {23, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 11, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 11, 0, 3, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {23, 11, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {23, 11, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 11, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete: sky as on a TV */
    {23, 11, 0, 7, AS_ON_A_TV, {0}},                           /* a hole of the TV's own picture would grow */
    {23, 11, 0, 8, 1683, {0}},                                 /* set ends */
    /* File 2: Desperate Times. No rows: room 1 cameras 1 and 2, 9 camera 5, 10 camera 1, 18 camera 2 and 23 cameras 2 and 3 look into nothing on a TV already. */
    {15, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 12, AS_WIDE_AS_21_9, {0}},                      /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 13, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 14, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 15, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 16, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 17, AS_WIDE_AS_21_9, {0}},                      /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 18, AS_WIDE_AS_21_9, {0}},                      /* complete: the floor mirrors the room, as on a TV */
    {15, 1, 0, 19, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 1, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: night behind the windows, as on a TV */
    {15, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: the floor mirrors the room, as on a TV */
    {15, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: night behind the windows, as on a TV */
    {15, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete: the night shows between things, as on a TV */
    {15, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 3, 1, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 1, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 1, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 3, 1, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 4, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 4, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 4, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 4, 2031, {0}},                                  /* a gap beside the blinds */
    {15, 5, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 5, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 6, 0, 0, AS_ON_A_TV, {0}},                            /* set ends */
    {15, 6, 0, 1, AS_ON_A_TV, {0}},                            /* set ends */
    {15, 6, 0, 2, 1611, {0}},                                  /* set ends */
    {15, 6, 0, 3, 2000, {0}},                                  /* set ends */
    {15, 6, 0, 4, 1446, {0}},                                  /* set ends */
    {15, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 7, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 7, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 7, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: the night shows between things, as on a TV */
    {15, 8, 0, 1, 2133, {0}},                                  /* set ends */
    {15, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 8, 0, 3, 1852, {0}},                                  /* set ends beside the fire */
    {15, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 8, 0, 5, 1468, {0}},                                  /* set ends */
    {15, 8, 0, 6, AS_ON_A_TV, {0}},                            /* set ends */
    {15, 8, 0, 7, 1785, {0}},                                  /* set ends beside the fire */
    {15, 9, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 9, 0, 3, 1897, {0}},                                  /* a gap beside the window */
    {15, 9, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {15, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 2, AS_WIDE_AS_21_9, {1, 14}},                  /* complete with the door beside the camera */
    {15, 11, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 11, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete: the lamp is open, as with camera 2 on a TV */
    {15, 12, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 12, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 6, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 13, 0, 7, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 14, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 14, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 14, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 15, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 16, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 16, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 16, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 16, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 18, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 18, 0, 1, 1950, {0}},                                 /* set ends */
    {15, 18, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 20, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 20, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 20, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 20, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 20, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 21, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 21, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 21, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 21, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 21, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 23, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 23, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 0, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 1, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 2, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 3, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 4, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {15, 27, 0, 5, AS_WIDE_AS_21_9, {0}},                      /* complete */
    /* File 2: End of the Road, the views that the played way shows */
    {6, 1, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 6, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 2, 0, 8, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 3, 0, 6, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 4, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 4, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 5, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 5, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 5, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 6, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 6, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 6, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 6, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 7, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 7, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 7, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 0, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 0, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 1, 0, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 1, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 1, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 1, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 8, 1, 4, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 0, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 0, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 0, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 0, 5, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 1, 1, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 1, 2, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 9, 1, 3, AS_WIDE_AS_21_9, {0}},                        /* complete */
    {6, 10, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 10, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 10, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 10, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 10, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 11, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 11, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 12, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 12, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 12, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 12, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 12, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 13, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 13, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 13, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 14, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 14, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 15, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 15, 0, 1, 1875, {0}},                                  /* right: a window with nothing behind it */
    {6, 15, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 16, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 17, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete: small dark gaps between the pipes */
    {6, 17, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 17, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 18, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 18, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 19, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 19, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 20, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 20, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 20, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 20, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 29, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 29, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 30, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 30, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 30, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 30, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 31, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 31, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 32, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 45, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 45, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 45, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 45, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 45, 0, 6, 1700, {0}},                                  /* left: the wall ends */
    {6, 45, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 46, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 46, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 46, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 46, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 7, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 8, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 48, 0, 10, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {6, 48, 0, 11, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {6, 48, 0, 20, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {6, 48, 0, 21, AS_WIDE_AS_21_9, {0}},                      /* complete */
    {6, 52, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 52, 0, 1, 1430, {0}},                                  /* right: only black behind the edge of the tunnel */
    {6, 52, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 53, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 53, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 53, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 53, 0, 6, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 53, 0, 9, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 54, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 54, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 54, 0, 3, 1600, {0}},                                  /* right: only black behind the wall */
    {6, 54, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 55, 0, 0, 1680, {0}},                                  /* right: the wall ends */
    {6, 55, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 55, 0, 2, 1400, {0}},                                  /* left: nothing under the arch */
    {6, 55, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete: the city beyond the wall */
    {6, 55, 0, 4, 1680, {0}},                                  /* right: the wall ends */
    {6, 56, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky */
    {6, 56, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete: night sky */
    {6, 56, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 58, 0, 0, 2000, {0}},                                  /* left: the inside of a box */
    {6, 58, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 58, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 59, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 59, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 59, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 59, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 59, 0, 5, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 60, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 60, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 60, 0, 4, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 60, 0, 5, 1560, {0}},                                  /* right: the wall ends */
    {6, 61, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 61, 0, 1, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 61, 0, 2, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 61, 0, 3, AS_WIDE_AS_21_9, {0}},                       /* complete */
    {6, 65, 0, 0, AS_WIDE_AS_21_9, {0}},                       /* complete */
};
#endif
