# The PS2-only chores in both games (2026-12-08)

The things the player does or waits through only because the game ran on a PlayStation 2: a network adaptor, a memory card, a disc drive. Each is
to be answered for the player (as if the PS2 side had succeeded), with the original behaviour kept as an option, "Original PS2 prompts".

Evidence: the games' own texts (`translations/`), the screen code (`src/menus_net.cpp`, `src/menus_save.cpp`, `src/network.cpp`) and
`docs/network.md`. A screen is listed because its text or code was seen. Which function raises each message (the decomp's address) is not
traced yet; that is the next step before any hook is written. **Nothing in this list is built yet** (see the status column).

## 1. The network side

| Screen or wait | File 1 | File 2 | Seen in | Instead | Status |
|---|---|---|---|---|---|
| Caution / manners screen before Network Play ("Next", "Back") | yes | yes | `menus_net.cpp` (the caution: flag 0x10000), netwk texts | go on | not built |
| "Create a new NET file?" / "A NET file already exists" / format the card for it | yes | yes | `network.tsv`, `netwk.tsv` | the profile folder keeps the settings | not built |
| Broadband / dial-up / modem choice, "Connecting by broadband", "Same as last time", "Erase login ID" | yes | yes | `menus_net.cpp` (the broadband menu, 13 layouts) | always the Mac's network | not built |
| The connection list, network settings, proxy settings | yes | yes | `src/network.cpp` (already skipped: it connects with the Mac's configuration) | already done | done (earlier) |
| Network adaptor / device checks ("Check that a supported device is connected", "Device: not usable") | yes | yes | netwk texts | there is always one | not built |
| DNAS authentication and its waits ("DNAS authenticating", "DNAS server error", "All DNAS services have ended") | yes | yes | netwk texts, `docs/network.md` | the progress bar answered at once | not built |
| Terms of use, "Do you agree to the latest Online Game Terms of Use?", MMBB terms | yes | yes | netwk texts | accepted once, kept | not built |
| The KDDI browser's login page (ID, password, LOGIN) | yes | yes | `docs/network.md` | no accounts: the username is sent | not built (the PS2 servers still need it) |
| "Connecting to the server", "Could not connect...Reconnect?", timeouts and errors | yes | yes | netwk texts | our own error lines | not built |
| SELECT CAPCOM ID (up to 3 IDs, handle name) | yes | yes | `menus_lobby.cpp` | the username | not built |
| Charges notice ("Connecting costs a call charge", "13 yen a minute") | yes | yes | netwk texts | gone | not built |

## 2. The memory card and saving

| Screen or message | File 1 | File 2 | Seen in | Instead | Status |
|---|---|---|---|---|---|
| "Checking the save data..." | yes | yes | `exe.tsv` | gone | not built |
| "Formatting the save data..." / "Format it?" / "could not be formatted" | yes | yes | `exe.tsv`, `netwk.tsv` | gone | not built |
| "The save data is missing / not formatted / could not be accessed / was changed" | yes | yes | `exe.tsv` | gone; a missing save is a new game | not built |
| "There is not enough free space" / "%a KB or more of free space is needed" | yes | yes | `exe.tsv`, `network.tsv` | gone | not built |
| "Overwrite it?" / "Overwrite the following data?" / "Saving will overwrite your scenario" | yes | yes | `exe.tsv` | at most one confirmation | not built |
| "Do not quit the game, turn off the power" / "Do not turn off the system" while saving | yes | yes | `exe.tsv`, `devices.tsv` | gone | not built |
| "Autosaving main data...", "Autosave turned on/off", "Autosave finished" | yes | yes | `exe.tsv` | an autosave option in the settings | partly the game's own |
| The memory card slot choice ("Choose where to save / load") | yes | yes | netwk texts | the profile's save folder | not built |
| The title's save/load screens (`menus_save.cpp`) | yes | yes | `menus_save.cpp` | kept, on the profile folder | not built |

## 3. The disc and start-up

| Screen or message | File 1 | File 2 | Seen in | Instead | Status |
|---|---|---|---|---|---|
| HDD install: "Install now?", "Installing the game data...", "No install drive was found", "Overwrite the installation?", "Please reinstall" | removed from the menu already (item 149) | the same | `exe.tsv` | nothing to install | done (the row is gone) |
| "Use the data on the disc?", "Read the game data from the disc" | no | yes | `exe.tsv` | the PC reads the image | not built |
| Disc-only / install-only / DVD-ROM / HDD room kinds in the lobby | yes | yes | netwk texts | every room is the same kind | not built |
| Start-up warnings and logos (the movies and PRESS START) | yes | yes | `src/intro.cpp` (the skip is done) | skippable already | done (earlier) |

## Where the work stands

Written: this list. Built: nothing new for the chores. The network chores are tied to the real PS2 servers (DNAS, the login page): they can only
be checked against a real server, so they are not guessed at without one. The memory-card chores can be checked locally (a save and a load on the
profile folder), which is where the work would start.
