# Mouse audit: a click acts on what is under the pointer

Rule (owner, 2026-12-08, end of docs/agent-briefs/common-rules.md): a click does what is under the pointer when the button is pressed,
not the item the cursor was on before, not the last one hovered, not a neighbour. The click's own position decides; hover only moves the
cursor to the same place.

Status: code read and fixed by the decomp agent while it waited for the game slot. Nothing here was run in a game window yet: the
screen-by-screen test below is still to do (agent A owns the mouse pass; this file is theirs to extend).

## How a click reaches the game (src/pointer.cpp, Vblank)

1. The runtime queues each click with the position it was made at (ps2_take_click gives that position, not the current one).
2. `Under()` finds the target whose box holds that position. Boxes are half open (`x >= x0 && x < x1`), so a click on the shared edge
   of two rows belongs to the lower or right one, the same way every time.
3. `Point()` writes the target's cursor value into the game's memory, and `Press()` sends the confirm button.
4. The game reads the button a frame or two later and acts on the cursor it finds then.

## Cases found in the code and fixed

| Case | What went wrong | Fix |
|---|---|---|
| Hover after a click | The next mouse move (any time before the game read the press) wrote the cursor to the item under the pointer then, so the press acted on the item the mouse had just moved to: a fast click-then-move landed on a neighbour. | While a click's press is in flight (`SettleBlanks` = 6 blanks, and any owed carousel steps) hover is kept but not applied; the cursor follows the pointer once the press has been taken. |
| Two clicks in one blank | Both were taken in one loop: the second wrote the cursor and replaced the first's press, so the first click acted on the second's item or was lost. | One click is taken per blank, and only when no press is in flight; the rest stay in the runtime's queue in order. |
| Click while hovering elsewhere | Already right: the click uses its own position, and `Point()` runs after the hover. Kept as it was. | none |
| Click between rows or on a row edge | Already deterministic (half-open boxes). | none |

## Still to test (each in File 1 and File 2, headless with tools/ai_scenario.py, --click and --snapshots, a picture before and after)

Title; single play; scenario and character select; difficulty; status (items, special, file); map; item box; shop; collection;
character log; lobby and network screens; file select, save and load; text entry. For each: hover one item then click another with no
pause; click near the top and bottom edges of a row and between two rows; move fast across several items then click; click twice in
quick succession on two items; click, then move at once to another item.
