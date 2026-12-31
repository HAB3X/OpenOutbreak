# How a movie picture gets from the decoder to the screen

The movie decoder and the renderer know nothing of each other. Between them is one small file, `platform/movie_picture.c`, which keeps
the one picture that is to be seen now. `platform/movie_picture.h` has the calls.

| Who | Call | When |
|---|---|---|
| Decoder | `movie_picture_set(&picture)` | inside the game's request for the present picture (`mwPlyGetCurFrm`), when a new one is due |
| Decoder | `movie_picture_clear()` | when a movie is stopped, ends or is taken away |
| Renderer | `movie_picture_get(&picture, &number)` | when the game draws the movie |

## What a picture is

- `width`, `height`: the movie's own size, without the padding a decoder adds to reach a multiple of 16.
- `planes`, `strides`: brightness (Y) and the two colour parts (Cb, Cr), one byte each, as they are in the movie. Cb and Cr have half the
  width and half the height. The renderer turns them into red, green and blue; the decoder does not.
- `time`: seconds from the movie's start. The decoder decides which picture is due; the renderer shows what it is given.

The planes are copied by `set`, so the decoder may reuse its memory at once.

## What the game itself does

`update_movie` (`src/engine/movies/movie.c` in the decompilation) runs once a game step, 30 times a second:

1. It asks the player for its state. In state 2 (playing) it calls `mwPlyGetCurFrm`, which fills a record.
2. `bufadr` in that record is the address of a new picture, or 0 when the last one stays. The game only tests it for 0 and hands
   it on, so any address inside the game's memory will do: the start of the player's own work memory is a good one. The picture itself goes through
   `movie_picture_set`, never through the game's memory.
3. The game calls `upload_and_draw_movie_frame`, for which the renderer has its own version. It draws the present picture where the
   game wants it.
4. The game gives the picture back with `mwPlyRelCurFrm`. Nothing needs doing there.

The movie is drawn opaque, behind everything drawn later in the same step. A movie of 480 lines shows its middle 448, as in the original.

**While there is no picture**, before the first one, the renderer draws nothing in its place, and the title stands on black.

# What the movies are

Read from the two Japanese discs on 29 December 2026: 201 movies on File 1, 182 on File 2. All are made the same way.

| | |
|---|---|
| File | `.sfd`, CRI's Sofdec: an MPEG-1 system stream (ISO/IEC 11172-1) in packets of 2,048 bytes |
| Picture | MPEG-2 video (ISO/IEC 13818-2) at 29.97 pictures a second, meant for a 4 by 3 screen, up to 4.5 million bits a second |
| Interlacing | none: whole pictures |
| Colour | half the width and height of the brightness (4:2:0) |
| Sound | **none inside.** The sound track of a movie is a separate stream (ADX) that the game starts beside it (docs/SOUND.md) |

| Size | File 1 | File 2 | Which |
|---|---|---|---|
| 512 by 448 | 5 | 15 | title, demonstrations, endings |
| 512 by 416 | 1 | 1 | select screens |
| 512 by 368 | 1 | 1 | opening |
| 512 by 320 | 187 | 165 | story, game over |
| 512 by 128 | 5 | 0 | online scenario names |
| 256 by 224 | 2 | 0 | OPTIONS screen, online screens |

They are in the archives inside `NETBIO01.DAT` and `NETBIO02.DAT`. `python3 -I tools/movies.py list` names them all.

The second packet of each file is CRI's own header. It gives the size and the number of pictures, and the test compares both with what is
decoded. The title is two movies: `PS2title1_jpn.sfd` (345 pictures, ends on the logo) and then `PS2title2_jpn.sfd` (300) five times.

# The decoder

Our own, in plain C, written from the two standards. It knows what the discs use and refuses anything else with a reason in the log. No
other project's code is in it, so no licence notice applies.

| File in `platform/` | Its job |
|---|---|
| `movies.c` | the game's calls: rows of movies, repeating, pausing, and which picture is due |
| `movie_file.c` | takes the video out of an `.sfd` file |
| `mpeg_pieces.c` | cuts the video into headers and strips |
| `mpeg_video.c` | headers, strips, macroblocks, and the order of the pictures |
| `mpeg_motion.c` | predicts a macroblock from another picture |
| `mpeg_blocks.c` | turns one block's numbers into dots |
| `mpeg_codes.c`, `mpeg_bits.h` | the standard's code words; reading bit by bit |

**No thread of its own.** A picture takes under a thousandth of a second, so it is decoded in the step that shows it.

**Damaged files:** a damaged strip is left at the last good place, and shows the picture before from there on. The log says how many there were.

# When a picture is shown

A movie follows the screen refreshes, as in the original: a new picture every second refresh, which is one a game step. After a slow step it
goes on with the picture whose time it is. Without a sound device the streams count the same refreshes, so the two stay together. When sound is heard and
sets the pace of the refreshes, movies follow it without a change here.

The original's code on the old port's runtime was watched at each refresh through the title, the first demonstration and the title again:

| After the refresh in which the movie is started | Original | Ours |
|---|---|---|
| The state is "getting ready" | 2 | 2 |
| Picture 0 is shown | 4 | 4 |
| Each picture after that | 2 more | 2 more |
| From the first title movie to the second | no gap | no gap |

A real console reads from a slower disc, so its first picture should come later. That has not been measured.

- A movie that plays once goes to state 3 (finished) when its last picture has had its time.
- A row started with `mwPlyStartSeamless` keeps its last picture until `mwPlyReleaseSeamless`, because the game may name more.

These two come from reading CRI's code; the title never waits for the end of a movie.

# How close it is

- **Every movie of both discs** decodes to its end without a fault: 217,082 pictures of File 1 and 234,098 of File 2, sizes and numbers as
  in CRI's headers.
- **Against ffmpeg** (as an outside program, with its exact transform): 7 movies of File 1, up to 300 pictures each. At most 5 values in 100,000 differ, by 1 of 255.
- **Against the original's decoder:** 3 pictures of the title and the demonstration, as red, green and blue in the game's memory. 0.4 to 1.5
  in 100 values differ, by 4 of 255 at most.

Two causes were found for the last line, by putting the original's way into a copy of ours:

1. The transform from frequencies to dots. The standard leaves its last rounding open. The old port's runtime stands in for the
   console's chip there and rounds more coarsely than ours. With its sums, the title's pictures are the same to the last bit.
2. The original's own code rounds down a little in one case: a brightness square mixed from two pictures, the later one read between four
   dots. The standard rounds up, and so do we. No other picture is built on such a one, so it never adds up.

**Speed on this Mac:** 1,300 to 2,000 pictures a second, over 40 times what is needed.

# Tests

`python3 -I tools/port.py test` decodes five movies, 150 damaged copies with checks for bad memory use and undefined behaviour, compares
three pictures with the original's, checks the pace in the game, and tests the player's rules on a small movie made by the test.
`python3 -I tools/movies.py all` decodes every movie.

# Not done

- **European discs:** 25 or 50 pictures a second and the games' own speed change (`mwPlySetSpeed`) are not tried.
- **Windows:** compiled, not run.
