# Trying the controls

You write a list of what a player does: keys, mouse, controller, window. The program plays it and saves pictures. No window opens and
nothing is heard, and your own keyboard and mouse are left alone. Compare what you see with [CONTROLS.md](CONTROLS.md), the player's list.

```
python3 -I tools/port.py events my-list.txt
```

The pictures go to `build/events/my-list/`. On the screen you get your list again with the time of each line, each change of screen, and
where the pictures are. It is over in a few seconds: the game runs as fast as it can.

## A list

One order a line. `#` starts a remark.

```
wait 700                  # the logos and the title take about 20 seconds
key tap Enter             # PRESS START
until main menu
mouse to 480 580          # OPTIONS
wait 2
picture pointing-at-options
click
until options
picture options
```

| Order | What happens |
|---|---|
| `wait 30` | nothing, for 30 steps of the game: one second |
| `until options` | waits until this screen is there and takes keys. The names are below |
| `still options` | stops the list if this screen is not up now |
| `key tap Down` | a key goes down and up at once, quicker than a finger |
| `key down W`, `key up W` | a key goes down and stays down; it comes up. `key down W`, `wait 30`, `key up W` holds it for a second |
| `mouse to 480 360` | the mouse moves to this place in the window: across from the left, down from the top |
| `mouse by 40 -10` | the mouse moves this much from where it is |
| `click`, `click right`, `click middle` | a click where the mouse is |
| `button down left`, `button up left` | a mouse button goes down; it comes up. With a move between them: dragging |
| `wheel up 3`, `wheel down 1` | the wheel turns this many notches |
| `window size 1600 720` | the window gets another size. It starts at 960 by 720 |
| `window left`, `window back` | the player goes to another program, and comes back |
| `controller 1 in`, `controller 1 out` | a controller is plugged in; it is pulled out. There can be four. `controller 1 in playstation` has the names of a PlayStation's buttons |
| `controller 1 down A`, `controller 1 up A` | a button: `A` `B` `X` `Y` (lower, right, left, upper), `Up` `Down` `Left` `Right`, `Left Shoulder`, `Right Shoulder`, `Start`, `Back`, `Left Stick`, `Right Stick` |
| `controller 1 stick left 0 -1` | a stick is pushed: across, then down, each from -1 to 1. `0 0` lets it go |
| `controller 1 trigger left 1` | a trigger, from 0 to 1 |
| `picture NAME` | saves what the window shows. The arrow is in it, unless it is hidden |
| `tell` | from here on the program says what the game gets from the player, each time it changes |
| `unlock` | opens what a player earns: all scenarios, difficulties and costumes, and points for the collection. Use it at the main menu |
| `drawn 108 410 120 26` | says where the thing really was drawn that has this place on the disc's screen: left, top, width, height, of the menus' 640 by 448 dots |
| `mouse on 108 410 120 26`, `mouse beside ...` | the mouse goes to the first letter of what is drawn there, or a little to the left of it |
| `value 477314&FFFF` | says what a place in the game's memory holds, here only its lowest 16 bits |
| `set 477314&FFFF=8FC` | puts a value there, to come to a moment that would take long to play to |
| `heading` | in play: says which way the character looks, in degrees |
| `settings` | says how the settings stand that the game itself keeps: brightness, music, effects, mono, vibration, the controller's layout |
| `page join` | opens one of our own pages by its name over the main menu, also one that no menu leads to yet: `join`, `host`, `rules`, `room`, `joining`, `lost` |
| `question` | in play: the game asks one of its yes/no questions, wherever you are |
| `save question 57` | while a message of the save screens is up: asks one of their questions, by its number (`CARD_MSG_` in the game's `mcjob.h`) |
| `pretend play` | treats the keys as in play, though no scenario runs; see below. `pretend off` ends it |

Several orders without a `wait` between them happen within the same thirtieth of a second. That is a good way to try haste: move and click
at once, or press two keys together.

Key names are those of CONTROLS.md. The screens for `until`: `intro`, `memory card` (any message of the save screens; or one of them: `memory card: format?`, `not formatted`, `overwrite?`, `saved`, `not saved`, `leave unsaved?`, `damaged`, `cannot be read`), `main menu`, `single play`, `scenarios`, `scenario list`,
`characters`, `character list`, `company` (our page PARTNERS), `partners` (the disc's), `difficulty`, `options`, `controller settings`, `sound settings`, `brightness`, `screen adjust`,
`save and load`, `character log`, `character log page`, `collection`, `collection picture`, `collection window`; in a scenario `scene`,
`play`, `controls`, `options question`, `exit`, `inventory`, `inventory actions`, `inventory list`, `open file`, `map`, `pause`, `pause question`, `question`, `results`.

## More options

| Option after the list's name | For |
|---|---|
| `--controls my-controls.txt` | your own keys. The file is made when it is not there; change it, and play the list again |
| `--card my-card` | a folder that takes the place of the memory card, so that you can save, end, and load |
| `--original` | the game as it was on the disc |
| `--sound-file my.wav` | keeps what would be heard |

## In a scenario

The first scenario can be played: its first room, the bar, with the inventory, the map and the pause menu. This list gets you there:

```
wait 700
key tap Enter
until main menu
wait 20
key tap Enter
until single play
wait 20
key tap Enter
until scenarios
wait 40
key tap Enter
until characters
wait 40
key tap Enter
until company            # our page PARTNERS
wait 10
key tap Enter
until difficulty
wait 30
key tap Enter
until scene
wait 300
key tap Escape            # the film
wait 400
key tap Escape            # the scene in front of the bar
until play
wait 60
tell
```

A key can also be tried without a scenario: `pretend play` at the title has the program treat the keys as in play. `tell` shows what comes of it.

The program then says what the game gets, in the names of the PS2's controller:

| It says | It is |
|---|---|
| left stick | walking: up is negative |
| cross | run |
| circle | act, pick up; attack or fire |
| R1, R2 | weapon ready; ready straight ahead |
| L1 | reload |
| square | say something |
| right stick up, down, left, right | go; this way; help me; thanks, sorry |
| L2 | call a partner by name |
| START, SELECT, triangle | inventory, pause menu, map |

While the weapon is held ready (`button down right`), `mouse by 100 0` turns the character, and the program says by how much.

`pretend` also takes `inventory`, `map`, `pause`, `menu`, `pages` (a menu with pages), `scene` and `title`.

## What to leave out

NETWORK PLAY ends the program with a message: it is not made yet. Leaving the bar may do so too: the rooms behind it have not been tried.
