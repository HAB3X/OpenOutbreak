# Where the game shows a PS2 button

In English every one of them is the key or button that does it now. `platform/prompt.c` decides which and how it is written; docs/ENGLISH.md says how
a table or a picture asks for one. It follows changed controls, the screen that is up, the device used last, and the swap of the two controller
buttons in menus. The player picks the look: `prompts = brackets`, `keys` or `round`.

File 1, from the game's C. **Picture**: the button is part of a texture. **Text**: a letter such as ○ in a line of text.

`port/menus/back_label.c` writes one that the disc does not have, "[Esc] Back" on SINGLE PLAY, PARTNER MODE and DIFFICULTY.

## What each sign stands for

With the first controls. `prompt_find` gives these, and follows the player's changes.

| Sign on the disc | In menus | In play |
|---|---|---|
| ○ | Enter; A | act: E; B. Attack: Left mouse button; B |
| × | Escape; B | run: Left Shift; A |
| △ | Tab; Y | map: M; Y |
| □ | offer an item: F; X | ad-lib: Space; X |
| L1, R1 | Q, E; shoulders | reload: R; ready the weapon: Right mouse button; shoulders |
| SELECT | put back: R; Back | on the disc the pause menu, now the inventory: Tab; Back |
| START | Enter; Start or A | on the disc the inventory, now the pause menu: Escape; Start |
| Left stick, right stick on the map | | W A S D; Wheel |

CONTROLLER SETTINGS says what START and SELECT do in play. Those two texts change places with `controller_start_pauses`
(`write_start_and_select` in `port/menus/options_screens.c`); an English text must do the same.

## Menus

| Screen | Shows | Kind | Function that draws it |
|---|---|---|---|
| Title | PRESS START | picture | `draw_press_start` |
| Scenarios, characters and their lists, partners, difficulty | direction buttons, ○ choose, △ list, × back | pictures with their words in one, rows of texture 5 of `select.tex` | `draw_select_pictures`; places in `gSelectPictures`, `gCharacterPicturesAfterWheel` |
| Options: controller settings | a picture of the controller, and × and SELECT below | pictures 7 to 12, 37, 51 to 53, 55 of `gOptionsFonts` | `step_pad_settings_screen`, `gPadScreenBoxes` |
| Options: sound, brightness, screen adjust | × exit, SELECT default settings | pictures 37, 53 | `step_sound_settings_screen`, `step_brightness_screen`, `step_position_screen` |
| Options: save and load; hard disk settings | × exit | picture 37 | `step_save_data_screen`, `step_disc_source_screen` |
| Character log | × back; on its pages L1 R1 too | pictures 37, 50 | `RecordsMenu_Draw`, `RecordsPage_Draw` |
| Collection, the grid | L1 R1, ○, × | pictures 73, 70, 71 of `gCollectionFonts` | `draw_collection_catalogue_navigation`, `gGridHelpButtons` |
| Collection, movies and sounds | ○, × | pictures 70, 71 | `draw_collection_movie_group_or_clip_list`, `draw_collection_sound_browser_track_rows` |
| Memory card messages | "press any button" (no button named) | text | `draw_card_message` |
| Hard disk install | "press any button" (no button named) | text | `HddInstall_RunPage` |

The developers' own partner and difficulty screens in `title.c` name ○ × △ in text; the disc never shows them.

## In play

| Screen | Shows | Kind | Function that draws it |
|---|---|---|---|
| Map | close, next level, size | pictures, one set for each of the six controller layouts (`gMapButtonIcons`) | the map's drawing in `map_screen_draw.c` |
| Map with several floors | L1 R1, floor | pictures (`gMapFloorButtonIcons`) | the same |
| Inventory, files, results, pause, tutorials in the rooms' messages | to be looked at on the screen | | |

## Online

Texts name the buttons there: ○, ×, △, □, L1, R1, L2, R2 and START, about 30 lines in `lobby_modal_tables_f1.c`, `lobby_const_tables_f1.c`,
`settings_line_tables_f1.c` and `help_page_tables_f1.c`.
