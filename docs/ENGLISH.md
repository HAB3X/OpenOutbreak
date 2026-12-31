# English

The game shows English unless the player asks for the text of their disc. Nothing on the disc or in the game's data is changed: whoever
draws or measures a line gets the English one instead. So a line may be as long as its place on the screen, not as its place on the disc.

## For the player

- `language` and `prompts` are in `settings.txt`, with everything else that a player sets: [SETTINGS.md](SETTINGS.md).
- `--original` always shows the disc's own text and pictures, whatever the settings say.

## Where the English is

`english/file1/` has a table for each kind of text: `menus.tsv`, `rooms.tsv`, `speech.tsv` and so on. A row is a key, a tab, and the English.

| In a row | What it does |
|---|---|
| the key | the first 10 digits of the SHA-1 of the Japanese line, codes included. So a line is found, and no Japanese is kept here |
| `\n` | a new line |
| `<c2>`, `<p1>`, `%s`, `%3d` | the game's own codes: a colour, a line in the middle, a word or number to fill in. The Japanese line's codes must all be there, but on a file's page the colours may differ, as they only stress a word |
| `%.0s` | takes a word and shows nothing |
| `{circle}`, `{play:triangle}`, `{map_nearer}` | the key or button that does this now: in menus, on another kind of screen, or an action by its name |
| `{play:cross!}` | the same with the short name of the key, where a line has little room |
| `{disc}` | alone: the disc has this name in English itself, and that is shown (`platform/disc_names.c`) |
| `{or}` | what stands before it is for keyboard and mouse, what stands after it for a controller |
| `{nothing}` | the line is not wanted on a PC |
| `{without %s}` | a code that is left out on purpose |

- **File 2** has its own tables in `english/file2/`. A line that both games have stands in `english/file1/` only, and the check refuses it a second
  time. `python3 -I tools/english.py --game 2` checks File 2: its own rows, and those of File 1 beside its disc. `voices.tsv` counts only for its own
  game, as both games number their sound files alike.
- `messages.tsv` has messages of several lines that the game hands out whole. Their key is made from all lines together, so the English may break
  its lines elsewhere, and have more or fewer. `messages_online.tsv` has those of the online part.
- `left_as_is.tsv` lists the lines that need no English, with the reason.
- `python3 -I tools/english.py` checks every row. `tools/english.py words TEXT` finds a line, and where the disc has it.

## How a line is found

| Step | Where |
|---|---|
| `tools/english.py` turns the tables into C when the port is built | `build/port/english_lines.c` |
| The game's functions that draw a line, and those that hand one out, have ours in front of them. They ask for the English and go on with that | `port/text/lines.c`, `port/wrapped.tsv` |
| Some files of the game measure a line first, or put one together from parts. There `strlen`, `strcpy`, `strcat` and `sprintf` ask as well | `port/text_files.tsv`, `platform/text.c` |
| The answer lies in memory that the PS2 did not have | `platform/english.c` |

**The rules of the game do not see the language.** Speech is the hard case: it appears letter by letter, and the number of letters decides how long
it takes and how many random numbers are drawn. So the game goes on counting the Japanese line, and the same share of the English one is
drawn (`port/text/speech.c`). The list of lines waiting at the bottom of the screen keeps the Japanese too, because the game compares them.

**A question with its answers in one line** ("Press? Hot Cold Cancel") is changed by the game itself: it makes the chosen answer red. The table has
the line all white, as on the disc, and the English takes over the colours (`platform/english.c`).

**Lines stay long enough to be read.** A spoken line is on the screen for about 1.5 seconds, which is short for English. When the game fades it or
takes it away, `port/text/lingering.c` goes on drawing it until there has been time to read it and its voice has ended. Reading takes half a second
and one more for each 17 letters, but never more than 4 seconds past the game's own time. A newer line, a menu, another room or the
speaker's death ends it at once, and so does a voice that is cut because its speaker cries out or says something else. When another character needs
the only stream there is for voices, the line keeps its time for reading. The game does not know: the test plays the scenarios in both languages and compares the
game's state. Messages that wait for a button are not touched.

## Words in pictures

`english/file1/pictures.toml` lists them. The letters are cut from the disc's own font and pictures when the port runs, so no picture is kept here.

| Entry | What it does |
|---|---|
| `sign` | draws our words in place of one part of a picture, each time the game draws that part. Nothing lies under it, so nothing is covered |
| `edit` | changes the picture itself. Its `ground` says what is under the words |
| `kept` | a picture that keeps its Japanese, and why |

**No ground is made up.** Under the words must be nothing, one plain colour, or a ground that stands elsewhere in the same picture without words.
The test compares the edge of every changed box with the disc. Where the ground would have to be guessed, as on a photograph, the picture
stays as it is.

- The signs of one row have one size and the same space between them. When a key's name is long, all of them take short names, then small letters.
- `python3 -I tools/disc_pictures.py romdata.afs/select.tex` lists a file's pictures with their keys; a number after it shows one.
- The log says "no English for the part" when a listed part is drawn at a place that no entry has.

Where the Japanese lies on a photograph, the photograph stays as it is. A sign with `line` is drawn as well as the part, in the black above or below:
the warning of violence, and the twenty pages about the scenarios in the collection. It may have several lines.

`{who}` in the two lines about asking a partner is where the name goes; `write_asked_line` in `port/text/lines.c` puts it there.

## In Japanese

With `language = japanese` the words are the disc's, but the signs of buttons name what the player really has; only original mode shows circle and cross.
- A picture with a button and words in one: our sign takes the button's place, and the disc's words are cut from the picture and stand behind it. `words` in
  `pictures.toml` says where they are. A picture of a button alone needs nothing.
- One button, two uses, as "Cancel/Dash" in the pause menu: the words stay together, and with a keyboard both keys stand before them (`also` in
  `pictures.toml`).
- A line that names a button: `with_buttons` in `platform/english.c` puts the sign in its place. The English line says which of the player's keys that is.
- Where the disc has no words that fit, as in the row under the map, the sign has our own Japanese (`own_japanese` in `pictures.toml`), written with the
  disc's letters. No speaker of Japanese has read it yet.
- What speaks of the console (our own Japanese, which no speaker of Japanese has read yet): `english/japanese_words.tsv` changes those phrases in the disc's text, such as memory card into save folder.
  `tools/english.py` fails when one is left.
- The signs of the online lobby are made, but no screen shows them yet, as the online part is not built. Two things wait for it: Log and Page
  have no key on the keyboard, and Menu and About cannot stand in one row with their neighbours before the sign code knows which screen is drawn.

## The voices

The characters speak English on the disc. A program that writes down speech read all their files, and a subtitle now has the actor's words where that
reading is sure enough and fits the Japanese line.
- A voice file for one line: the words of the file. When the line also tells something that the voice does not, such as a place, a key or a name, it
  follows the actor's words.
- A file for several lines, such as "Hey!": the words of the file only where they say the same as the line. Otherwise the line stays ours.
- A line with several files has its words in `speech.tsv`, and those of a file that says it in another way in `voices.tsv`. `english_spoken` in
  `platform/english.c` picks them by the file that plays.
- A few scenes have a version for each character, with one text for all but other words in the sound. Those captions are in `voices.tsv` too, by the
  scene's sound file (`port/play/scene_captions.c`).
- Cries, breaths and moans stay as they were written.
- The scenes have one sound file each. Their captions in `subtitles.tsv` are the spoken sentences, divided as the disc divides its own captions; how long each
  stands is the disc's.

A line of both games stands in `english/file1/`. The few that File 2 needs in other words are in `english/file2/instead.tsv`.

In File 2 only short calls have voices: "Help me!", a name, a breath. The long lines have none, so they follow the text alone. Its scenes are spoken as in
File 1, and their captions are the spoken sentences. One is not settled: the end of the news after Wild Things, which no reading makes sense of.

## A fault of the game

`draw_file_text_page` (`file_reader_page_f1.c`) shows a page of a book. It counts the letters of the page, but steps over a colour mark of 4 letters in one
go. So it reads 3 bytes past the end for each mark, and draws what an older, longer page left there. In original mode this stays; outside it, the loop stops
at the end of the page. `tests/events/play-book.txt` turns such a page.

## The save system

The game asks whether to format a memory card and whether to create save data. On a PC neither makes sense, so the port answers Yes and shows nothing
(`port/menus/card_questions.c`). Every other question is shown and waits. `test_save_questions` opens all of them, in both languages, and fails when one has
nothing on the screen. `{save_problem}` and `{save_folder}` in a line say why the last save failed, as far as the PC tells, and where the folder is.

## Where the mouse finds the words

English words are often wider than the disc's, or stand elsewhere. `drawn_place` (`port/menus/pointer.h`, `drawing/drawn_places.c`) takes the place that a
thing has on the disc's screen and answers where it, or what stands for it, was drawn in the last step. In a list of events, `drawn` asks the same.

## Buttons and the console

- `platform/prompt.c` alone decides which key a prompt shows and what it is called; `drawing/prompt_signs.c` how it looks. The names of the looks
  are `prompt_look_names`, and `prompt_in_text` writes a sample of any of them.
- Outside original mode the save screens do not ask whether to format a memory card or to create save data (`port/menus/card_questions.c`).
- The test fails on words such as "memory card". The makers' names may stay.
