# Keyboard and mouse: what to check by hand

About ten minutes. Run each game once (File 1, then File 2) with its own disc. Every line says what to do and what should happen. The same
checks are made by `tools/input_audit.py` (see [research/input-audit.md](research/input-audit.md)); this list is for a person at the keyboard.

Rules that hold on every screen:

- A click does what is under the pointer, even if you moved the pointer and clicked at once.
- The right mouse button does nothing in any menu. (In play it readies the weapon.)
- Escape is back. The tab list leaves the screen with Escape; rows go back to the tab list first.
- Every key is a row in OPTIONS (or the pause) > Controls, and can be changed there. There are no hidden keys.
- The pad's Square (the keyboard's F) does what Del does in the settings.

## Title and the selects

| Screen | Do | Should happen |
|---|---|---|
| Title menu | Move the pointer over each row | The row lights as you point |
| | Click NETWORK PLAY, then Escape | The online browser opens; Escape returns |
| | Click OPTIONS | The settings open (see "Settings") |
| Single play > scenario select | Click the left and right arrows, the wheel, the card | Cards slide; the middle card starts the scenario |
| Character select | Point at a portrait, click | That character is chosen; Escape goes back one screen |
| Partner select (File 2) | Click two partners | Two partners are chosen; Escape goes back |
| Difficulty box | Point at Easy, Normal, Hard, Very Hard, Custom | The box under the pointer is marked, all four labels stay visible |
| | Press Down from Very Hard, then Up | Custom is marked, then Very Hard again |
| | Click Custom | The Custom page opens with its first row marked; Up and Down move it at once |
| | Press S (or Down) on the Custom page | The cursor goes down. The scenario does not start |
| | Click START [Tab] on the Custom page | The scenario starts with those numbers |
| | Click BACK or press Escape | Back to the difficulty box, then to the select |

## Settings (title: OPTIONS; in play: Escape)

| Do | Should happen |
|---|---|
| Open in play with Escape | The pause settings open on the Display tab |
| Point at each tab, each row, each arrow, each value | The row under the pointer is marked |
| Click a tab | Its page shows; the cursor is on the tab list |
| Wheel over the tab list / over the rows | The tab turns / the rows scroll three at a time |
| Click or drag the scroll bar at the right of the rows | The rows follow |
| Click the arrows or the value of a row | The value steps; a click on the bar of a slider sets it, dragging moves it |
| Down/Up (or S/W) on the tab list, Return or Right | Tab changes / the cursor goes into the rows |
| Left and Right on a row | The value changes (on a key row: the cell) |
| PageUp, PageDown, Home, End | The rows scroll |
| Del (pad: Square, keyboard: F) on a changed row | The row goes back to how it was |
| Up on the first tab in play | The Quit tab, the last one, is marked |
| Return on the Quit tab | "Quit to the main menu?" with Yes and No, No marked; Backspace or No goes back |
| Yes | "You Died", the results, then the main menu; a new scenario starts as usual |
| Right click anywhere | Nothing |
| Escape, once in the rows (the title's OPTIONS) | Back to the tab list |
| Escape on the tab list, or click BACK | The screen closes |
| Escape in the pause settings, from any tab or row | The pause closes (it is the game's SELECT); Backspace or Left Shift steps back one level |

## Keys tab: changing a key

| Do | Should happen |
|---|---|
| Click a key cell (or Return on it) | "Press a key" shows in the hint line |
| Press a key | The cell has that key; a key another control had goes to this cell's old key |
| Click while a cell waits | The cell takes the left mouse button |
| Escape while a cell waits | Nothing changes |
| Del on a cell | The cell is empty |
| "Reset the keyboard controls" | Every key is as it was |

## Play

| Key or button | Should happen |
|---|---|
| W A S D | Move forward, left, back, right |
| Left Shift with W | Run |
| Left Ctrl | Walk (toggle) |
| E or Return | Action, pick up |
| Right mouse (hold) | Ready the weapon; the mouse then aims |
| Left mouse | Attack, fire |
| Q (hold) | Ready forward |
| R | Reload |
| Space | Ad-lib |
| F (hold) with 1 to 4 | Call a partner by name |
| 1 2 3 4 | Appeals: Go!, This way!, Help me!, Thanks or sorry |
| M | Map. M, Space or Escape closes it |
| Tab | Status screen. Tab closes it |
| Escape | Pause settings; Escape again closes them, and W walks again |
| Mouse wheel | Zooms the camera (Modern view only; named on the Camera tab) |

## Status screen (Tab)

| Do | Should happen |
|---|---|
| Point at an item | Its cell is marked, its name shows below |
| Click an item | Its actions open (Use, Combine, Give ...) |
| Point at one item, click another at once | The item you clicked opens its actions |
| Click an action | It runs |
| Click Combine, then point at the cells | The red cursor follows the pointer cell by cell |
| Click a cell | Combine with that cell's item (nothing if it is empty) |
| Click an empty place, or Escape | One step back |
| Click SPECIAL or FILE, or the wheel | The tab changes |
| Click a file in FILE | The file opens; Left and Right (or the wheel) turn its pages |
| Right click | Nothing |

## Map (M) and Network Play

| Do | Should happen |
|---|---|
| Wheel on the map | Zoom |
| Hold the left button and move | The map follows the pointer |
| Click Cancel, or Escape | The map closes |
| Network Play: click a server, a room, a button | The click acts on what is under the pointer; Escape goes back |

## Not reachable without more than a keyboard

These need a live game server or a finished scenario, so they are checked with the local lobby (`build/lobby_server_main`) or not at all.
See the audit's report for what was seen.
