# Save files (item 12) and the unlock row's save (sweep finding M7)

Branch `oo-saves`, on top of the Original gate (`oo-core` 5344e82). Built and unit-tested. No game was run: everything under
"Needs a run" below is unproven in play.

## What it does

The Saves tab has a new row, **Keep saves as**: "PS2 memory card" (the default, exactly as before) or "Save files". With Save files:

- Each save is one file, `<name>.obsave`, in `OpenOutbreak Saves/File 1/Profile 1/` (File 2 and the other profiles have their own
  folders). The folder holds as many as the player likes. Copying a file is a whole backup.
- **Save slot** picks which save the profile plays (from the next start). **New save slot** and **Copy save to a new slot** make more.
- **Save folder** moves the saves: the settings folder (default), Documents, iCloud Drive, Dropbox or OneDrive when this computer has
  that folder, or a path written as `folder=` in `save-files.txt` ("Custom"). The saves are copied to the folder chosen, never
  moved. There is no cloud code: a synced folder does the syncing.
- The first time, the saves on the profile's memory card image are copied into the slot "Memory card". The card image is only read.
  `imported.txt` in the folder records it.
- Back up, put back and "Bring in a PCSX2 card" work on save files too. A backup of the played slot is made at each start (ten
  kept), in `Backups`. Putting a backup back happens at the next start, because the running game would write its loaded save
  over it.
- **Write save as a PS2 card** writes the slot as a `.ps2` card image (for PCSX2, or to go back to the card way), so a save stays
  readable both ways.
- The rows are kept by the Original gate: saves work the same in a Classic (PS2) scenario.

## How it works

The game's own save code (libmc2, inside both games) only knows a memory card, and the runtime gives it one as pages
(`runtime/src/iop/mc2.cpp`). Nothing in the game is hooked for this. Instead:

1. `src/save_card.cpp` reads and builds the card's file system (the layout both games' libmc2 leaves; checked against cards
   formatted by File 1 and File 2, and a PCSX2 card).
2. When the game first uses the card, `src/saves.cpp` lays the slot's save out as a card image
   (`<settings>/save-files/profile-N.ps2`) and gives the runtime that image (`ps2_memcard_set_image`, new).
3. Each frame it watches the runtime's count of card writes (`ps2_memcard_writes`, new). After a write, once the card has been
   left alone for 60 frames and the game's own save job has ended (the decompilation's `MemcardWork.writing`), the image's saves are
   read back out and written to the slot's file.
4. `src/save_file.cpp` writes safely: a temporary file beside the save, flushed to the disk (F_FULLFSYNC on macOS), read back and
   compared, then renamed over the save. A marker beside the card image says "this holds a save not yet in the file"; if the run
   ends first, the next start takes the save out before doing anything else.

A card image that does not read as a whole card is never taken into a slot. A slot whose file is damaged is left as it is, said on
the Saves tab, and the run plays a new slot.

The page ECC moved to `ps2/memcard_ecc.h` so the runtime and the image builder share one copy.

## Unlock everything (M7)

`src/comfort_unlock.cpp` no longer changes the player's save. The unlocks are held in the game's memory only: the player's own bits
are put back into the save image the game builds for the card (File 1's `reset_save_image`, 0x1C3510, now an override), and into
memory when the row is off, in a Classic scenario, or outside single play (so a lobby is sent the player's own record). The row is
File 1 only, as before. Progress earned while the row is on is not kept (everything already reads as unlocked, so the game has
nothing to earn); the row's description says the save keeps its own.

Not changed: the Cheats tab's own unlock rows (`src/cheats.cpp`: scenarios, infinity, costumes, NPCs) still write the save. They
are cheats behind the cheats switch; the same fix would apply if the owner wants it.

## Tests (ctest)

- `save_files`: the card image (round trip, layout facts read from real cards, damage refused), the file format (cut at every
  length and every byte changed: always refused), the import (card image not changed by a byte), backups, and crash safety (a
  process saving in a loop is killed 20 times; the file is always whole). `BH_TEST_CARD=<card.ps2>` also checks a real card.
- `saves_tab`: the Saves tab's code against stand-ins for the runtime: import, the game's writes taken into the file only after
  the game has finished, a run that ended early, slots, the folder row, a damaged slot, restore.
- `comfort_unlock`: the save image and the memory have the player's own bits (checked by breaking the code: the test fails).
- `ui_text_check` now also checks the slot and folder rows' text.

## Needs a run

- That both games accept a card image built by `save_card.cpp` (load a save from a slot). The superblock matches the games'
  formatted cards byte for byte, but no game has read a built image yet. If a game refused it, it would say the card is unformatted
  or the data damaged; the slot's file and the old card image are untouched either way.
- That a real save in each game lands in the slot's file, and that the 60 quiet frames plus the job check never catch a half-written
  card in practice. Saving costs one read of the 8 MB image and one file write about a second after the game finishes: look for a hitch.
- The unlock row in File 1: save with it on, turn it off, load: the save has only real progress. And that the play mode byte is
  already "network" before the game sends the record to a lobby.
- No card on this Mac holds a real game save (only the network settings), so the import was run on built cards and on those.

## Left

- The game has no save list of its own (one save a card), so the slots are listed in the options' Saves tab, not on a load screen.
  A slot list on the title's own continue screen would be new screen work.
- Switching slot, profile, storage and putting a backup back apply at the next start. Doing it live needs the game to reload its
  save.
- The launcher still knows only card images (its Saves page, its saves folder choice). A folder picker there would set `folder=`.
- Going back from Save files to the memory card does not copy saves onto the card image (use Write save as a PS2 card and the
  import folder). Saves made on the card after the one-time import are not brought in again (use Bring in a PCSX2 card).
- File 3 uses File 2's program, so it shares File 2's save files folder.
- Autosave, quick save and rewind are untouched.
