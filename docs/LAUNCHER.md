# The launcher

It finds and checks the player's disc, starts the game, and looks after the saves. [PLAYING.md](PLAYING.md) is the player's page,
[TESTING_LAUNCHER.md](TESTING_LAUNCHER.md) says how to try it without a window.

**Where it stands (31 December 2026):** built for Macs with both kinds of chip, Windows, and Linux on both kinds of processor ([BUILDING.md](BUILDING.md), "The downloads"). The owner chose the look from three
designs: the film from the player's disc fills the window and the menu lies on it, and a ring fills while a disc is checked.

```
python3 -I tools/launcher.py app       # build/OpenOutbreak.app; needs the game from tools/port.py build
python3 -I tools/launcher.py test      # 32 tests, the words, the game in both languages, and every list in
                                       # launcher/tests/lists; "test app": all but the 32 by the finished app
```

## Nothing has to be prepared

English is inside the game, the game reads straight from the disc image and plays the disc's own films. So there is no set-up, no copy and no wait.

| Step | Time on the owner's Mac |
|---|---|
| Which disc is it? The file the disc starts with names the game; its checksum tells the version | 2 thousandths of a second; then Play works |
| Is it damaged? Every file is read once and compared with `launcher/discs/`, made by `tools/disc_checksums.py` | 4 to 7 seconds, longer on a hard disk |

`launcher/src/known_disc.cpp` has the table of discs. A release that becomes playable is a changed row, and a list of checksums.

The check screen stays until the player leaves it, because the game's language is chosen there. That choice is the `language` line of the game's
`settings.txt`; Original Mode is another (`original_mode`), which the game can change too. English is in the program, so nothing is patched and nothing has to be waited for.

## Words

The owner approved every word: [COPY.md](../launcher/COPY.md) is the one list. The test reads all strings in the
source and all that the running program tells a screen reader, and fails on any other, and on a sentence of more than 12 words. Headings, buttons and
rows have Title Case; a row is a label and a value; an error says what happened, then what to do.

## What is where

| Folder | What it holds |
|---|---|
| `launcher/src/` | discs, saves and memory cards, starting the game and the report, the film, the drawn city, the ring, controllers, the testers' driver |
| `launcher/qml/` | the screens. `App.qml` has the colours and sizes, `ScreenFrame.qml` what all screens share |
| `launcher/tests/` | the tests, and lists that play the whole program |

- **Paintings** (`artwork.cpp` has the list, and what part of each has to be seen) are read from the disc in a thread, enlarged three times by Lanczos' filter and cut to the window. File 1's
  figures are lifted off their plain ground. Nothing of them is stored.
- **Pictures of the game** come from the player's image while the launcher runs, through the game's own film decoder (`platform/mpeg_*.c`). Nothing
  of them is stored. Without a disc it shows a city it draws itself.
- **The game** is a program of its own: `outbreak --disc IMAGE --card SAVES --settings FILE --controls FILE [--original]`. The launcher hides
  while it runs. Exit status 0 is a normal end, and so is 3: the game was closed before its start was over. All else is shown as an error, with a
  report that names no home folder.
- **Two games, two programs:** `outbreak` and `outbreak2` stand beside the launcher (`--game`, `--game2`). The game with the focus on the first page is the chosen one: the film behind, the
  language, Original Mode and the disc check are its own. Everything a player has is in `file1` and `file2`, side by side, because DATA CONVERT of one game reads the other's save there; so
  both saves are backed up around each game.
- **Input.** `launcher/src/device.cpp` alone decides what counts: nothing may reach a thing that has just come under the mouse, so a click counts only
  half a second after the last click and after the last change of the page.
- **The film** has a disturbance around every cut, which its makers put in (our decoder and ffmpeg's give the same picture). The launcher shows the four calm
  parts, at half speed, and fades from one to the next.
- **Saves.** Whatever takes the place of a save is made whole first, and the save is backed up before; when that fails, nothing changes. Importing and restoring ask first. A
  backup that is there already is not stored twice, one the player made never goes, and only playing throws away automatic ones after the last 10.
- **Memory cards.** A damaged save never comes in. Three things have to fit (`card_image.cpp`, `save_check.cpp`): the card's own check bytes, along the
  whole way to the save; its folders, with nothing where the console writes nothing; and the sum that the game itself writes into a save, with the icon
  files, which are the same in every save of File 1. Cards without check bytes are judged by the last two. A save without its main file is not one.
- **Mods** are in a document of their own: [MODS.md](MODS.md). `LAUNCHER_MODS` in `launcher/CMakeLists.txt` switches them off.
- **RecompLauncher**, a program that installs ports, starts ours with `--prepare --file1=DISC --file2=DISC`, which remembers the discs without a window and ends, and then with
  `--play --file1=DISC`. It says in `RECOMPLAUNCHER_DATA` where everything is to be kept. [recomplauncher.json](../recomplauncher.json), in every download, tells it so.
- **Profiles** (`launcher/src/profiles.h`): the first is the player's folder itself, so nothing was moved for them; the others are in `profiles`. The launcher starts with the one used last, or with
  `--profile NAME` for one time.
- **Shortcuts** run `outbreak-launcher --play file1` or `file2`, so they still work, or say why not, when the disc has moved.
- **Letters** are at least 18 dots high and grow with the window, up to twice as large by choice; name, title and keys stay while a page scrolls
  ([Xbox guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101)). Every control has a name and a role for
  screen readers. With reduced motion the film is a still picture, and there is no rain and no sliding.

## Updates

When the launcher starts, it looks at the releases page. A newer version is a line on the first page: Update, What's New, Later. Settings has a switch, Check for Updates. Without a
connection, with a slow one or a broken answer, nothing is shown and nothing waits.

| Step | What makes it safe | File in `launcher/src/` |
|---|---|---|
| Look | https to `api.github.com` alone, with the game's own encrypted lines, so the system judges the certificate. 2 MB at most. All that is sent is the name `OpenOutbreak` | `web.cpp` |
| Read | Only versions like `v0.5.1` or `v0.5.1-beta2`, only upwards, only with a file for this system. Betas are only for players of a beta. The notes are plain text | `release.cpp` |
| Download | `SHA256SUMS.txt` of the same release first, then the file, no larger than announced. Size and sum must fit, or it is thrown away | `updater.cpp` |
| Unpack | Beside the program, on the same disk. Only plain files and folders with plain names; no link, no way out of the folder | `installed.cpp` |
| Exchange | `launcher/swap/swap.c` runs while the launcher is closed. It exchanges the two folders whole and starts the new one. When its first picture is not there within a minute, or it ends before, the old one comes back | `swap.c` |

- **A release needs** the four files and `SHA256SUMS.txt` under the names that `tools/downloads.py` gives them, and a tag that is `v` and the version in those names. The sums come from the same
  page as the files: they find a damaged download, not a page in the wrong hands.
- **The player's own files** in the program's folder, a disc image perhaps, move along: `files.txt` in the download says which files are ours. Saves and settings are somewhere else and are not touched.
- **The releases page opens instead** where the folder may not be written, where the program does not lie in a folder of its own, and when the same version has failed before.
- **Not while a game is open,** one of another launcher neither. The update is then ready and waits for Restart to Update.
- **RecompLauncher** updates by itself, so a launcher that it has started does not look. Neither does one that a shortcut has started.
- **Trying it:** `tools/update_trial.py`. A build with `LAUNCHER_TEST_UPDATES` asks a stand-in on this computer in place of every server; every other build has no such setting.

## What it is built with, and why

Qt Quick 6.12 for the window, SDL3 for controllers and the system's file window.

| | Qt Quick | SDL3 and our own drawing | A web page in a window | Each system's own |
|---|---|---|---|---|
| Letters: line breaks, Japanese file names, sizes | built in | to be written | built in | built in |
| Screen reader | built in | needs AccessKit and much work | built in | built in |
| Licence | LGPL 3: its libraries stay separate files | zlib | differs | the systems' own |
| Programs to look after | one | one | one | three |

The downloads have a Qt of their own and are 23 to 42 MB. The first picture is there after 0.15 to
0.2 seconds, 0.4 the first time; measured without a window.

## Left out, or not proven

- **Never opened on a screen by a test:** the window itself, the system's file window, the app started from the Finder. The owner's Mac was in use.
  What the graphics card draws was checked in a window that is never shown (`--graphics-card`).
- **Real screen readers.** The tests read what the program tells them, but VoiceOver, Narrator, NVDA and Orca have not been tried.
- **Real controllers.** The tests use SDL's stand-ins.
- **PCSX2's memory cards that are folders** can't be imported.
- **No real Intel Mac, Windows or Linux computer.** Intel's half of the Mac app ran in Rosetta, Windows' in Wine, Linux's in the machine `bh-linux`, all without a graphics card but the first.
- **A shortcut on Windows** works in Wine when OpenOutbreak is in a folder with plain letters. In one with Japanese letters Wine does not find the program; whether Windows does is not known.
