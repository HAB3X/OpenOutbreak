# Keyboard and mouse audit (2026-12-09, branch `input-audit`)

The earlier audit ([mouse-audit.md](mouse-audit.md)) covered the game's own menus. This one adds the native screens (settings, the
difficulty's Custom page, the online pages), play, and the default keys. A by-hand list is in [../input-checklist.md](../input-checklist.md).

## The tools

| Tool | What it checks |
|---|---|
| `tools/input_audit.py GAME SECTION...` | Drives a game headless through the --control pipe and reads back where the cursor went. Sections: `title-screens`, `selects`, `difficulty`, `title-settings` (and `title-settings-short`), `pause-settings`, `pause-quit`, `pause`, `status`, `play`, `pictures` (the module's docstring says what each checks). Writes `audit.md` and `audit.json` (screen, check, ok / FAIL / blocked / n/a, what was seen) and pictures. Exit 1 on any FAIL. |
| `tools/hud_edges_check.py PICTURE` | Reads a 21:9 picture with HUD placement Edges: the performance counter at the right edge, the run timer at the left. |
| `tools/mouse_audit.py` | The session the audit uses: the pointer's finders log each menu's places (`BH_POINTER_LOG`); the native screens (src/native_settings.cpp) log theirs the same way (`region` lines and a `native:` line for the cursor). |
| `tools/controls_check.py` | Starts each game for a moment with `BH_DUMP_SETTINGS` and reads the Controls tab: no key does two things in one mode; the mouse wheel is named on the Camera tab. A ctest. |
| `tools/ui_text_check.py` | Draws every row of every tab (title options, pause, Custom page; with the Cheats tab on) with `ui_preview check` and fails on any label or description that is cut, and on any slider with no number. A ctest. |

How a check works: point at the middle of every place the screen lists, and at its four corners (just inside), and read the cursor back;
point at one place and click another with no pause (a flick); press the keys; click the wheel's and the right button's places. A screen
that has no log of its places is checked by pictures only, and the table says so.

## Re-run when these merge

- `online5` (the Host/Join popup, the online pages in src/native_online.cpp, the lobby code): run `input_audit.py` after adding a section
  for each new page (the Online screens are not logged yet: tests/native_online_test.cpp and native_online_audit_test.cpp drive them headless
  with mouse, keys and pad, and must pass; add `region` and `native:` lines the way src/native_settings.cpp's `LogScreen` does).
- `file3-build` (File 3's UI): every new screen needs its places logged and a section; run `controls_check.py` and `ui_text_check.py`
  (they take the games' own settings dumps, so new tabs and rows are covered at once).
- Any change to a Controls row, a key default, or a label: `controls_check.py` and `ui_text_check.py` (both are in ctest).

## Reading the audit's logs

A native screen logs its places (`pointer: native ... (N regions)` and a `region` line each) when they change, its cursor (`native: page ...`) when it
moves, and `native: closed` when it closes; the audit tool's `Session.screen()` takes the last of the pointer's menu names and that closing line.
A screen opened a second time with the same places is logged again (its logs are cleared when it closes).
