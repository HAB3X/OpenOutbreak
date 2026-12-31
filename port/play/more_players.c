/* Room for eight people. The game has eight places for them and eight models, but much around them counts to four, or offline to three. What is
   the same for the first four stays where the game has it; the others get places of their own here. docs/EIGHT.md has the whole list. */
#include "game.h"
#include "object.h"
#include "options.h"
#include "world_state.h"
#include "port/play/more_players.h"

/* PLACES_OF_THE_GAME: people the game's tables have room for. BANKS: of them, those with story flags of their own; the bank after belongs to the scenario. */
enum { PLACES = 8, PLACES_OF_THE_GAME = 4, BANKS = 3, BANK_WORDS = 0x10 };
enum { NPC_OWNER = 5, NPC_OWNER_AFTER_EIGHT = 9 };              /* ItemSlot.owner: 1 to 4 a player, then the scenario's people */
enum { ENTRIES = 0x12800, TEXT = VER(0x5C00, 0x8000), ENTRIES_AT = 0x6000, TEXT_AT = 0x5C000 };     /* one person's two files of speech */
enum { OTHERS_VOICES = 5, FIRST_FREE_ARCHIVE = 20 };            /* the fifth voice archive is everybody else's */
enum { VOICES = 4, WEAPONS = 8, SOUNDS_FURTHER_ON = 8 };        /* sound banks: from 4 voices, from 8 weapons; ours from 16 and 20 */

extern u32 gCharacterCount;

static WorldPlayer more_world_players[PLACES - PLACES_OF_THE_GAME];
static u32 more_flags[PLACES - BANKS][BANK_WORDS];
static u8 more_voice_banks[PLACES + 1];
static u32 more_entries[PLACES - PLACES_OF_THE_GAME][ENTRIES / 4];
static u32 more_text[PLACES - PLACES_OF_THE_GAME][TEXT / 4];

/* How far a loop over the people goes: as far as in the game, and further only when more are there. */
int places_in_use(int least) {
    return (s32)gCharacterCount > least ? (s32)gCharacterCount : least;
}

/* What an item's owner is at the least when one of the scenario's people has it. Servers and other players know 5, so it moves only for more than four. */
int npc_owner(void) {
    return gCharacterCount > PLACES_OF_THE_GAME ? NPC_OWNER_AFTER_EIGHT : NPC_OWNER;
}

void *world_player(int player) {
    return player < PLACES_OF_THE_GAME ? &gWorldState.players[player] : &more_world_players[player - PLACES_OF_THE_GAME];
}

unsigned int *flags_of_player(int player) {
    return player < BANKS ? gWorldState.flagBanks[player] : more_flags[player - BANKS];
}

/* The game's fifth place for speech is for the scenario's people. */
int speech_slot(int player) {
    return player < PLACES_OF_THE_GAME ? player : player + 1;
}

unsigned int speech_entries(int slot) {
    return slot <= PLACES_OF_THE_GAME ? (u32)gOptions.speech + ENTRIES_AT + slot * ENTRIES : (u32)more_entries[slot - PLACES_OF_THE_GAME - 1];
}

unsigned int speech_text(int player) {
    return player < PLACES_OF_THE_GAME ? (u32)gOptions.speech + TEXT_AT + player * TEXT : (u32)more_text[player - PLACES_OF_THE_GAME];
}

int voice_archive(int player) {
    return player < OTHERS_VOICES ? player + 5 : FIRST_FREE_ARCHIVE + player;
}

unsigned char *voice_bank(int player) {
    return player < VER(PLACES_OF_THE_GAME, OTHERS_VOICES) ? &gGame.voiceBank[player] : &more_voice_banks[player];
}

int voice_sounds(int player) {
    return player + VOICES + (player < PLACES_OF_THE_GAME ? 0 : SOUNDS_FURTHER_ON);
}

int weapon_sounds(int player) {
    return player + WEAPONS + (player < PLACES_OF_THE_GAME ? 0 : SOUNDS_FURTHER_ON);
}

/* Offline a message to somebody waits in a list for the next frame. `place`: where the disc's own list of these rooms has the one asked for. */
enum { RECEIVERS = 12, MESSAGES = 64, MESSAGE_SIZE = 0x100 };
extern u32 D_00838800[RECEIVERS];            /* for what happens in play; the next list, for the session, follows it */
unsigned char *message_room(void *place) {
    static u32 rooms[2 * RECEIVERS][MESSAGES * MESSAGE_SIZE / 4];

    return *(u32 *)place == 0 ? NULL : (u8 *)rooms[(u32 *)place - D_00838800];
}

enum { MOST_DOORS = 0x400 };
unsigned char *doors_tried(int player, unsigned char *first, int doors) {
    static u8 more_tried[PLACES - PLACES_OF_THE_GAME][MOST_DOORS];

    return player < PLACES_OF_THE_GAME ? first + player * doors : more_tried[player - PLACES_OF_THE_GAME];
}

/* The item page has these four numbers to a list of its own, one after the other. Eight need lists apart (port/larger.tsv). */
extern u8 gMenuPlayerIcon[], gMenuPlayerHealth[], gPlayerItemsHidden[];
unsigned char *menu_player_icons(void) { return gMenuPlayerIcon; }
unsigned char *menu_player_health(void) { return gMenuPlayerHealth; }
unsigned char *menu_player_hidden(void) { return gPlayerItemsHidden; }

/* A new game: nothing is left from the last one. */
void clear_more_players(void) {
    memset(more_world_players, 0, sizeof more_world_players);
    memset(more_flags, 0, sizeof more_flags);
    memset(more_voice_banks, 0, sizeof more_voice_banks);
}
