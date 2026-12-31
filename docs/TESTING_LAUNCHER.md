# Trying the launcher

You write a list of what a player does: keys, mouse, controller, files. The launcher plays it and saves pictures. No window opens and nothing is
heard, and your own keyboard and mouse are left alone. Compare what you see with [PLAYING.md](PLAYING.md), the player's page.

```
./play my-list.txt            # a player's first day
./play my-list.txt again      # goes on where the last list ended
./play my-list.txt see bar.txt        # the game that your list starts walks into the bar and keeps pictures: pictures/my-list/game
```

The pictures go to `pictures/my-list/`. On the screen you get your list again with the time of each line, and each change of screen. When a line
doesn't work, the list stops and names it. When the launcher's own code complains, the list fails at its end.

## A list

One order a line. `#` starts a remark.

```
wait 1
picture start
drop file1.iso
until checking
picture ring
key tap Escape
until home
key tap Down
tell                      # what has the focus, as a screen reader says it
key tap Enter
```

| Order | What happens |
|---|---|
| `wait 0.5` | nothing, for half a second |
| `until home` | waits until this screen is there, at most 2 minutes. The names are below |
| `still home` | stops the list if this screen is not up now |
| `expect Save Imported` | waits up to 30 seconds for these words on the screen, then stops the list if they are not there |
| `not Save Restored` | stops the list if these words are on the screen |
| `focus Cancel` | waits up to 3 seconds until this has the focus |
| `place Quit` | says where this is, and stops the list if it is not wholly in the window |
| `key tap Down`, `key down Tab`, `key up Tab` | a key. Names: `Up` `Down` `Left` `Right` `Enter` `Escape` `Space` `Tab` `Shift+Tab` `O` `F11` |
| `mouse to 480 360`, `mouse by 5 0` | moves the mouse to this place in the window, or by this much. Pointing counts from the second movement on |
| `mouse at Settings` | moves the mouse to the thing whose name begins so |
| `click`, `click right` | a click where the mouse is. It does not count within half a second of the last click or of a change of the page |
| `calm` | waits until a click would count |
| `mouse press`, `mouse release` | hold the left button, and let it go: for dragging, with `mouse by` between them |
| `wheel up 3`, `wheel down 1` | turns the wheel |
| `controller 1 in`, `controller 1 out` | plugs a controller in, pulls it out. There can be four |
| `controller 1 down A`, `controller 1 up A` | a button: `A` `B` `X` `Y`, `Up` `Down` `Left` `Right`, `Start`, `Back` |
| `controller 1 stick 0 1` | pushes the left stick: across, then down, from -1 to 1. `0 0` lets it go |
| `drop american.iso` | drops a file on the window |
| `window size 800 600` | gives the window another size. It starts at 1440 by 900 |
| `picture NAME` | saves what the window shows |
| `tell`, `tell all` | says what has the focus, or everything on the screen, as a screen reader gets it |

Put a `wait 0.2` between `down` and `up` of a controller's button: it is asked 60 times a second. Pictures change over half a second.

Screens: `first`, `checking` (the disc check), `error` (a file that does not fit), `home`, `scan`, `browse` (our own list of files),
`saves`, `replace`, `restore`, `unsafe` (no backup could be made), `mods`, `mod` (one of them), `remove`, `settings`, `appearance`, `disc images`, `troubleshooting`, `stopped` (the game did not start, or ended by itself), and
`game` while the game runs.

## The finished downloads

`python3 -I tools/launcher.py start` starts each on its system, without a window on this Mac: the Mac app for both chips (Intel's in Rosetta), Linux's and Windows' in the Linux
machine, the latter in Wine. Wine's own folder there is `~/openoutbreak-wine`. Two things about it:

- Setting up such a folder fails while the machine runs x86_64 programs in Rosetta, because a part of it is 32 bit. Copy one that was made before.
- Wine 10 has no `WcsCreateIccProfile`, which Qt calls when a screen has a colour profile. Delete the files in `drive_c/windows/system32/spool/drivers/color`. Windows itself has it.

## Files to drop

They are in `files`, which is also where the search looks and where the launcher's own list of files begins.

| File | It is |
|---|---|
| `file1.iso`, `file2.iso` | the two Japanese discs |
| `card.ps2`, `no-card.ps2` | a memory card of PCSX2 with a save of File 1; a file that is none |
| `spoiled.ps2`, `copied-page.ps2` | the same card with one letter damaged; with one part of the save written over another |
| `mods/...` | texture packs, archives and characters: see TASKS.md |
| `file2.ps2`, `both.ps2`, `no-main-file.ps2` | a save of File 2; one of each game; a save that has lost its main file |
| `a folder` | a folder |
| `american.iso`, `european2.iso`, `changed.iso`, `another-game.iso`, `cut-off.iso`, `no-disc.iso`, `alone.cue` | small files that are wrong, each in its way |

## What is different from a player's day

- The game runs for 10 of its seconds, unseen, and ends. With `see bar.txt` it runs until its own list ends.
- Every file is chosen in the launcher's own list; the system's window for files can't be tried this way.
- Shortcuts and reports go to `day/desktop`, settings and saves to `day/data`.
