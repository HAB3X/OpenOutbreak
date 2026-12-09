# Mouse and keyboard audit of the menus (2026-12-08, branch `mouse`)

Extended on 2026-12-09 (branch `input-audit`): [input-audit.md](input-audit.md) closes this page's "Not done" list and adds the native screens and play.

Method: `tools/mouse_audit.py` drives a game headless through the --control FIFO (mouse X Y, tap and hold of the mouse
buttons, wheel, keys, snapshots). With `BH_POINTER_LOG=1` the runtime logs each menu's targets; the tool reads them back,
points at the middle of every target that sets a cursor and reads the cursor back (`Session.hover_all`). Each game was run
on its own disc image, with fresh settings (default bindings). Pictures: ~/Documents/OpenOutbreak-review/mouse-and-keyboard/.

## Changed

- **The right mouse button does nothing in the menus, the settings and pause screens and the title** (owner, 2026-12-08: right
  click as back or confirm is not intuitive). It stays the weapon's ready in play, and a key's cell in the Controls tab can
  still be bound to it, as can menu_back or menu_confirm in bindings.txt. src/controls.cpp's defaults, src/native_settings.cpp
  (its right-button branches are gone; the left button and the keys are unchanged). A bindings.txt written with the old
  confirm default, or with the back default of an earlier build of this branch, moves to the new defaults
  (`Ps2GameControl::retired`, runtime LoadBindings); not tried against an old file.
- **A click on an empty place leaves an item's actions** (cross), as Escape does; a click on an action runs it (src/menus_play.cpp).
- **The pointer log names changed targets** (`BH_POINTER_LOG`): the same menu with other targets, after a tab change,
  is logged again (src/pointer.cpp).

## Checked (a fresh settings folder; each game on its own disc; pictures at 4x for the ones marked *)

For every screen: the cursor read back after pointing at the middle of each target that sets one (hover), at each target's four
corners (edges: the first target containing the point must be the one the cursor is on), one place pointed at and another
clicked with no pause (flick: the click acts on what is under it), the right button changed nothing, and Escape went back.

| Screen | File 2 | File 1 |
|---|---|---|
| Title menu | hover ok | hover ok |
| Single play * | ok | ok |
| Scenario select * | ok; flick on the card goes on | ok |
| Character select * | ok; flick on the portrait goes on | ok; goes to difficulty |
| Partner select * | ok; two picks; Escape goes back | - |
| Difficulty | not reached: the second partner click started the game (see below) | ok (the original screen; hover, edges, right click nothing) |
| Status screen, item actions * | flick on an item opens its actions; right click nothing; click on an empty place leaves; Escape too | cells hover ok; the first cell was empty |
| Network Play: message, NET file dialogs, "Format it?", "Stop creating the NET file?" * | not run | hover, edges and flick ok; the flow went on through each dialog to "There is no NET file. Go back to the menu screen?" |
| Collection, collection's question, DATA CONVERT, character log | hover ok (earlier run, 2x pictures) | hover ok |
| Map, pause, settings | native screens; their own hover | same |

## Findings

- The OPTIONS list and the pause are the native settings screen. The original sound, brightness, screen position and pause-row
  finders in src/menus_title.cpp and src/menus_play.cpp are no longer reachable (Vblank is skipped while it is open,
  src/controls.cpp). Left alone.
- The selects (cards, portraits, arrows, hints) have no cursor to read: they press buttons. Hover and edges were vacuous there;
  the flicks and Escape walk were the checks.
- **Combine and give**: after "Combine" the game asks for the item to combine with; a click there confirms the item the keys'
  cursor is on, not the one under the pointer. Not fixed (the cursor is not located).
- File 2's difficulty screen was not found by a finder after the second partner (the screen was named "no menu"); the click then
  started the scenario. Not looked into further; the lead's new difficulty screen (src/native_settings.cpp, not yet committed)
  replaces it.

## Not done

- The lead's native difficulty screen (SelectFrame): not committed, so not in this branch to test.
- File 1's software keyboard (the card had no NET file to get that far), the results screen, the status screen's partner
  inventories, the character log's scroll-bar drag (its position was not found in memory), File 2's difficulty.
- The lobby and the town's item shop and item box need a login to a live server.
- Pictures not re-taken at 4x: title, character log, collection, map (still 2x in the review folder).
