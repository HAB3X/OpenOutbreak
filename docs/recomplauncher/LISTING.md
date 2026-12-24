# RecompLauncher listing for OpenOutbreak (draft, nothing sent)

RecompLauncher is a catalogue and launcher for fan-made PC ports of console games. It installs a port from the port's own GitHub
releases and sets it up from one file the port ships, `recomplauncher.json`. This folder holds a draft of that file for OpenOutbreak
and the list of what is still missing. Nothing has been submitted, no account was made and nothing was added to a release.

Read from their public documents on 24 December 2026 (github.com/elripalda/RecompLauncher, `docs/DEVELOPERS.md`, `ADD-SUPPORT.md`,
`SETUP-INPUTS.md`, the schema and the PS2 example). Their repository is GPL-3.0: only the format was read, nothing was copied.

## Where it stands

- `recomplauncher.draft.json` passes their schema (checked with the `jsonschema` Python package against their
  `recomplauncher.schema.json`).
- It cannot ship yet. It uses three launcher options OpenOutbreak does not have (`--play`, `--disc=`, `--prepare`), and the port breaks
  four of their rules today. The list is under "What the port needs first".
- The next step is the owner's: decide whether to list at all (see "For the owner to decide").

## What their format needs, and what the draft says

| Their part | What it is for | In the draft |
|---|---|---|
| `inputs` | The player's own copy, checked when picked | Two disc images, one for each game. Each is checked by its boot file (`SLPM_654.28`, `SLPM_656.92`) and its serial (`SLPM-65428`, `SLPM-65692`), the codes `tools/make_app.py` already uses |
| `games` | Several games in one release (a "pack") | File 1 and File 2 as two games. Each lists only its own disc, so a player with one disc is asked for one disc. This keeps the owner's one-disc rule |
| `start` | The program Play starts, and its options | The launcher on each system: `OpenOutbreak.exe`, `OpenOutbreak.app`, `biohazard-launcher`. `--config` and `--game-settings` (both exist today) put every setting and save under their data folder |
| `prepare` | A setup step with no window, run once | Making the English patch from the player's disc, which our wizard does today in a window |
| `saves` | What their backups copy | Each game's memory card folder |
| `folders`, `actions` | Buttons on the game's page | A button that opens the Packs folder. Packs stay launcher-side, as the owner decided |
| `config`, `settings` | The port's settings shown in their launcher | Left out on purpose: the owner's rule is that settings live only in the game's own screens |
| `system` | Minimum and recommended PC | Left out: their rule is to copy only what the project states, and our README states systems, not hardware |
| `dumps` | A "verified" badge when the copy matches a known good dump | Left out: it needs the size and CRC32 of each disc from Redump, which were not looked up |

## What the port needs first

Each line is a rule of theirs that a release is sent back for, and what OpenOutbreak does today.

1. **Start a game without our launcher window.** They start one program and pass the game and the disc. Our launcher always opens its
   window. Needed: `--play file1|file2 --disc=PATH`, which starts that game and shows nothing else.
2. **A setup step with no window.** Needed: `--prepare --file1=PATH --file2=PATH`, which makes the English patch for each disc given,
   prints lines like `progress 0.4 Drawing the menu text`, prints `progress 1 Already built` when there is nothing to do, and ends with
   0. A wrong disc is answered with `wrong-input file1 <reason>`.
3. **Write only inside their data folder.** They pass it as `RECOMPLAUNCHER_DATA`. Today our settings, saves and logs go to the
   system's usual place (on a Mac, Application Support). The two existing options in `start.args` cover the launcher and the games'
   settings; logs, the English patch and the Packs folder have to follow, and the folder names in the draft (`{data}/file1/memcards`,
   `{data}/file1/logs`, `{data}/launcher/packs`) must be checked against what the code writes.
4. **No update check when `RECOMPLAUNCHER=1`.** Our launcher has an update check (`launcher-qt/src/update.cpp`). It must stay off when
   that variable is set.
5. **The file in every download.** `recomplauncher.json` goes at the top of each zip beside the program (on a Mac beside
   `OpenOutbreak.app`). The packing tools (`tools/make_app.py`, `make_windows.py`, `make_linux.py`) would copy it in; they do not yet.
6. **Linux as one AppImage.** They install an AppImage and treat a tarball as a backup only. We ship tarballs. Not a blocker, but the
   Linux download is second class until there is an AppImage.
7. **All source public.** They list only projects whose whole source is in a public repository. `HAB3X/OpenOutbreak` is public, and the
   release is built without the private ported source, so this holds as long as the released commit is pushed there.

## For the owner to decide

- **Whether to list.** A listing puts the project in front of many more people. The design notes record a takedown risk for a public
  port of a Capcom game; a catalogue entry raises how visible it is.
- **Whose account.** Submitting needs a free developer account on recomplauncher.com, signed in with the GitHub account that owns the
  repository. Only the owner can make it and send the form.
- **Artwork.** A pack needs its own pictures, added on their site: a cover (600×900), a backdrop (1920×620 or larger), a logo (PNG,
  see-through background), an icon (512×512) and a wide picture (920×430). They must be our own art, not Capcom's.
- **The names.** The draft calls the games "Biohazard Outbreak" and "Biohazard Outbreak File 2", the Japanese titles, because only the
  Japanese discs run.

## When the gaps are closed

1. Rename the draft to `recomplauncher.json` at the top of the repository and have the three packing tools copy it into each download.
2. Open the unpacked folder in their launcher's Developer tools ("Checking your file" in their guide): it lists every path and option
   that does not fit.
3. Publish a release with the file in it, then send the repository through their form. Until then nothing is sent.
