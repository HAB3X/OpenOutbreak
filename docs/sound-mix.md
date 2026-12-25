# The sound mix: three classes and their volume rows

The Sound tab (the Audio screen of the pause menu and the main menu's options) has a volume for each of the three kinds of sound, and
a few finer ones. Every row runs 0 to 10; 10 is the game's own mix, bit for bit. A level's gain is the square of level/10, as the
master volume's is (the ear's law).

| Row | What it changes |
|---|---|
| Master volume | Everything (the runtime's own Sound page: `master_volume` in options.txt) |
| Music volume, Effects volume | The game's own options, 0 to 7 (below) |
| **Music level** | The music alone |
| **Voice volume** | The spoken lines and cries alone |
| **Effects level** | Every sound effect at once (menus, common sounds, weapons, enemies, room sounds) |
| Menu sounds, Weapon volume, Enemy volume, Ambience volume | One kind of effect each, inside Effects level |
| Movie volume | The sound of the movies |

A bus's gain is its own row's gain times its class's (Effects level for the effect buses): `src/sound_mix_gain.h` `Compose`. Voice
volume and Music level are their own bus's row. The rows are saved in options.txt like every other row.

## Why Music level and Effects level, beside the game's own two rows

The game's own Music volume and Effects volume (0 to 7) are not clean classes. From the decompilation (`src/engine/starting_up/options.c`,
`apply_se_volume` and `apply_bgm_volume`):

- File 1: Music volume sets the music stream (stream 0) only. Effects volume sets the sound effects' master volume **and streams 1 and
  2** (the room sounds and the spoken lines).
- File 2: Music volume sets stream 0 **and the sound effects' master volume**. Effects volume sets streams 1 and 2 only.

So in File 1 the game's Effects volume also turns the voices down, and in File 2 its Music volume also turns the effects down. Those
rows stay as the game made them (they are the game's saved options). The rows above are applied after them, in the mixer, to one class
each.

## How each sound is classified (the evidence)

The runtime sends what the game plays to eight buses (`ps2/sound.h` `SoundBus`). The class of a bus is `IsEffect` in
`src/sound_mix_gain.h`: Music is music, Voice is voice, Movies is its own, every other bus is an effect. A driver slot is the sound
bank's number (the decompilation's `queue_sound_bank_transfers` sends a bank "as bank `slot`"), and `PortBus` in `src/tsnd.cpp` maps
slots to buses.

| Bus | Source | Evidence (decompilation, `src/engine/sound` and `starting_up/options.c`) |
|---|---|---|
| Music | ADX stream 0 | Music starts with `request_stream_or_prior_transition(0, track, 0)` (script op 0x70, title, results, lobby); `apply_bgm_volume` sets stream 0 |
| Voice | ADX stream 2; slots 4 to 7 and 12 | The game's three streams are made in the order music, scene sounds, spoken lines (`SoundSetStreamBus` in `src/tsnd.cpp`). Slot 4 + n is player n's own sounds (`request_class0_actor_sound`: "their bank, 4 + player"); bank 12 is an actor's voice (`request_spatial_actor_sound_bank12`: "when o has a voice"; `request_bank_twelve_sound_by_event`: "a voice") |
| Ambience | ADX stream 1; slots 2 and 3 | Object streams start on channel `ch + 1` with a level from the object's distance (`start_object_stream`); bank 2 is the room's placed sounds (`reserve_room_sound_record`, `service_room_sound_following_actor`) |
| Ui (Menu sounds) | slot 0 | `load_common_sound_bank` installs the common bank "in slot 0"; `request_bank_zero_sound_event_*` play its menu sounds |
| Effects | slot 1 | `request_bank1_sound_at_pos` plays bank 1 at a position |
| Weapons | slots 8 to 11 | `request_bank8_sound_at_pos`: "bank 8 plus the given bank number", one for each of four players |
| Enemies | slot 13 | `request_class1_actor_sound`: "plays a bank 13 sound at a type-1 actor's position" |
| Movies | any stream, while a movie plays | `cri_psm.cpp` `MixTap`: the IPU's decoding of a picture marks a movie as playing (`Bus::NoteMovie`) and the streams then carry its sound |

Known limits of the classes:

- Footsteps and the player's own movement sounds sit in slots 4 to 7 with the voices; the other characters' voices and the enemies'
  cries share slot 12. They cannot be told apart.
- `load_front_end_sound_bank` (title, download, results and shop screens) installs its bank in slot **12**, so those screens' own
  sounds follow Voice volume, not Effects level. Not changed here: the slot's class would have to depend on whether a scenario is loaded.
- The weapon and enemy buses made no sound in either replay (see Checks), so their silence at Effects level 0 is the class table (the
  test) and the code shared with the other effect buses, not a measurement.

## Checks

`ctest -R sound_mix` (`tests/sound_mix_test.cpp`): level 10 is exactly 1 (the runtime treats 1 as no change), 0 is silent from either
the bus's row or the class's, the law is a square, both rows multiply, and each bus is in the class above (a new bus fails the test
until it is given one).

`tools/sound_mix_check.py` measures the real game. Each run is headless, muted and in lockstep (the game's time is its vertical
blanks, so the same keys give the same sound every run), with `--audio-dump` (the mix as a WAV) and `PS2_AUDIO_LEVELS=1` (the runtime
logs each second's peak and level for each bus, after the bus's gain). The replays are `tests/replay/file1_bar.txt` and
`file2_zoo.txt`. It checks:

- the defaults' WAV is, sample for sample, the WAV of a build made before these rows (`--baseline-binary`);
- each row at 0 silences every bus of its class and leaves every other bus's levels, second by second, as they were;
- each row at 5 puts its buses at a quarter of their level (within 4 %) and leaves the others as they were.

A second's level of the music and movies buses is compared only from two seconds after the defaults' last movie second: while a movie
plays, the runtime sends the game's streams to the movies bus by the host's clock, so which bus holds the music at the edges of a
movie differs from run to run.
