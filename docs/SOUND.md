# What sounds File 1 has

Read from the Japanese disc and the game's C on 29 December 2026. `python3 -I tools/sounds.py list` names them all.

| Kind | How many | Form | What for |
|---|---|---|---|
| Stream (`.adx`) | 8,914, 6.7 hours | CRI's ADX: 4 bits a sample, 24,000 or 48,000 samples a second, one channel or two | music, room sounds, all speech, the movies' sound tracks |
| Bank | 439: 103 files (`.snd`), 336 inside the files of rooms and enemies | samples in the PS2 sound chip's own form (ADPCM), Sony's header, Capcom's list of sounds | every short sound: menus, steps, doors, weapons, cries |

There are no written tunes: a sound of a bank is one note, struck once. 95 streams have a loop.

**The title is silent** until START is pressed: the C starts nothing there, and nothing is heard from the original either. The two
demonstration movies, which come after 32 seconds without START, have sound tracks.

## Streams

The game keeps three players and starts files on them by archive and number (`src/engine/starting_up/options.c`).

| Player | What for |
|---|---|
| 0 | music |
| 1 | sounds of a room, and the sound track of a movie |
| 2 | speech |

| What | Who | How |
|---|---|---|
| Start | `start_ADXT_archive_member`, `start_named_AFS_member` | at once |
| Start with a picture | `prepare_stream_channel_afs_start`, then `release_stream_start_wait` | the file is made ready and held until the movie shows |
| Several in a row | `Stream_AppendPlaylistFile`, `restart_stream_backend` | without a gap |
| Loop | the file itself | from its loop's end back to its loop's start, for ever |
| Fade | `service_stream_volume_ramps` | a new volume each step, from a table of 128 loudnesses |
| Place in the room | `service_room_sound_spatial`, `request_actor_voice_stream` | by distance: volume only, a stream is never moved left or right |
| Stop, pause | `stop_stream_channel`, `pause_ADXT_channel` | at once |

## Banks

A bank lies in one of 14 places. `play_bank_sound` (`src/engine/sound/sebank.c`) picks a sound, its volume, its side and a little chance
in both and in its pitch; `sdr.c` queues that and sends the queue to Capcom's sound driver once a step, as a list of bytes.

| Place | Holds |
|---|---|
| 0 | menu sounds (`common.snd`) |
| 1, 2 | effects of the scenario and its rooms |
| 3 | footsteps |
| 4 to 7 | the four players' voices |
| 8 to 11 | their weapons |
| 12 | the room's enemies; on a menu, that menu's own sounds (`start.snd`) |
| 13 | the other people |

| What the driver is asked | Request |
|---|---|
| Play; change volume, side or pitch; stop | 00 to 07; 09 to 0F; 08 |
| Volume of all effects, mute, stereo or mono | 29, 41, 42 |
| Stop everything, empty a place, load a bank | 40, 4A, 4D |
| Echo of the room | 44 |

The driver ran on the PS2's second processor, so its code is not in the decompilation. It takes each sound's commands from the bank's
list, 240 times a second: set a volume, choose a program, strike a note, wait until it is silent, let it go, end. No bank on the disc
uses any other command.

**What Sony's header can say and no bank here does:** waverings of pitch and loudness, volume or pitch that follow the key, fades between
key ranges, groups that silence each other. None of that is written; the log says so if a bank ever asks.

# Our decoders

Our own, in plain C, in `sound/`. No other project's code is in them, so no licence notice applies.

| File | Its job |
|---|---|
| `adx.c` | the header and the blocks of an ADX file |
| `adpcm.c` | the sound chip's blocks |
| `track.c` | one ADX file from start to end, or round its loop |
| `bank.c` | which sample a note plays, and how |
| `envelope.c` | how a voice swells and dies away |
| `reverb.c` | the echo |
| `synth.c` | 48 voices: pitch, volume, side |
| `driver.c` | the rules of Capcom's driver |
| `stream.c` | files in a row, with volume, pause and stop |
| `mixer.c` | adds it all up, with a volume for each group of sounds |
| `ring.c`, `wav.c` | the way to the sound device; a file |

**Every sound of File 1** decodes to its stated length: the header's for a stream, up to the next sample for a bank.

**Beside ffmpeg:** 5 streams, 12.9 million samples, are the same to the last bit once two things are evened out in which CRI's own code
differs from ffmpeg. CRI adds 1 to each block's scale, and it cuts the two weights of its guess off where ffmpeg rounds them. We follow CRI.

# How the game's calls are answered

| File in `platform/` | Its job |
|---|---|
| `streams.c` | CRI's players (`ADXT_...`): reads the files well ahead, and says how far each player is |
| `sound.c` | the requests to the sound driver |
| `sound_output.c` | sets the pace, and hands the sound to SDL3, to a file or to nobody |

**The pace.** With a sound device, a thread of ours keeps a ring 21 thousandths of a second ahead, more if that was too little once. The
device's own request only copies out of the ring. Without a device each screen refresh makes its 800.8 samples, so every run gives the same
sound. When a device is pulled out the clock takes over, and sounds go on ending when they should.

**When it plays:** only with a window and in real time. `--no-window`, `--fast` and `--no-sound` each keep the device closed, and every test
uses one of them. `--sound-file FILE` writes what is played, `--sound-log FILE` what the game asks for.

**Volumes.** OPTIONS, Sound has five: Music, Effects, Voices, Movies, Menus. On the disc "effects" is everything but the music, and in File 2 the
music's volume turns down the short sounds too. So `port/menus/sound_levels.c` has the game play everything in full, and
`platform/sound_settings.c` makes each group (`sound/groups.h`) as loud as the player wants it, in the game's own seven steps. With all at their
loudest, as at first, nothing differs from the disc. Which group a stream belongs to goes by its archive, because File 2 plays music, a room's
sounds and movies on one player: `group_of` in `platform/streams.c`.

**The device.** OPTIONS, Sound, Output Device lists the system's by name. Four times a second `sound_output.c` looks which there are. When the
player's own goes away the sound goes on through the default one, and when it is back it is taken again; the choice stays in the settings.

**Surround.** The game knows only a volume and a side for each sound, but works both out from the sound's place in the room, for the camera of
the moment. `port/play/sound_places.c` notes that place. With 5.1 or 7.1 each such sound plays from its own direction (`sound/around.c`), as loud as
the game has it. Speech and the long sounds of a room do so too. Music, movies and menus play in front as they are; what differs between their two
sides is heard behind as well, 10 thousandths of a second late, as a Dolby Surround receiver for the PS2 had it. The echo comes from all round. The
bass channel is silent: the loudspeakers' own system sends the bass there. With Stereo and Mono nothing of this runs.
`--setting surround 7.1 --sound-file FILE` writes all eight channels, and `--sound-log` then has a line for each place: bank, sound, degrees.

**Slides.** Every new volume is reached over at least 64 samples. The chip lets some sounds go in 2; ours take 64 (1.3 thousandths of a
second), so that they do not click.

# How close it is

`tools/sounds_played.py` runs the original's own code beside the port, without a sound device, and compares.

| What | Result |
|---|---|
| Requests, 3,400 steps with nothing pressed | all 51 the same, at the same steps |
| Requests in the scripts that play the menus (`tests/scripts/`) | all the same, in the same order |
| First demonstration's sound track, 16 seconds | differs by 3 of 32,768 at most |
| When it is heard | about 100 thousandths of a second after the request. The original, in two runs in real time: 107 and 128 |
| Menu sounds and the eight characters' voices | loudness within about 1%, at most 4 thousandths of a second sooner or later |

A bank's sound is compared only where nothing else is heard over it: before any music, and not while a sound before it still rings at another
time in one of the two. The rest is judged by the requests alone.

| Eight sounds of a scenario's banks: effects, a player's voice, a weapon, an enemy, another person | loudness within 1.1%; volume, side and pitch as asked |

For streams the original's own code decodes the sound, so that part of the yardstick is firm. For banks the sound chip is the old port's, a
stand-in that nobody has compared with a console.

**By ear:** the owner has listened to 40 seconds each of `option.adx`, `stg_01a.adx` and `stg_06a.adx`, decoded with our test program, and to
the menu sounds as the game plays them (START, the cursor, back), and found them fine. The owner also confirmed that sounds 8 to 15 of
`start.snd` are the voices of Kevin, Mark, Jim, George, David, Alyssa, Yoko and Cindy, in that order. All else has been judged by numbers only.

# A scenario's sounds, without a scenario

| What | How it was checked |
|---|---|
| The game's own C for sounds: distance and side, room sounds that follow the camera, footsteps by floor, weapons, the enemies' movements, an enemy bank put together from its pieces, fades, speech | `tools/trial.py test --set sounds`: 195 functions beside the original's code, 35,431 made-up inputs. 22 differ, all of a known cause (`tests/known_differences.tsv`) that no real call has |
| Every bank of every room and enemy | opens, decodes to its length, and asks for nothing that is not written |
| Banks loaded by the game's queue, sounds with a volume, a side and a pitch, a change and a stop | `tests/scripts/scenario-sounds.txt`: every request the same |

**Where the yardstick fails.** The outside program loses some sounds of banks that were loaded while the game ran: the same shot of
`weapon01.snd` was heard in full in one run and not at all in the next, and a cry of 0.3 seconds went on for ever. It also gets stuck in sounds
that go round, such as sound 2 of `s01_com.snd`: from its middle on it repeats one block, though the data has no mark there. So sounds that
go round, as many of a room's do, are checked by their data and by our own test only.

**What needs a running room:**

- that the right sound comes at the right step: a foot on each kind of floor, each weapon's shot, each enemy's cry;
- a room's sounds as the camera moves and changes, and as one room follows another;
- the enemies' bank as a room really builds it;
- speech with its text, and how much of 48 voices a full room takes.

# Open points

- **The echo's crossing.** Two of the chip's settings say from where sound is thrown to the other side. The published description of the
  PlayStation's chip has left take from right. The old port's chip has left take from left; with that, our echo is its echo but for the
  highest tones, and what is left between our sounds and the original's
  falls: for the characters' voices from about 19 dB below them to about 26, for a scenario's sounds from about 12 to about 30. We keep to the published description. Only a recording from a console can settle it.
- **Between samples** the chip uses a table of its own. Ours is a published curve that comes within 1% of it in what was measured.
- **Mute.** The game mutes the driver when its effects' volume is 0. We take that to silence banks and leave streams alone, as the
  PlayStation's chip does with sound from outside. Not compared.
- **Files in a row** (the COLLECTION's cut scenes) have never been started by the game here. Their parts are tested alone.
- **Not on the disc, so not written:** two kinds of echo that go by a delay (7 and 8), and what Sony's header can say beyond our banks.
- **File 2, and the European discs:** not tried.
- **Linux and Windows:** the program links there; its sound has not been run on either.
