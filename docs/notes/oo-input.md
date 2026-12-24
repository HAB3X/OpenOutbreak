# Keyboard and mouse (24 December 2026)

Branch `oo-input`, on top of `openoutbreak-one` (49f9a76). Everything here is built (both games and File 3) and unit-tested.
**Nothing was run in a game**: each part lists what a run still has to show. Every new row starts Off (the game as it was) and
reads Off in a Classic (PS2) scenario, because each is read with `ModSettings::Choice`. Right click still does nothing, Escape is
still the game's pause, and there is no new hotkey: every new key is a row in the Controls tab that can be rebound or cleared.

## What was already there (checked, not rebuilt)

The brief's list was checked against the code first. These parts already existed and were left as they are:

| Asked for | Where it already is |
|---|---|
| Mouse-look camera, W A S D relative to the camera | Camera tab: View = Modern, "Turn her to the camera" (src/modern_camera.cpp) |
| Crosshair, sensitivity, invert up and down for that camera | Camera tab: Crosshair (Dot, Cross, size, colour), Mouse sensitivity, Aim sensitivity, Invert up and down |
| Mouse speed and acceleration for every mouse motion | The runtime's Controls rows: Mouse speed, Mouse acceleration |
| Hold to toggle | One switch for all held controls (the runtime's Hold to toggle) |
| Hover shows an item's name and description | Pointing at an item puts the game's own cursor on it, so the game draws its name and text |
| Map: wheel zoom, drag to pan | src/pointer.cpp (`mapSticks`), checked in both games on 8 December |
| Ad-lib and the four appeals on keys that can be rebound | Controls tab: Ad-lib (Space), Appeals (1 to 4), Call a partner (F) |
| Partner commands | Comfort: Partner command keys (T, Y: Follow, Stay, Hold) |
| Prompts show the keys, and switch to a controller's by themselves | The runtime's Button prompts row (Automatic follows the device used last), with the English patch's pictures |
| Wheel scrolling in every list | Every menu finder and every native screen sets what the wheel does (the list is in docs/controls.md) |

## What is new

### 1. The audit's gaps

- **Combine acts on the item under the pointer.** The second choice ("combine with which?") counted cells by place, two to a
  row. The game counts items, and an item two cells wide takes a row of its own (the decompilation's `place_inventory_cursor`).
  The pockets are now walked one way for both cursors (`ItemBoxes` in src/menus_play.cpp), so a click after a wide item lands on
  the right one.
- **Partners' items can be pointed at.** The status screen lists up to three other players beside your own items. Each
  partner's items are now targets: pointing at one shows that character's items and puts the cursor on it, and a click opens the
  game's own "ask for this item" question. Which panel a partner is drawn in is read the game's way (the work area's list of
  players, their numbers in order).
- **Give.** The game gives an item by holding it out (Square on your own item). Dragging does it (below).
- **Hold or toggle for each held control.** Controls tab, "Hold or toggle": Run, Ready weapon, Ready forward and Call a partner
  each Hold or Toggle. The old single switch still sets them all. (The game has no crouch; Walk was already a toggle.)
- **Left, with the reason:** File 1's software keyboard (it has targets, but needs a NET file to reach), the results screen and
  the character log's scroll-bar drag (their positions are not in memory we have found; both need a run with `BH_POINTER_LOG`).

### 2. Aiming with the mouse

- **Aim at the mouse pointer** (Controls tab, Mouse). With the game's fixed cameras, while the weapon is ready she turns to
  face the place on the floor the pointer is over, or the enemy under the pointer (within 28 pixels of its chest). The mouse is
  left free instead of being captured.
- **Pointer aim mark**: Crosshair, Laser (a dotted red line from her to where she aims), Both or None. The row shows only while
  the first is On.
- **Invert mouse aim up/down** for the game's own mouse aiming (the Modern camera has its own row).
- **Raw mouse input**: On (as it has always been: the mouse's own motion, no system acceleration) or Off (the system's pointer
  speed and acceleration). It is the only new row kept in a Classic scenario: it is about the PC's mouse, not the game.
- The arithmetic (a point of the room on the picture and back) is src/world_view.cpp.

### 3. The Modern control scheme

The Controls tab's **Control scheme** row now has three choices: **Custom** (your own rows; this was called Modern before and
did nothing), **Classic (PS2)** (unchanged) and **Modern**. Modern sets View to Modern, "Turn her to the camera" to Moving,
Modern aim and Free gun elevation On and the crosshair to Dot: the mouse turns the camera and W A S D move her the way it
looks. It leaves the frame rate and lock-on as you have them. Going back to Custom gives your rows back as they were.

### 4. The inventory by mouse

**Drag items with the mouse** (Controls tab, Mouse). On the status screen:

- an item dropped on another of your items: Combine (the game's own steps are made for you: the item's list, Combine, the
  second item; an item that cannot combine just closes its list again);
- an item dropped on a partner's panel: it is held out to them (the game's Square);
- a partner's item dropped on your items: the game's question about asking for it opens.

A frame follows the pointer while dragging. With the row On, a plain click on an item acts when the button comes up, not when
it goes down. The steps are a plan that reads no game memory (src/item_drop.cpp), run against a stand-in for the game in the
tests.

### 5. The wheel and the number keys

- **Wheel changes weapon**: in play, a notch of the wheel equips the next (or previous) weapon in her pockets, through the
  game's own Equip (`Char_StartItemStep2F`, File 1 0x5C2380, File 2 0x5C6CE0), so the game makes its own checks and tells the
  other players. With it On the Modern camera no longer zooms with the wheel (its Distance row does).
- **Quick item keys**: four keys, 5 to 8 by default (1 to 4 are the appeals), equip the weapon or use the recovery item in
  pockets 1 to 4. Other items (keys, ammunition) are left to the status screen.

### 6. The map

Wheel zoom and drag pan were already there. **Hovering a room for its name is not built.** What was found for whoever builds
it: the game already names the room under the two lines through the middle of the map (`Map_DrawFloor` leaves the floor's and
that room's name in `gMapDefinition`), and each room's name is in the map file's room records (0x58 bytes each, the room number
at +1, the name at +8, stored with every byte inverted). Hover needs each room's drawn rectangle from `Map_DrawFloor`'s part
loop.

### 7. Calling partners

Four new keys, **Call partner 1 to 4**, each the PS2's L2 with the right stick one way in a single press. They have no key by
default (F with 1 to 4 already does it); they are there to be bound.

### 8. Prompts

Already there (see the first table). Nothing changed.

### 9. Double-click

One click already chooses in these menus, so a double-click used to choose twice: the row, then whatever the next screen put
under the pointer. Now the second click of a double-click (within half a second and 8 pixels) is dropped when the first click
already opened another screen. On a screen that stays up (the software keyboard, a scroll arrow) both clicks count as before.
This is in the game's menus (src/pointer.cpp) and the Online pages, the room lists included (src/native_online.cpp).

## Two fixes asked for by the lead

- **Health bars, damage numbers and the aim dot never drew.** `ReadCamera` took the game's field of view for radians and
  refused it; it is degrees. The conversion is in `WorldView::MakeCamera`, with a test.
- **Picking a Look reset brightness and gamma.** They are no longer part of a look: picking one leaves both alone, and
  changing either no longer makes the Look row read Custom. tests/look_test.cpp was changed to say so (two of its checks
  asserted the old behaviour).

## Tests (all in ctest)

| Test | What it checks |
|---|---|
| `pointer_gesture` | The double-click rule, the drag rule, and the drop plan against a stand-in item screen (combine, no Combine row, give, ask, the game refusing) |
| `pointer` | The real pointer engine with a stand-in game and mouse: click under the pointer, double-click across a screen change, click at release, drop, drag given up |
| `world_view` | The field of view in degrees, a floor point put on the picture and followed back, headings, which weapon the wheel goes to, the hold latch |
| `control_scheme` | Custom, Classic and Modern set the rows, read back, and give the player's rows back |
| `look` | Updated: a look holds five rows and no brightness or gamma |

The double-click gate and the degrees conversion were each broken on purpose once: `pointer`, `pointer_gesture` and
`world_view` failed, and passed again when restored.

## What needs a game run to see

1. Status screen with a partner in the room: pointing at the partner's items moves the cursor there and back; a click opens the
   question. File 1 and File 2 (the panel table is the same code at each game's address, but only File 2's was read line by line).
2. Drag: combine two herbs; drop an item with no Combine; drop on a partner standing near; drag a partner's item to yours. The
   frame that follows the pointer (whether the frame-end drawing shows over the status screen at all).
3. Aim at the pointer in a fixed-camera room: she turns to the pointer, the crosshair and the laser sit where expected, the
   game's own lock-on does not fight it, and the pointer still moves when it is not captured. The turn's direction depends on
   the heading's sign, which was taken from the Modern camera's code, not seen.
4. Wheel changes weapon and the quick item keys with two weapons and a herb: the equip animation plays, the herb heals.
5. Each Hold or Toggle row; Invert mouse aim; Raw mouse input Off (macOS pointer acceleration felt while aiming).
6. The Modern scheme chosen from the Controls tab: the camera changes at once and the row reads Modern.
7. Call partner keys once bound: the same lines as F with 1 to 4. The hold lengths (0.30 s for L2, 0.20 s for the stick) are a
   first guess.
8. A double-click on a scenario card, a save row and a lobby room: chosen once.
9. Health bars, damage numbers and the aim dot now showing (Comfort tab).
10. `tools/controls_check.py`, `ui_text_check.py` and `input_audit.py` sections for the status screen: the audit tool has no
    section for partners' panels or for dragging yet.

## Left

- Map: hover a room for its name (item 6, notes above).
- The results screen, the character log's scroll-bar drag, File 1's software keyboard in a run.
- Number keys 1 to 4 as quick items would need the appeals moved; left on 5 to 8 so no existing key changes.
- Quick use of an item that is neither a weapon nor a recovery item.
- A drag onto the panel beside the pockets is sent as Combine's fifth place; what that place is in each character's case
  (a bag, a case) was not checked.
