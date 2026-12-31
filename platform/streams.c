// Music, room sounds and speech: CRI's stream players (ADXT), as the game calls them. A player takes one file of an archive, or several in
// a row, and says how far it is; the sound itself is made by sound/stream.c. Files are read here, on the game's side, well ahead of what
// is heard: over two seconds of sound for each refresh.
#include "streams.h"

#include "port.h"
#include "sound_output.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    PLAYERS = MIXER_STREAMS, FIRST_HANDLE = 0x0E000000, HANDLE_STEP = 0x100, FILES = STREAM_NEXT + 1,
    READ_AT_ONCE = 64,                       // sectors, for each refresh and file
    // The original run beside the port gets a file ready in this many refreshes (docs/SOUND.md).
    REFRESHES_TO_GET_READY = 6,
    NOT_SET = -128,                          // CRI's number for a side the game never chose
};
typedef enum { STOPPED = 0, PREPARING = 2, PLAYING = 3, PLAYED = 5 } PlayerState;       // CRI's numbers

typedef struct OpenFile {
    uint8_t *data;                           // null: none here
    uint32_t size, loaded;
    uint32_t sector;                         // the next one to read
} OpenFile;

typedef struct Row {
    int32_t archive[STREAM_NEXT], file[STREAM_NEXT];
    int count;
} Row;

static struct Player {
    PlayerState state;
    bool paused, held;                       // held: made ready, and not to be heard before the game says so
    bool in_a_row;                           // plays a row of files
    uint32_t started;                        // the refresh of the start
    OpenFile files[FILES];
    Row row;                                 // named for the next start
    int32_t archive, file;                   // started last
} players[PLAYERS];
static uint32_t player_count;

static uint32_t number_of(uint32_t handle) {
    uint32_t i = (handle - FIRST_HANDLE) / HANDLE_STEP;
    if (handle % HANDLE_STEP != 0 || i >= player_count)
        stop_program("%08X is not a stream player", handle);
    return i;
}

static Stream *lock_stream(uint32_t i) {
    pthread_mutex_lock(&sound_mixer()->lock);
    return &sound_mixer()->streams[i];
}
static void unlock_streams(void) { pthread_mutex_unlock(&sound_mixer()->lock); }

// ---- Files ----------------------------------------------------------------------------------------------------------------------------

static void read_on(OpenFile *f) {
    uint32_t left = (f->size - f->loaded + SECTOR - 1) / SECTOR, count = left < READ_AT_ONCE ? left : READ_AT_ONCE;
    disc_read(f->sector, count, f->data + f->loaded);
    f->sector += count;
    f->loaded = count == left ? f->size : f->loaded + count * SECTOR;
}

// Which of the player's volumes a file goes by. File 2 plays music, a room's sounds and the movies on one player, so the archive tells them apart. In
// the archive of named sounds, music is what repeats; the rest there are the sound tracks of movies and scenes, and speech on its own player.
static SoundGroup group_of(uint32_t player, int32_t archive, int32_t file, const AdxHeader *header) {
    enum { MUSIC = 0, NAMED = 3, ROOMS = 4, FIRST_ROOM_2 = 64, LAST_ROOM_2 = 88 };             // s40aircon to s20kaze
    const uint32_t speech = game_number == 1 ? 2 : 1;
    if (archive == MUSIC && game_number == 2 && file >= FIRST_ROOM_2 && file <= LAST_ROOM_2)
        return GROUP_SCENES;
    if (archive == MUSIC)
        return GROUP_MUSIC;
    if (archive == ROOMS)
        return GROUP_SCENES;
    if (archive != NAMED || player == speech)
        return GROUP_SPEECH;
    return header->loops ? GROUP_MUSIC : GROUP_MOVIES;
}

static StreamFile open_file(struct Player *p, int32_t archive, int32_t file) {
    DiscFile on_disc = disc_archive_member(archive, file);
    OpenFile *f = p->files;
    while (f < p->files + FILES && f->data)
        f++;
    if (f == p->files + FILES)
        stop_program("a stream player has over %d files", FILES);
    // Whole sectors are read, and the header is looked at in full even when the file is shorter.
    size_t room = ((size_t)on_disc.size + ADX_HEADER + SECTOR - 1) / SECTOR * SECTOR;
    *f = (OpenFile){.data = calloc(1, room), .size = on_disc.size, .sector = on_disc.sector};
    if (!f->data)
        stop_program("no memory for a sound of %u bytes", on_disc.size);
    read_on(f);
    StreamFile s = {.data = f->data, .size = f->size, .loaded = f->loaded};
    const char *why = adx_read_header(f->data, f->size, &s.header);
    if (why)
        stop_program("member %d of archive %d cannot be played: %s", file, archive, why);
    return s;
}

// Gives back the files that the stream no longer plays. All of them when it has stopped.
static void close_files(struct Player *p, const Stream *s) {
    for (OpenFile *f = p->files; f < p->files + FILES; f++) {
        bool used = s->playing && s->track.data == f->data;
        for (int i = 0; i < s->next_count; i++)
            used |= s->next[i].data == f->data;
        if (f->data && !used) {
            free(f->data);
            *f = (OpenFile){0};
        }
    }
}

// ---- How far a player is ------------------------------------------------------------------------------------------------------------------

static void refresh_player(uint32_t i) {
    struct Player *p = &players[i];
    if (p->state != PREPARING && p->state != PLAYING)
        return;
    for (OpenFile *f = p->files; f < p->files + FILES; f++) {
        if (!f->data || f->loaded == f->size)
            continue;
        read_on(f);
        stream_loaded(lock_stream(i), f->data, f->loaded);
        unlock_streams();
    }
    Stream *s = lock_stream(i);
    if (p->state == PREPARING && !p->held && tv_refreshes() - p->started >= REFRESHES_TO_GET_READY) {
        p->state = PLAYING;
        stream_pause(s, p->paused);
    }
    if (p->state == PLAYING && !s->playing)
        p->state = PLAYED;
    close_files(p, s);
    unlock_streams();
}

void streams_refresh(void) {
    for (uint32_t i = 0; i < player_count; i++)
        refresh_player(i);
}

static void stop(uint32_t i) {
    struct Player *p = &players[i];
    Stream *s = lock_stream(i);
    stream_stop(s);
    close_files(p, s);
    unlock_streams();
    if (p->in_a_row)
        p->row.count = 0;
    p->in_a_row = false;
    p->state = STOPPED;
}

// The first file, or the only one. It is held until it had its time to get ready.
static void start(uint32_t i, int32_t archive, StreamFile file) {
    struct Player *p = &players[i];
    Stream *s = lock_stream(i);
    stream_pause(s, true);
    stream_start(s, &file);
    sound_mixer()->stream_group[i] = group_of(i, archive, p->file, &file.header);
    unlock_streams();
    p->started = tv_refreshes();
    p->state = PREPARING;
}

// ---- What the game calls --------------------------------------------------------------------------------------------------------------------

// The game makes them in this order: in File 1 music, a room's sounds and those of movies, speech; in File 2 all but speech, speech, and one more.
uint32_t GAME_CALL g_ADXT_Create(int32_t channels, uint32_t work, int32_t size) {
    enum { MOST = 3 };
    (void)channels, (void)work, (void)size;
    if (player_count == MOST)
        stop_program("the game makes over %u stream players", player_count);
    return FIRST_HANDLE + player_count++ * HANDLE_STEP;
}

void GAME_CALL g_ADXT_StartAfs(uint32_t handle, int32_t archive, int32_t file) {
    uint32_t i = number_of(handle);
    sound_note("ADXT_StartAfs %u %d %d", i, archive, file);
    stop(i);
    StreamFile f = open_file(&players[i], archive, file);
    players[i].archive = archive;
    players[i].file = file;
    start(i, archive, f);
    log_line("stream %u: member %d of archive %d, %.1f seconds%s", i, file, archive, (double)f.header.samples / f.header.rate,
             f.header.loops ? ", repeating" : "");
}

bool stream_what_plays(int32_t *archive, int32_t *file) {
    *archive = players[0].archive;
    *file = players[0].file;
    return players[0].state == PREPARING || players[0].state == PLAYING;
}

void stream_play(int32_t archive, int32_t file) {
    if (file < 0)
        stop(0);
    else
        g_ADXT_StartAfs(FIRST_HANDLE, archive, file);
}

// Names a file to be played after the others. In a row that plays already it follows at once.
void GAME_CALL g_ADXT_EntryAfs(uint32_t handle, int32_t archive, int32_t file) {
    uint32_t i = number_of(handle);
    struct Player *p = &players[i];
    sound_note("ADXT_EntryAfs %u %d %d", i, archive, file);
    if (p->in_a_row && p->state != PLAYED) {
        StreamFile f = open_file(p, archive, file);
        bool taken = stream_add(lock_stream(i), &f);
        unlock_streams();
        if (!taken)
            stop_program("a stream player is given over %d files in a row", STREAM_NEXT);
        return;
    }
    if (p->row.count == STREAM_NEXT)
        stop_program("a stream player is given over %d files in a row", STREAM_NEXT);
    p->row.archive[p->row.count] = archive;
    p->row.file[p->row.count++] = file;
}

void GAME_CALL g_ADXT_StartSeamless(uint32_t handle) {
    uint32_t i = number_of(handle);
    sound_note("ADXT_StartSeamless %u", i);
    struct Player *p = &players[i];
    Row row = p->row;
    stop(i);
    p->row.count = 0;
    if (row.count == 0)
        return;
    p->archive = row.archive[0];
    p->file = row.file[0];
    start(i, row.archive[0], open_file(p, row.archive[0], row.file[0]));
    p->in_a_row = true;
    for (int k = 1; k < row.count; k++) {
        StreamFile f = open_file(p, row.archive[k], row.file[k]);
        stream_add(lock_stream(i), &f);
        unlock_streams();
    }
    log_line("stream %u: %d files in a row", i, row.count);
}

// Whether a row starts again after its last file. The game only ever says no.
void GAME_CALL g_ADXT_SetSeamlessLp(uint32_t handle, int32_t on) {
    if (on)
        stop_program("stream %u is to repeat a row of files, which is not written", number_of(handle));
}

// Empty in CRI's library as well
void GAME_CALL g_ADXT_ReleaseSeamless(uint32_t handle) { (void)handle; }

int32_t GAME_CALL g_ADXT_GetNumFiles(uint32_t handle) { return players[number_of(handle)].row.count; }

void GAME_CALL g_ADXT_Stop(uint32_t handle) {
    uint32_t i = number_of(handle);
    sound_note("ADXT_Stop %u", i);
    stop(i);
}

void GAME_CALL g_ADXT_Pause(uint32_t handle, int32_t on) {
    uint32_t i = number_of(handle);
    sound_note("ADXT_Pause %u %d", i, on);
    players[i].paused = on != 0;
    if (players[i].state == PLAYING) {
        stream_pause(lock_stream(i), on != 0);
        unlock_streams();
    }
}

void GAME_CALL g_ADXT_SetWaitPlayStart(uint32_t handle, int32_t on) {
    uint32_t i = number_of(handle);
    sound_note("ADXT_SetWaitPlayStart %u %d", i, on);
    players[i].held = on != 0;
}

int32_t GAME_CALL g_ADXT_GetStat(uint32_t handle) { return (int32_t)players[number_of(handle)].state; }

int32_t GAME_CALL g_ADXT_IsReadyPlayStart(uint32_t handle) {
    const struct Player *p = &players[number_of(handle)];
    return p->state == PLAYING || p->state == PLAYED || (p->state == PREPARING && tv_refreshes() - p->started >= REFRESHES_TO_GET_READY);
}

int32_t GAME_CALL g_ADXT_GetErrCode(uint32_t handle) {
    (void)number_of(handle);
    return 0;                                // no error
}

int32_t GAME_CALL g_ADXT_GetOutPan(uint32_t handle, int32_t channel) {
    (void)number_of(handle), (void)channel;
    return NOT_SET;
}

// The volume in tenths of a decibel, 0 at most. CRI's library turns it into one of 256 steps with a table; this gives the same numbers.
void GAME_CALL g_ADXT_SetOutVol(uint32_t handle, int32_t volume) {
    enum { SILENT = -999, STEPS = 256, FULL = 255 };
    uint32_t i = number_of(handle);
    sound_note("ADXT_SetOutVol %u %d", i, volume);
    volume = volume > 0 ? 0 : volume < SILENT ? SILENT : volume;
    int step = (int)(STEPS * pow(10, volume / 200.0));
    lock_stream(i)->gain = step >= FULL ? 1 : (float)step / STEPS;
    unlock_streams();
}

void GAME_CALL g_ADXT_SetOutputMono(int32_t on) {
    sound_note("ADXT_SetOutputMono %d", on);
    for (uint32_t i = 0; i < PLAYERS; i++) {
        lock_stream(i)->mono = on != 0;
        unlock_streams();
    }
}
