# Mouse and keyboard audit of the menus (2026-12-08, branch `mouse`)

Method: `tools/mouse_audit.py` drives a game headless through the --control FIFO (mouse X Y, tap and hold of the mouse
buttons, wheel, keys, snapshots). With `BH_POINTER_LOG=1` the runtime logs each menu's targets; the tool reads them back,
points at the middle of every target that sets a cursor and reads the cursor back (`Session.hover_all`). Each game was run
on its own disc image, with fresh settings (default bindings). Pictures: ~/Documents/OpenOutbreak-review/mouse-and-keyboard/.

## Changed

- **Right mouse button is back (cross) in the menus and the pause**, not confirm. It was confirm (circle); the owner's rule is
  right-click back. src/controls.cpp's defaults for menu_confirm, menu_back, pause_confirm and pause_back. A bindings.txt
  written before keeps the old defaults for those four actions unless they are still exactly the old ones, in which case the
  runtime moves them to the new ones (`Ps2GameControl::retired`, runtime LoadBindings). Not tested with an old bindings.txt.
  In play the right button still readies the weapon.

## Checked (both games unless noted; hover = the cursor written for every target; back = right click)

| Screen | File 2 | File 1 |
|---|---|---|
| Title menu | hover ok (5 targets); right click goes back to PRESS START | hover ok |
| OPTIONS (native settings screen) | opens by click; right click closes it to the title menu | not run |
| Character log list, pages | hover ok; wheel; right click one level back each | not run |
| Collection (File 2: first menu, grid; File 1: grid) | hover ok (25 targets); wheel; right click opens "Return to the title screen?"; its Yes/No hover ok; Yes leaves | same |
| DATA CONVERT (File 2) | opens by click; right click leaves | - |
| Single play, scenario select | not reached this run (the script stopped earlier) | hover ok (single play 2 targets, scenario select 7); right click goes to the title |
| Status screen (items, tabs, SPECIAL, FILE) in play | hover ok (7 targets); click on an item opens its actions; right click closes the actions, then the status screen | hover ok; the first cell was empty, so a click opened nothing (right) |
| Map (M) | opens; right click closes it | same |
| Pause (Escape) | this is the native settings screen: its own hover and right click close it | same |

## Findings

- The OPTIONS list and the pause are the native settings screen now. The original sound, brightness, screen position and
  pause-row finders in src/menus_title.cpp and src/menus_play.cpp can no longer be reached (Vblank is skipped while the
  native screen is open, src/controls.cpp); they are dead code. Left alone.
- The pointer log names a menu only when its name changes, so on the status screen the target list shown after a tab change
  (SPECIAL, FILE) is the ITEM tab's. Hover results taken there are not about the new tab.
- A bar to drag (the original sound and brightness screens) was written and then removed: those screens are unreachable now.

## Not done

- Drag-scroll of the character log's scroll bar (its scroll position was not found in memory), and drag on lists.
- Scenario, character and partner select, difficulty and start into play by mouse alone in File 2; File 1's character
  select, partner select and difficulty; network screens up to the software keyboard, File 1's software keyboard and text
  entry; the memory card questions; the results screen; the status screen's partner inventories.
- The lobby and the town's item shop and item box (docs/controls.md): they need a login to a live server.
- Pictures are 2x (--scale 2), not 4x: the machine's game slot was busy and the lead asked for no more game runs.
- Whole-screen keyboard-only walks were not repeated; the keys of the scripts that reached each screen (E, arrows, Tab, M,
  Escape) worked.
