// CRI's movie player (Sofdec), as the game calls it: it names one movie or several in a row, starts them, and asks once a step for the
// state and the picture. All movies hold pictures only; their sound track is a stream of its own that the game starts beside them.
//
// A movie follows the screen refreshes, as in the original: 29.97 pictures against 59.94 refreshes a second, so a new one every
// second refresh, which is one a step. After a slow step it goes on with the picture whose time it is.
#include "movie_file.h"
#include "movie_picture.h"
#include "port.h"

#include <string.h>

typedef enum { STOPPED = 0, GETTING_READY = 1, PLAYING = 2, FINISHED = 3, FAILED = 4 } PlayerState;      // the library's numbers
enum {
    PLAYER_SIZE = 0x40, METHODS_AT = 0x10, METHODS = 11, MOST_MOVIES = 32,
    // The original run beside the port shows a title movie's first picture this many refreshes after the start (docs/MOVIES.md).
    REFRESHES_TO_GET_READY = 4,
    TIME_A_PICTURE = 1000,         // the library counts time in units of 1,000 a picture
    COLOURS_IN_4_BYTES = 2,        // its number for how a picture lies in memory
};
// The game calls some of the player's functions through a table in the player itself, so those need addresses on the PS2's
// side. The first pages of its memory belong to its kernel, so nothing of the game's is ever there.
static const uint32_t FIRST_METHOD_ADDRESS = 0x00001000;
enum { DESTROY = 0x14 / 4, STOP = 0x1C / 4, GET_STATE = 0x20 / 4, GET_TIME = 0x24 / 4, PAUSE = 0x28 / 4 };

typedef struct PlayerSettings {
    int32_t kind, bits_a_second, width, height, pictures, unknown;
    uint32_t work;
    int32_t work_size;
} PlayerSettings;

// What the game gets with a picture. Its name in CRI's library is MwsfdFrmObj.
typedef struct PictureRecord {
    uint32_t address;
    int32_t layout, width, height, columns, lines, kind, rate;      // the rate in thousandths
    int32_t number, time, time_unit, movies_before, number_in_movie, time_in_movie, damaged, repaired;
    int32_t others[3];
} PictureRecord;
_Static_assert(sizeof(PictureRecord) == 0x4C, "the game keeps room for this many bytes");

// The one player the game has at a time
static struct {
    PlayerState state;
    uint32_t work;                  // the memory the game gave for it
    DiscFile movies[MOST_MOVIES];   // still to come: a ring, `first` is the next one
    uint32_t first, movie_count;
    bool loops;                     // a movie goes to the end of the row again when it is opened
    bool waits_for_more;            // after the last one keep its last picture up, because the game may name more
    bool paused;
    uint32_t started, paused_at;    // refreshes: when the first picture was due, when the pause began
} player;

// What is being decoded
static struct {
    MpegVideo *video;
    MovieFile file;
    DiscFile left;                  // of the movie's file, not read yet
    MpegPicture picture;            // the latest one
    uint32_t pictures, in_movie;    // decoded since the start, and of the present movie
    uint32_t movies;                // opened since the start
    uint32_t given;                 // how many pictures there were when the game last got one
    bool ended;
} play;

static size_t read_movie(void *context, uint8_t *to, size_t size) {
    DiscFile *left = context;
    uint32_t sectors = (uint32_t)(size / SECTOR), last = (left->size + SECTOR - 1) / SECTOR;
    sectors = sectors < last ? sectors : last;
    if (sectors == 0)
        return 0;
    disc_read(left->sector, sectors, to);
    size_t got = (size_t)sectors * SECTOR < left->size ? (size_t)sectors * SECTOR : left->size;
    left->sector += sectors;
    left->size -= (uint32_t)got;
    return got;
}

static void add_movie(DiscFile movie) {
    if (player.movie_count == MOST_MOVIES)
        stop_program("the game names over %d movies in a row", MOST_MOVIES);
    player.movies[(player.first + player.movie_count++) % MOST_MOVIES] = movie;
}

// Opens the next movie in the row; false when there is none.
static bool open_next(void) {
    if (player.movie_count == 0)
        return false;
    DiscFile movie = player.movies[player.first];
    player.first = (player.first + 1) % MOST_MOVIES;
    player.movie_count--;
    if (player.loops)
        add_movie(movie);
    mpeg_close(play.video);
    play.left = movie;
    movie_file_start(&play.file, read_movie, &play.left);
    play.video = mpeg_open(movie_file_video, &play.file);
    play.in_movie = 0;
    play.movies++;
    return true;
}

static void decode_one(void) {
    while (!play.video || !mpeg_next(play.video, &play.picture)) {
        if (play.video && play.in_movie == 0) {
            const char *why = mpeg_refusal(play.video);
            log_line("movie: it cannot be shown: %s", why ? why : "it holds no picture");
            player.state = FAILED;
            return;
        }
        if (play.video && mpeg_faults(play.video))
            log_line("movie: %u damaged places in it", mpeg_faults(play.video));
        if (!open_next()) {
            play.ended = true;
            return;
        }
    }
    play.pictures++;
    play.in_movie++;
}

// The number of the picture whose time it is, counted from 0.
static uint32_t picture_due(void) {
    if (play.pictures == 0)
        return 0;
    uint32_t refreshes = (player.paused ? player.paused_at : tv_refreshes()) - player.started;
    // The screen refreshes 60000 / 1001 times a second.
    return (uint32_t)((uint64_t)refreshes * play.picture.rate * 1001 / ((uint64_t)play.picture.rate_divisor * 60000));
}

// The row had ended and has got longer: the clock goes on from the last picture, which stood still until now.
static void go_on(void) {
    const MpegPicture *p = &play.picture;
    if (play.pictures)
        player.started = tv_refreshes() - (uint32_t)((uint64_t)play.pictures * p->rate_divisor * 60000 / (p->rate * 1001ull));
    play.ended = false;
}

static void take_away(void) {
    mpeg_close(play.video);
    memset(&play, 0, sizeof play);
    movie_picture_clear();
}

static void start(void) {
    take_away();
    player.state = GETTING_READY;
    player.paused = false;
    player.started = tv_refreshes() + REFRESHES_TO_GET_READY;
}

// ---- What the game calls through the player's table ------------------------------------------------------------------------------

static void GAME_CALL stop_player(uint32_t handle) {
    (void)handle;
    take_away();
    player.state = STOPPED;
    player.movie_count = 0;
    player.waits_for_more = false;
}

static void GAME_CALL pause_player(uint32_t handle, int32_t on) {
    (void)handle;
    if (on && !player.paused)
        player.paused_at = tv_refreshes();
    else if (!on && player.paused)
        player.started += tv_refreshes() - player.paused_at;
    player.paused = on != 0;
}

static int32_t GAME_CALL player_state(uint32_t handle) {
    (void)handle;
    if (player.state == GETTING_READY && !player.paused && (int32_t)(tv_refreshes() - player.started) >= 0) {
        player.state = PLAYING;
        decode_one();
    }
    if (player.state == PLAYING && play.ended && player.movie_count)
        go_on();
    while (player.state == PLAYING && !play.ended && play.pictures <= picture_due())
        decode_one();
    if (player.state == PLAYING && play.ended && !player.waits_for_more && picture_due() >= play.pictures)
        player.state = FINISHED;
    if (player.state == FINISHED || player.state == FAILED)
        take_away();
    return (int32_t)player.state;
}

static int32_t picture_rate(void) { return play.picture.rate_divisor ? (int32_t)(play.picture.rate * 1000ull / play.picture.rate_divisor) : 1; }

static void GAME_CALL player_time(uint32_t handle, uint32_t time, uint32_t unit) {
    (void)handle;
    int32_t shown = play.pictures ? (int32_t)(play.pictures - 1) * TIME_A_PICTURE : 0, rate = picture_rate();
    memcpy(game_pointer(time), &shown, 4);
    memcpy(game_pointer(unit), &rate, 4);
}

// ---- What it calls by name -------------------------------------------------------------------------------------------------------

int32_t GAME_CALL g_mwPlyCalcWorkCprmSfd(uint32_t settings) {
    (void)settings;
    return PLAYER_SIZE;
}

// The player lies in the memory the game gives for it: first the address of its table of functions, then the table.
uint32_t GAME_CALL g_mwPlyCreateSofdec(uint32_t settings) {
    PlayerSettings s;
    memcpy(&s, game_pointer(settings), sizeof s);
    static const struct { int place; void *code; } methods[] = {
        {DESTROY, (void *)stop_player}, {STOP, (void *)stop_player}, {GET_STATE, (void *)player_state}, {GET_TIME, (void *)player_time},
        {PAUSE, (void *)pause_player},
    };
    uint32_t table[PLAYER_SIZE / 4] = {s.work + METHODS_AT};
    for (int i = 0; i < METHODS; i++)         // one without code here stops the program when it is called
        table[METHODS_AT / 4 + i] = FIRST_METHOD_ADDRESS + 4 * (uint32_t)i;
    for (unsigned i = 0; i < COUNT(methods); i++)
        game_set_code(FIRST_METHOD_ADDRESS + 4 * (uint32_t)methods[i].place, methods[i].code);
    memcpy(game_pointer(s.work), table, sizeof table);
    take_away();
    memset(&player, 0, sizeof player);
    player.work = s.work;
    return s.work;
}

void GAME_CALL g_mwPlyEntryAfs(uint32_t handle, int32_t archive, int32_t file) {
    (void)handle;
    DiscFile movie = disc_archive_member(archive, file);     // stops the program when the disc has no such movie
    add_movie(movie);
    log_line("movie: member %d of archive %d, at sector %u", file, archive, movie.sector);
}

void GAME_CALL g_mwPlySetLpFlg(uint32_t handle, int32_t on) {
    (void)handle;
    player.loops = on != 0;
}

void GAME_CALL g_mwPlyStartSeamless(uint32_t handle) {
    (void)handle;
    player.waits_for_more = true;
    start();
}

void GAME_CALL g_mwPlyReleaseSeamless(uint32_t handle) {
    (void)handle;
    player.waits_for_more = false;
}

void GAME_CALL g_mwPlyStartAfs(uint32_t handle, int32_t archive, int32_t file) {
    stop_player(handle);
    g_mwPlyEntryAfs(handle, archive, file);
    player.loops = false;
    start();
}

void GAME_CALL g_mwPlyStartAfsLp(uint32_t handle, int32_t archive, int32_t file) {
    stop_player(handle);
    g_mwPlyEntryAfs(handle, archive, file);
    player.loops = true;
    g_mwPlyStartSeamless(handle);
}

// The picture itself goes to the renderer. The game gets its size and number, and an address that it only hands on; address 0 tells it
// that the last picture stays.
void GAME_CALL g_mwPlyGetCurFrm(uint32_t handle, uint32_t to) {
    PictureRecord record = {0};
    const MpegPicture *p = &play.picture;
    if (player_state(handle) == PLAYING && play.pictures > play.given) {
        play.given = play.pictures;
        int32_t number = (int32_t)play.pictures - 1, in_movie = (int32_t)play.in_movie - 1, rate = picture_rate();
        movie_picture_set(&(MoviePicture){
            .width = p->width, .height = p->height, .planes = {p->planes[0], p->planes[1], p->planes[2]},
            .strides = {p->strides[0], p->strides[1], p->strides[2]}, .time = (double)number * p->rate_divisor / p->rate,
        });
        record = (PictureRecord){
            .address = player.work, .layout = COLOURS_IN_4_BYTES, .width = p->width, .height = p->height,
            .columns = (p->width + 15) / 16, .lines = (p->height + 15) / 16, .kind = p->kind, .rate = rate,
            .number = number, .time = number * TIME_A_PICTURE, .time_unit = rate, .movies_before = (int32_t)play.movies - 1,
            .number_in_movie = in_movie, .time_in_movie = in_movie * TIME_A_PICTURE,
        };
    }
    memcpy(game_pointer(to), &record, sizeof record);
}

// The renderer has its own copy, so there is nothing to give back.
void GAME_CALL g_mwPlyRelCurFrm(uint32_t handle) { (void)handle; }

// How many pictures were dropped and the like: none.
void GAME_CALL g_mwPlyGetPlyInf(uint32_t handle, uint32_t counts) {
    (void)handle;
    memset(game_pointer(counts), 0, 0x20);
}
