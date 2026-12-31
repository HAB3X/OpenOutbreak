/* Where a movie's picture goes on the screen (movie.c). The picture itself comes from the movie decoder: docs/MOVIES.md. */
#include "common.h"
#include "system.h"
#include "port/drawing/renderer.h"

#define MOVIE_LINES 448
#define MOVIE_DEPTH 1           /* behind everything */
#define SMALL_MOVIE 3           /* gOptionsMovieKind */
#define MOVIE_MEMORY 2          /* gOptionsVramKind: a movie is being played */

extern s32 gMovieWidth;
extern s32 gMovieHeight;
extern u32 D_0023BD24;          /* the movie picture being shown; 0 before the first */
extern u8 gOptionsMovieKind[];
extern u8 gOptionsVramKind[];

/* `picture` is 0 when the last one stays. */
void upload_and_draw_movie_frame(u32 picture, s32 width, s32 height, s32 only_prepare) {
    s32 lines = gMovieHeight > MOVIE_LINES ? MOVIE_LINES : gMovieHeight;

    if (gOptionsVramKind[0] != MOVIE_MEMORY || only_prepare == 1) {
        return;
    }
    if (picture != 0) {
        D_0023BD24 = picture;
    }
    if (D_0023BD24 == 0) {
        return;
    }
    if (gOptionsMovieKind[0] == SMALL_MOVIE) {
        renderer_movie(0, 0, gMovieWidth * 2, gMovieHeight * 2, MOVIE_DEPTH);
    } else {
        renderer_movie(0, (flPs2State.dispHeight - lines) / 2, flPs2State.width, lines, MOVIE_DEPTH);
    }
}
