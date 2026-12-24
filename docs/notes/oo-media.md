# Converted movies and the sound's path to the speakers (24 December 2026)

Branch `oo-media`, cut from `openoutbreak-one`. Everything here is built and unit-tested. No game was run: each part lists what a run
still has to show.

## 1. Converted movies (item 6)

**What it is.** The games' movies are MPEG video in CRI Sofdec files (`.sfd`) inside the discs' archives: 201 movies (2.2 GB) on File 1,
182 (2.3 GB) on File 2. A new tool converts them, on the player's machine from their own disc, to AV1 video (patent-free), and the game can
play the converted files instead of the disc's. No game data is shipped.

**A finding that shaped it.** The movies carry no sound. Every one of the two measured files (and the tool checks each one) is video
only; the game plays a movie's sound itself, as its own music and voice streams. So there is no Opus sound track to make, and the
game's sound, subtitles and skip are untouched by construction: they were never part of the movie file.

### The converter: `tools/convert_movies.py`

    python3 tools/convert_movies.py file1 "<settings root>/Biohazard Outbreak Launcher/Movies/file1"
    python3 tools/convert_movies.py file2 "<settings root>/Biohazard Outbreak Launcher/Movies/file2"

It needs `ffmpeg` and `ffprobe` with the SVT-AV1 encoder. For each movie it: finds it in the disc's archives; checks it is video only,
in whole 16 x 16 blocks and not 480 lines high; re-encodes it at the same size and picture rate (`-fps_mode passthrough`, so no picture
is dropped or repeated); counts the pictures before and after and throws the file away if the counts differ; adds a line to
`movies.txt`. A movie that fails a check stays on the disc and says why. A run that is stopped picks up where it left off.
`--list` lists the disc's movies, `--only NAME` converts some, `--crf` sets the quality (default 30).

`movies.txt` is the list the game finds the files by: one line a movie with the disc sector the original starts at, its length in
sectors, the picture count, the rate, the size and the file name. The sector and length identify the movie whatever the game calls it,
and a list made from another disc is refused movie by movie (the length differs).

### Measured (one movie a game, default quality)

| Movie | Disc | Converted | Kept | Quality against the disc's own picture |
|---|---|---|---|---|
| File 1 `PS2opening.sfd` (3 min 25 s, 512 x 368) | 45.8 MB | 12.1 MB | 26% | PSNR 42.5 dB, SSIM 0.984 |
| File 2 `PS2end0200.sfd` (1 min 10 s, 512 x 448) | 17.1 MB | 1.2 MB | 7% | PSNR 37.5 dB, SSIM 0.991 |

The opening is the hardest kind (fast, grainy, dark); the ending is mostly slow pictures and text. At `--crf 35` the opening is 8.2 MB
(18%, PSNR 41.6); at 40, 5.6 MB (12%, 40.7). The under-5-GB note assumed video would keep 30%: these two keep 26% and 7%. Converting took
20 s and 5 s on this Mac. Stills of both, disc on the left and converted on the right, are in
`~/Documents/OpenOutbreak-review/converted-movies/` for the owner's eye: the converted picture is a little smoother in dark grainy
areas (the encoder removes some film grain).

Only two movies were measured. The other 381 were listed but not converted, so "every movie is video only" is proven for two and
checked by the tool for the rest when it runs.

### The player

In the runtime (`ps2-native-runtime/runtime/include/ps2/movie.h`, `src/movie/`), knowing nothing of a game:

- `Library` reads `movies.txt` and answers "has the disc file at this sector a converted twin?", with a reason for each no.
- `IvfReader` reads the file's frames. `Decoder` decodes AV1 with dav1d (BSD licence).
- `Schedule` says which picture is due at each vertical blank. It follows Sofdec's own list rules, read from the decompiled CRI code
  (`libraries/cri/adx/lsc.c`, `sofdec/mwsflsc*.c`): movies queue and join with no gap; with the loop flag a finished movie goes back on
  the end of the queue; an empty queue ends if the list was released and otherwise waits on its last picture. Time is counted in
  vertical blanks, as Sofdec times a movie that has no sound: at 29.97 pictures a second each picture stays two blanks.
- `WriteMacroblocks` lays the picture out as Sofdec hands it to the game (16 x 16 RGBA blocks, column by column), with the runtime's
  own IPU colour arithmetic, so the game's upload and drawing are used unchanged and the colours match the disc's.
- `Player` puts them together.

In the game (`src/converted_movies.cpp`), ten overrides, the same functions in both games (the override audit confirms the pairs):
CRI's `mwPlyEntryAfs`, `mwPlyStartAfs`, `mwPlyStartAfsLp`, `mwPlySetLpFlg`, `mwPlyStartSeamless`, `mwPlyReleaseSeamless`, and the game's
`update_movie`, `Movie_Destroy`, `Movie_StopPlayback`, `Movie_StopAndSilence`. When the game queues a movie, the disc file is looked
up (CRI's own `ADXF_GetFnameRangeEx` gives the sector). With a converted twin, our player takes it and Sofdec is never told;
`update_movie`'s steps are then done from our player with the game's own draw call. Everything else is the game's code: when a movie
starts, its sound, its subtitles, skipping (`Movie_Destroy`), what follows.

**Falling back to the disc.** The game's own call goes through to Sofdec, exactly as before, when: the row is on Disc; there is no
Movies folder or its list can't be read (a bad line refuses the whole list); the movie has no line; the line's length is not the
disc's; the file is gone, is not AV1, or is another size; the build has no dav1d; or a later movie of the same queued list has no twin
(then the whole list goes back in order). Each reason is logged once. A file that fails mid-play ends the movie as a Sofdec error does.

**The setting.** Display tab, **Movie files**: Disc (default) or Converted. The row is listed only when the Movies folder holds a
list. It is an ordinary row, so the Original gate holds it at Disc: a Classic scenario's movies use the original decoder.

**Memory.** The picture needs up to 0.9 MB the game can upload from. It sits in the runtime's extra main memory: File 1's grows from
32 to 33 MB (the picture at 0x04000000), File 2 gets its first megabyte (at 0x02000000). The game never sees this memory.

### Tests

- `ctest -R converted_movies` (`tests/converted_movies_test.cpp`): the list and every fall-back reason, the schedule against the rules
  above (joins, loops, release, waiting, pause, another picture rate), the file reader on good and damaged files, the block layout
  and colours, and the player decoding a real AV1 file (`tests/fixtures/movies/blocks.ivf`, 547 bytes, made from a formula: no game
  data) picture by picture, falling behind, looping, and failing cleanly.
- `ctest -R convert_movies` (`tests/test_convert_movies.py`): stream and picture counting, disc search in nested archives, the list's
  exact text, and real conversions of test-pattern MPEG files, including the refusals (sound, 480 lines, a wrong picture count).
- Each was also run with the code broken on purpose (block order, loop, sector check, repeat guard and others): the tests failed.

### Needs a run

- Both games with a converted opening and the row on Converted: the picture shows, right way up and in the right colours; the log line
  `converted movies: N listed`; no `the disc's movie plays` line for that movie.
- **The archive name.** `ADXF_GetFnameRangeEx` returns the archive's file name as the game gave it to CRI. The code strips a device
  prefix and a version suffix and looks the name up on the disc; the real string was not seen. If the lookup fails, the log says
  `the archive "..." was not found on the disc` and the movie plays from the disc.
- **Start delay.** Sofdec spends some blanks buffering before the first picture; ours spends 2 (`Schedule::PrepareBlanks`). Since
  the game starts the movie's sound itself, a different delay shifts picture against sound by that much. Compare the first picture's
  frame number with Disc and with Converted (`--snapshots`) and set the constant to the difference.
- Title to menu (File 1 queues part 1, part 2 five times, then later a looping part 2 on the same player), a cutscene with subtitles,
  skipping a movie, the game over and ending movies, a Classic scenario (Disc decoder).
- File 3 uses File 2's program with a rebuilt disc, so its movies sit at other sectors: every movie falls back to the disc until its
  disc gets its own conversion. Not tried.

### Left, and decisions for the lead

- **Packaging.** dav1d is found by pkg-config at build time (Homebrew here). `tools/make_app.py`, `make_windows.py` and
  `make_linux.py` do not bundle it yet; a build without it works and plays the disc's movies only.
- **Where the folder is.** `<settings root>/Biohazard Outbreak Launcher/Movies/<file1|file2>`, beside Packs. The launcher has no
  button that runs the converter; it is a command today.
- **No disc space is saved yet.** The game still runs from the disc image, which holds the original movies. The saving arrives with
  the small install (the under-5-GB plan); this is the part of it that makes the `.sfd` files unnecessary.
- **Film grain.** SVT-AV1 can store the grain it removes and dav1d puts it back; not switched on. Worth a look if the owner finds the
  converted picture too smooth.
- **Default.** Disc, by the rule that the original is the default. Once a small install has no `.sfd` files this must change.

## 2. Sound: crackle, volumes, surround (item 7)

### Crackle

No run was allowed, so the cause could not be measured. Two causes were found by reading the code; both are fixed or softened, and both
now report themselves in the log, so one run with sound settles which one a player hears.

**Cause A: the device waited on the game (fixed).** Samples were made inside the sound device's own request, under the sound lock.
The game's side holds that lock while it answers the sound driver's and the ADX driver's calls. Each moment it was held, the device
waited with nothing ahead to play, and a device that waits too long plays a gap: a crackle. Now a thread of the runtime's makes the
samples a little ahead into a ring, and the device's request only copies them out and never takes the lock
(`runtime/src/sound/ring.h`, `output.cpp`). The cushion starts at 21 ms and grows by 5 ms each time the ring runs dry, to 85 ms at
most, so a slower machine settles on what it needs. If the ring does run dry, the sound fades out and back in over 1.3 ms instead
of stopping dead. Log line: `audio: the device ran out of samples N times; the cushion is now X ms`.

**Cause B: a stream ran out of data (softened, not cured).** The ADX driver mixes a music or voice stream only when a whole block of
256 samples is waiting. The stream's data is moved once a vertical blank on the game's side, so when the game falls behind the
sound (a slow frame, a disc read), a playing stream misses a block: silence and back, a click. The missing samples do not exist
yet, so nothing can play them; the jump is taken out instead (the last sample fades to silence, the return fades in:
`runtime/src/sound/gaps.h`, `iop/cri_psm.cpp`). A stream that starts after half a second of silence is a new sound and is untouched.
Log line: `audio: a music or voice stream ran out of data N times in the last second`. This is containment: the cause (the stream
follows the game's pace) is open.

Also: the master volume now moves to a new value across a block instead of in one step (no click when it changes).

These change no sample while the sound keeps up, so they are on in Classic too: they are what a PC needs to play the mix the game made.

### Per-channel volumes

Already there, and already more than five: the driver separates its 14 synthesizer ports and three streams, and `src/tsnd.cpp` sends
them to eight buses. Music and Effects are the game's own rows; Voice, Menu sounds, Movie, Weapon, Enemy and Ambience volume are ours
(`src/sound_mix.cpp`), all kept rows. The state note's "five buses" was out of date. One fix: the Movie volume followed the IPU's
decoding, which a converted movie does not use, so the converted player now reports its pictures too (`SoundNoteMovie`).

### Surround

Sound tab, **Speakers**: Stereo (default) or Surround 5.1. The game only makes two channels, as every PS2 game did; its surround was
carried inside them (Dolby Surround). With the row on and a device that has six channels, the two are taken apart the way a receiver
did (`runtime/src/sound/surround.h`): fronts as they are, centre from what the two share, both surrounds from what differs (treble
cut, 10 ms late), subwoofer silent. On a stereo device it stays stereo and the log says so. It changes how the mix is played, so it
is an ordinary row: a Classic scenario plays in stereo.

### Tests

- `ctest -R sound_output` (`tests/sound_output_test.cpp`): the ring (order across the wrap, full and empty, two threads and 200,000
  frames), the device's reader (no step bigger than a fade's when the ring runs dry, across split requests, silence before the first
  sound is not a fault), the cushion (it rides out 16 ms stalls from the start; 43 ms stalls are heard a few times and then never
  again), the volume ramp, the stream gap logic, the surround matrix. Each was run with the code broken on purpose: the tests failed.
- `ctest -R sound_device` (`runtime/tests/sound/main.cpp`): the real output code on SDL's silent "dummy" device, no game: the maker keeps
  pace with a 48 kHz device and waits for it, pause and resume, the device opened again, surround refused on a stereo device, a clean
  stop. It failed when the maker was broken on purpose.

### Needs a run

- A scenario with sound on, a few minutes with room changes: read the log for the two `audio:` lines above. None, and no crackle:
  done. The first line: cause A was real and the cushion found its size. The second: cause B is what is heard, and its cure is next.
- The delay the cushion adds (21 ms to start) against the picture: not expected to be noticed, not checked.
- Surround on a real 5.1 device, and the Speakers row's picture for review (none was taken: no game runs today).

### Left

- **Cause B's cure.** Move the ADX streams' data on the sound's clock instead of the game's vertical blank, or keep more of it ahead.
  Needs a run to size.
- The six extra volume rows change in one step while a slider moves (a faint click while dragging). The master volume is fixed;
  the buses are not.
