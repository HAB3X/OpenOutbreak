#!/usr/bin/env python3
"""The keyboard and mouse audit of both games' screens (docs/input-checklist.md is its by-hand twin).

    input_audit.py GAME SECTION... [--out DIR] [--scale N]

GAME is file1 or file2. Each SECTION is a screen or a group, run on one boot of the game (a section starts from the title menu, or
from play, as its name says); the results are DIR/audit.json and DIR/audit.md (one line each: screen, check, ok/FAIL/blocked, and
what was seen), and pictures in DIR/shots. Sections:
  title-screens      the title menu and the screens its rows open (single play, collection, character log, Network Play): hover, corners,
                     flick, right button, Escape back
  selects            the scenario, character and partner selects: right button, wheel, Escape back one screen
  difficulty         the difficulty box (hover, corners, keys, wheel, right button, the Custom box lit by pointer and keys, the four words kept)
                     and its Custom page (every check of `native_page`, S, Escape)
  title-settings     the OPTIONS screen from the title: every tab (hover, corners, flick, right button, wheel, scroll bar, drag, actions),
                     the keys, rebinding a key by click and by Return, Del and Square, BACK and Escape
  title-settings-short  the same for the Audio and Default tabs only, and the keys, rebinding and ways out
  pause-settings     the pause settings in play (the Camera tab's page) and the quit question (No, Escape)
  map                the map: right button, wheel zoom and drag (pictures change), Cancel, Escape
  pause-quit         the quit question answered Yes: the scenario is left
  pause              Escape in play opens the pause on its first tab
  status             the status screen: items, the partners' inventories, actions, Combine's second choice, tabs
  play               WASD, run, the map, Tab, Escape (pause); the mouse's buttons (pictures)
  pictures           the pictures the menu fixes are shown with (run with --scale 4)

A check says ok only for what it read back from the game: the pointer's finders and the native screens log their places and their
cursor (BH_POINTER_LOG, which tools/mouse_audit.py's Session sets), and a check points at a place and reads where the cursor went.
Run it again on a branch that changes a screen: a FAIL names the screen, the check and the place."""
import argparse
import json
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mouse_audit import Session, WIDTH, HEIGHT  # noqa: E402

# The native screens' parts the pointer sets the cursor with (src/native_settings.cpp's Part)
HOVER_PARTS = ("row", "arrow", "value", "bar", "cell")


class Audit:
    """The checks of one run: each screen's items as ok, FAIL, blocked or n/a, with what was seen"""

    def __init__(self, game, out):
        self.game, self.out = game, Path(out)
        self.results = []

    def note(self, screen, check, ok, detail=""):
        status = {True: "ok", False: "FAIL", None: "n/a"}.get(ok, ok)
        self.results.append({"game": self.game, "screen": screen, "check": check, "status": status, "detail": detail})
        print(f"{status:7} {screen} / {check} {detail}", flush=True)

    def failures(self):
        return [r for r in self.results if r["status"] == "FAIL"]

    def write(self):
        (self.out / "audit.json").write_text(json.dumps(self.results, indent=1))
        lines = [f"| {r['screen']} | {r['check']} | {r['status']} | {r['detail']} |" for r in self.results]
        (self.out / "audit.md").write_text("| screen | check | result | seen |\n|---|---|---|---|\n" + "\n".join(lines) + "\n")


def centre(r):
    return (r[0] + r[2]) / 2, (r[1] + r[3]) / 2


def topmost(regions, x, y):
    """The region the native screen's own hit test finds at (x, y): the last of the list containing it"""
    for r in reversed(regions):
        if r[0] <= x < r[2] and r[1] <= y < r[3]:
            return r
    return None


def settle(s, seconds=0.5):
    time.sleep(seconds)
    return s.focus()


def on_native(s):
    return s.screen().startswith("native ")


def native_screen(s, A, name, only=None):
    """The checks of the native settings screen (the title's OPTIONS, the pause's settings) once it is up on its tab list: for
    each tab, a click on it and then its page's checks (`native_page`); then the keys, once, and the Controls tab's rebinding"""
    tabs = sorted(r for r in s.regions() if r[4] == "tab")
    A.note(name, "tabs found", len(tabs) > 0, f"{len(tabs)} tabs")
    for tab in tabs:
        page = tab[5]
        if only is not None and page not in only:
            continue
        s.click(*centre(tab))
        f = settle(s)
        title = f"{name} / tab {page}"
        A.note(title, "click on the tab", f is not None and f["page"] == page and f["on_tabs"], f"cursor {f}")
        s.snap(f"{name.replace(' ', '_')}_{page}")
        native_page(s, A, title)
    return tabs


def scroll_windows(s, limit=14):
    """Yields once for each window of rows the page's list shows, from the top down (PageDown between them)"""
    s.key("Home", 0.2, wait=0.4)
    last = -1
    for _ in range(limit):
        f = s.focus()
        yield f["scroll"]
        if f["scroll"] == last or not any(r[4] == "track" for r in s.regions()):
            return
        last = f["scroll"]
        s.key("PageDown", 0.2, wait=0.5)
    s.key("Home", 0.2, wait=0.4)


def native_page(s, A, title):
    """One page: hover over the middle of every place and the corners of each (the topmost place at a corner decides), a flick
    (point at one row, click another at once), the right button, the wheel, the scroll bar and a slider"""
    wrong_hover, wrong_corner, places = [], [], 0
    for _ in scroll_windows(s):
        regions = s.regions()
        rows = [r for r in regions if r[4] in HOVER_PARTS]
        places += len(rows)
        for r in rows:
            s.at(*centre(r))
            f = settle(s, 0.2)
            if f is None or f.get("row") != r[5] or f.get("on_tabs") or (r[4] == "cell" and f["col"] != r[6]):
                wrong_hover.append((r[4], r[5], r[6], f and (f["row"], f["col"], f["on_tabs"])))
            if r[4] not in ("row", "cell"):
                continue  # (an arrow's or a value's corners are inside its row's: the row's own four cover them)
            for x, y in ((r[0] + 1.5, r[1] + 1.5), (r[2] - 1.5, r[1] + 1.5), (r[0] + 1.5, r[3] - 1.5), (r[2] - 1.5, r[3] - 1.5)):
                top = topmost(regions, x, y)
                if top is None or top[4] not in HOVER_PARTS:
                    continue
                s.at(x, y)
                f = settle(s, 0.15)
                if f is None or f["row"] != top[5] or (top[4] == "cell" and f["col"] != top[6]):
                    wrong_corner.append(((x, y), top[4], top[5], f and (f["row"], f["col"])))
    A.note(title, "hover", not wrong_hover, f"{places} places" + (f"; wrong {wrong_hover[:4]}" if wrong_hover else ""))
    A.note(title, "corners", not wrong_corner, f"{len(wrong_corner)} wrong {wrong_corner[:3]}" if wrong_corner else f"{places * 4} points")
    s.key("Home", 0.2, wait=0.4)
    plain = [r for r in rows_of(s) if r[7] == 1]
    if len(plain) >= 2:
        a, b = plain[0], plain[-1]
        s.flick(centre(a), centre(b))
        f = settle(s)
        A.note(title, "flick", f is not None and f["row"] == b[5], f"pointed row {a[5]}, clicked row {b[5]}, cursor row {f and f['row']}")
    else:
        A.note(title, "flick", None, "fewer than two rows with a value")
    rows = rows_of(s)
    if rows:
        r = rows[0]
        s.at(*centre(r))
        before = settle(s, 0.2)
        s.right_click(*centre(r))
        after = settle(s)
        A.note(title, "right click does nothing", before == after and on_native(s), f"{before} -> {after}")
    native_wheel(s, A, title)
    native_drag(s, A, title)
    native_actions(s, A, title)


def native_actions(s, A, title):
    """The rows that do something (Back up now, Import, Reset ...): a click on one and Return on another run them, the screen stays up and
    answers afterwards (a fresh settings folder and card: nothing of value to lose)"""
    s.key("Home", 0.2, wait=0.4)
    actions = [r for r in rows_of(s) if r[7] == 2]
    if not actions:
        return
    for how, r in zip(("click", "Return"), (actions[0], actions[-1])):
        s.at(*centre(r))
        before = settle(s, 0.3)
        if how == "click":
            s.click(*centre(r))
        else:
            s.key("Return", 0.2, wait=0.8)
        time.sleep(1.0)
        after = s.focus()
        up = on_native(s) or s.screen() == "no menu"
        A.note(title, f"{how} on the action '{before['label']}'", up and after is not None, f"value '{before['value']}' -> '{after and after['value']}', screen '{s.screen()}'")
        if not on_native(s):
            return


def rows_of(s, kind=None, part="row"):
    return [r for r in s.regions() if r[4] == part and (kind is None or r[7] == kind)]


def native_wheel(s, A, title):
    """The wheel over the tab list turns the tab, over the rows scrolls them by three"""
    regions = s.regions()
    tabs = [r for r in regions if r[4] == "tab"]
    f0 = s.focus()
    if tabs and tabs[0][2] <= 214:  # (the tab list on the left, not the tabs across the top)
        s.at(*centre(tabs[0]))
        s.wheel(-1)
        f1 = settle(s)
        s.wheel(1)
        f2 = settle(s)
        A.note(title, "wheel over the tabs", f1["page"] == (f0["page"] + 1) % len(tabs) and f2["page"] == f0["page"],
               f"page {f0['page']} -> {f1['page']} -> {f2['page']}")
    rows = rows_of(s)
    track = [r for r in regions if r[4] == "track"]
    if rows and track:
        s.at(*centre(rows[len(rows) // 2]))
        s.wheel(-1)
        f1 = settle(s)
        s.wheel(1)
        f2 = settle(s)
        # (three rows a turn, or what is left of a list that has fewer than three more)
        A.note(title, "wheel over the rows", f0["scroll"] < f1["scroll"] <= f0["scroll"] + 3 and f2["scroll"] == f0["scroll"],
               f"scroll {f0['scroll']} -> {f1['scroll']} -> {f2['scroll']}")
        # a click on the scroll bar's track goes there
        t = track[0]
        s.click(centre(t)[0], t[3] - 4)
        f3 = settle(s)
        A.note(title, "click on the scroll bar", f3["scroll"] > f2["scroll"], f"scroll {f3['scroll']}")
        s.click(centre(t)[0], t[1] + 2)
        f4 = settle(s)
        A.note(title, "click on the scroll bar's top", f4["scroll"] == 0, f"scroll {f4['scroll']}")
        # dragging along the bar
        x = centre(t)[0]
        s.drag(x, t[1] + 2, x, t[3] - 2)
        f5 = settle(s)
        s.drag(x, t[3] - 2, x, t[1] + 2)
        f6 = settle(s)
        A.note(title, "drag on the scroll bar", f5["scroll"] > 0 and f6["scroll"] == 0, f"scroll {f5['scroll']} -> {f6['scroll']}")
    elif rows:
        A.note(title, "wheel over the rows", None, "the page fits: no scrolling")


def native_drag(s, A, title):
    bars = [r for r in s.regions() if r[4] == "bar"]
    if not bars:
        A.note(title, "drag on a slider", None, "no slider on the page")
        return
    b = bars[0]
    y = centre(b)[1]
    s.at(b[0] + 3, y)
    start = settle(s, 0.3)["value"]
    s.drag(b[0] + 3, y, b[2] - 3, y)
    high = settle(s)["value"]
    s.drag(b[2] - 3, y, b[0] + 3, y)
    low = settle(s)["value"]
    A.note(title, "drag on a slider", high != low and not s.focus()["capture"], f"value {start} -> {high} -> {low}")


def native_keys(s, A, title, tabs):
    """The keys on the tab list and in the rows: Down and Up, S and W as the same, Tab, Return into the rows, Left and Right on a
    value, PageDown and Home, then Escape back to the tabs"""
    f = s.focus()
    if not f["on_tabs"]:
        A.note(title, "keys: start on the tab list", False, f"{f}")
        return
    page = f["page"]
    s.key("Down", 0.2, wait=0.5)
    f1 = s.focus()
    s.key("S", 0.2, wait=0.5)
    f2 = s.focus()
    s.key("W", 0.2, wait=0.5)
    f3 = s.focus()
    s.key("Up", 0.2, wait=0.5)
    f4 = s.focus()
    n = len(tabs)
    A.note(title, "keys on the tab list (Down, S, W, Up)", [x["page"] for x in (f1, f2, f3, f4)] == [(page + 1) % n, (page + 2) % n, (page + 1) % n, page],
           f"pages {[x['page'] for x in (f1, f2, f3, f4)]} from {page}")
    s.key("Tab", 0.2, wait=0.5)
    f5 = s.focus()
    A.note(title, "key Tab turns the tab", f5["page"] == (page + 1) % n, f"page {f5['page']}")
    s.key("Q", 0.2, wait=0.5)
    s.key("Return", 0.2, wait=0.6)
    f6 = s.focus()
    A.note(title, "Return enters the rows", not f6["on_tabs"], f"{f6}")
    first = f6["row"]
    s.key("Down", 0.2, wait=0.5)
    f7 = s.focus()
    s.key("Up", 0.2, wait=0.5)
    f8 = s.focus()
    A.note(title, "keys in the rows (Down, Up)", f7["row"] > first and f8["row"] == first, f"row {first} -> {f7['row']} -> {f8['row']}")
    s.key("PageDown", 0.2, wait=0.5)
    f9 = s.focus()
    s.key("Home", 0.2, wait=0.5)
    f10 = s.focus()
    A.note(title, "keys PageDown and Home scroll", f9["scroll"] > 0 and f10["scroll"] == 0, f"scroll {f9['scroll']} -> {f10['scroll']}")
    s.key("Escape", 0.2, wait=0.6)
    f11 = s.focus()
    A.note(title, "Escape from the rows goes to the tab list", f11["on_tabs"] and on_native(s), f"{f11}")


def row_text(s, label):
    """The value text of the row named LABEL on the page up, read by pointing at it (None when it isn't shown)"""
    for _ in scroll_windows(s):
        for r in rows_of(s):
            s.at(*centre(r))
            f = settle(s, 0.25)
            if f and f["label"] == label:
                return f["value"]
    return None


def find_cell(s, label):
    """The first key cell of the row named LABEL, with its window of the list left showing (None when the page has no such row)"""
    for _ in scroll_windows(s):
        for r in (r for r in s.regions() if r[4] == "cell" and r[6] == 0):
            s.at(*centre(r))
            if settle(s, 0.25)["label"] == label:
                return r
    return None


def native_rebind(s, A, title):
    """The Controls tab: a cell takes the key pressed after Return or a click, Escape leaves it alone, a click while a cell waits
    binds the left mouse button, a key taken from another control swaps with it, Delete clears a cell, and the reset row puts
    every key back. Run with the Controls page up, its first rows shown ("Move forward" ... "Reload")"""
    reload = find_cell(s, "Reload")
    if reload is None:
        A.note(title, "rebind", "blocked", "the Reload row is not on the page shown")
        return
    original = settle(s)["value"]
    # a click on the cell, a key: the cell has the key; Escape cancels
    s.click(*centre(reload))
    f = settle(s)
    A.note(title, "click on a cell waits for a key", f["capture"], f"capture {f['capture']}")
    s.key("Escape", 0.2, wait=0.8)
    f = settle(s)
    A.note(title, "Escape cancels the wait", not f["capture"] and f["value"] == original and on_native(s), f"{f['value']}")
    s.click(*centre(reload))
    s.key("J", 0.2, wait=0.8)
    f = settle(s)
    A.note(title, "a key binds (mouse start)", not f["capture"] and f["value"].startswith("J"), f"value '{f['value']}'")
    # the same on the keyboard: Return on the cell
    s.key("Return", 0.2, wait=0.8)
    f = settle(s)
    s.key("U", 0.2, wait=0.8)
    f = settle(s)
    A.note(title, "a key binds (Return start)", not f["capture"] and f["value"].startswith("U"), f"value '{f['value']}'")
    # a taken key swaps: W is Move forward's
    s.key("Return", 0.2, wait=0.8)
    s.key("W", 0.2, wait=0.8)
    f = settle(s)
    forward = row_text(s, "Move forward")
    reload = find_cell(s, "Reload")
    A.note(title, "a taken key swaps with its control", f["value"].startswith("W") and forward is not None and forward.startswith("U"),
           f"Reload '{f['value']}', Move forward '{forward}'")
    # the left mouse button
    s.at(*centre(reload))
    s.click(*centre(reload))
    s.click(*centre(reload))
    f = settle(s)
    A.note(title, "a click while a cell waits binds Mouse Left", f["value"].startswith("Mouse Left") and not f["capture"], f"value '{f['value']}'")
    # Delete clears the cell
    s.key("Delete", 0.2, wait=0.8)
    f = settle(s)
    A.note(title, "Delete clears a cell", not f["value"].startswith("Mouse Left"), f"value '{f['value']}'")
    # the pad's Square does the same (a controller has no Delete): the keyboard's F is the Square button in the menus
    s.key("Return", 0.2, wait=0.8)
    s.key("K", 0.2, wait=0.8)
    bound = settle(s)["value"]
    s.key("F", 0.3, wait=1.0)
    f = settle(s)
    A.note(title, "Square (F) clears a cell", bound.startswith("K") and not f["value"].startswith("K"), f"value '{bound}' -> '{f['value']}'")


def open_title_options(s):
    s.to_title()
    s.click(*centre(s.targets()[4][:4]))  # OPTIONS, the title menu's fifth row
    s.wait_screen("native title settings", 30)
    time.sleep(1.0)


def section_title_settings(s, A, only=None):
    """The OPTIONS screen from the title. `only`: the numbers of the tabs whose pages are checked (None: every tab); the keys, the rebinding
    and the ways out are always checked"""
    open_title_options(s)
    tabs = native_screen(s, A, "title settings", only)
    s.click(*centre(tabs[0]))  # (the Controls tab: the one long page, for the scrolling keys)
    settle(s)
    native_keys(s, A, "title settings", tabs)
    s.click(*centre(tabs[0]))
    settle(s)
    native_rebind(s, A, "title settings / controls")
    # the BACK button leaves
    back = next(r for r in s.regions() if r[4] == "back")
    s.click(*centre(back))
    time.sleep(1.5)
    A.note("title settings", "click on BACK leaves", not on_native(s), s.screen())
    # Escape from the tab list leaves too
    s.wait_screen("title menu", 60)
    time.sleep(1.0)
    s.click(*centre(s.targets()[4][:4]))
    s.wait_screen("native title settings", 60)
    time.sleep(1.0)
    s.key("Escape", 0.2, wait=1.5)
    A.note("title settings", "Escape from the tab list leaves", not on_native(s), s.screen())


def advance(s, wanted, key="Return", tries=14, wait=3.0):
    """Presses `key` (the menus' confirm) until the pointer's finders name the screen `wanted`; returns the screens passed"""
    passed, pressed, start = [], 0, time.time()
    while pressed < tries and time.time() - start < 240:
        now = s.screen()
        if now == wanted:
            return passed
        if now == "no menu":
            time.sleep(1.0)  # (between two screens: nothing to confirm yet)
            continue
        if not passed or passed[-1] != now:
            passed.append(now)
        s.key(key, 0.2, wait=wait)
        pressed += 1
    raise RuntimeError(f"no '{wanted}' after {pressed} presses; passed {passed}, now '{s.screen()}'")


def difficulty_cursor(s):
    """The difficulty row the game's cursor is on (0 Easy), read from the memory the finder's first row points at"""
    t = s.targets()[0]
    return (s.peek(t[4] & ~3)[0] >> (8 * (t[4] & 3))) & 0xFF


def labels_shown(s, name):
    """Takes a picture and counts the near-white pixels (a word's letters) inside each of the difficulty box's rows: a row with a word has
    plenty, an empty box none. Returns the counts, one for each row the pointer's finder lists"""
    import numpy as np
    from PIL import Image
    picture = np.asarray(Image.open(s.snap(name)).convert("RGB")).astype(int)
    fx, fy = picture.shape[1] / WIDTH, picture.shape[0] / HEIGHT
    counts = []
    for t in s.targets():
        crop = picture[int(t[1] * fy) + 4: int(t[3] * fy) - 4, int(t[0] * fx) + 8: int(t[2] * fx) - 8]
        counts.append(int(((crop > 200).all(axis=2)).sum()))
    return counts


def to_difficulty(s):
    s.to_title()
    return to_difficulty_from_title(s)


def to_difficulty_from_title(s):
    s.click(*centre(s.targets()[0][:4]))  # SINGLE PLAY, the title menu's first row
    passed = advance(s, "scenario select")
    if s.game == "file2":
        # (File 2's first scenario starts without the difficulty box; the second card, Wild Things, has it)
        s.key("Right", 0.3, wait=3.0)
    return passed + advance(s, "difficulty")


def section_difficulty(s, A):
    passed = to_difficulty(s)
    title = "difficulty"
    A.note(title, "reached by Return", s.screen() == "difficulty", f"through {passed}")
    time.sleep(1.0)
    s.snap("difficulty")
    wrong = s.hover_all()
    A.note(title, "hover (the four rows)", not wrong, f"{len(s.targets())} rows" + (f"; wrong {wrong}" if wrong else ""))
    wrong = s.edges()
    A.note(title, "corners", not wrong, f"{len(wrong)} wrong {wrong[:3]}" if wrong else "")
    rows = s.targets()
    # --- the keys: down to Very Hard, one more to Custom, up again
    s.at(*centre(rows[1]))
    base = difficulty_cursor(s)
    for _ in range(len(rows) - 1 - 1):  # (Normal, the row hovered, down to the last row)
        s.key("Down", 0.2, wait=0.6)
    on_last = difficulty_cursor(s)
    s.key("Down", 0.4, wait=1.0)
    custom_on = s.custom_box()
    A.note(title, "keys: Down reaches Custom", on_last == len(rows) - 1 and custom_on and custom_on[0], f"cursor {base} -> {on_last}, Custom {custom_on}")
    shown = labels_shown(s, "difficulty_custom_by_keys")
    A.note(title, "the four boxes keep their words while Custom is marked", all(n > 60 for n in shown), f"white pixels in each box {shown}")
    s.key("Up", 0.4, wait=1.0)
    A.note(title, "keys: Up leaves Custom", not s.custom_box()[0] and difficulty_cursor(s) == len(rows) - 1, f"{s.custom_box()} cursor {difficulty_cursor(s)}")
    s.key("W", 0.2, wait=1.8)  # (the menus take a press 7 game frames after a move, and the game may run slower than the clock)
    s.key("S", 0.2, wait=1.8)
    A.note(title, "keys: W and S as Up and Down", difficulty_cursor(s) == len(rows) - 1, f"cursor {difficulty_cursor(s)}")
    # --- the keys on Custom: Down to it, Return opens its page, Escape comes back to the box with Custom still marked
    s.key("Down", 0.3, wait=1.8)
    s.key("Return", 0.3, wait=2.0)
    A.note(title, "keys: Return on Custom opens its page", s.screen() == "native custom settings", s.screen())
    f = s.focus()
    A.note(title, "keys: the page's first row is marked as it opens", f is not None and not f.get("on_tabs", True) and f["row"] == 1, f"{f}")
    s.key("Escape", 0.3, wait=2.0)
    A.note(title, "keys: Escape comes back to the box", s.screen() == "difficulty" and s.custom_box()[0], f"'{s.screen()}', {s.custom_box()}")
    # --- the mouse on Custom: hover lights it, a click opens its page
    box = s.custom_box()[1]
    s.at(*centre(box))
    time.sleep(0.4)
    A.note(title, "hover on Custom lights it", s.custom_box()[0], f"{s.custom_box()}")
    s.at(*centre(rows[1]))
    time.sleep(0.5)
    A.note(title, "hover from Custom to a row moves the cursor", not s.custom_box()[0] and difficulty_cursor(s) == 1, f"{s.custom_box()} cursor {difficulty_cursor(s)}")
    s.wheel(-1)
    time.sleep(0.5)
    down = difficulty_cursor(s)
    s.wheel(1)
    time.sleep(0.5)
    A.note(title, "wheel steps the cursor", down == 2 and difficulty_cursor(s) == 1, f"cursor {down} -> {difficulty_cursor(s)}")
    s.right_click(*centre(rows[3]))
    time.sleep(0.8)
    A.note(title, "right click does nothing", s.screen() == "difficulty", f"screen '{s.screen()}', cursor {difficulty_cursor(s)}")
    s.click(*centre(box))
    time.sleep(1.5)
    A.note(title, "click on Custom opens its page", s.screen() == "native custom settings", s.screen())
    s.snap("difficulty_custom_page")
    custom_page(s, A)


def custom_page(s, A):
    """The Custom page up over the difficulty box: its rows, then BACK (to the box) and its keys"""
    title = "custom page"
    native_page(s, A, title)
    # S is the menus' Down (WASD): it moves down and never starts the scenario
    s.at(*centre(rows_of(s)[0]))
    before = settle(s)
    s.key("S", 0.2, wait=0.8)
    after = settle(s)
    A.note(title, "key S moves down and does not start", s.screen() == "native custom settings" and after["row"] > before["row"],
           f"row {before['row']} -> {after['row']}, screen '{s.screen()}'")
    s.key("Escape", 0.2, wait=1.5)
    A.note(title, "Escape goes back to the difficulty box", s.screen() == "difficulty", s.screen())
    box = s.custom_box()[1]
    s.click(*centre(box))
    time.sleep(2.0)
    back = next((r for r in s.regions() if r[4] == "back"), None)
    s.click(*centre(back))
    time.sleep(2.0)
    A.note(title, "click on BACK goes back to the difficulty box", s.screen() == "difficulty", s.screen())
    s.click(*centre(box))
    time.sleep(2.0)
    start = next((r for r in s.regions() if r[4] == "start"), None)
    A.note(title, "the page has a START place", start is not None, f"{start}")
    if start is not None:
        s.click(*centre(start))
        time.sleep(12)
        A.note(title, "click on START starts the scenario with the Custom numbers", s.screen() not in ("difficulty", "native custom settings"), s.screen())


# The action state of the status screen's ITEM tab (src/menus_play.cpp's Layout::actions) and the status task's state bytes
ACTIONS = {"file1": 0x389740, "file2": 0x38AE30}
WORK = {"file1": 0x23BFBC, "file2": 0x24B22C}  # the word holding the status screen's work area (src/menus_play.cpp)


def byte_at(s, address):
    return (s.peek(address & ~3)[0] >> (8 * (address & 3))) & 0xFF


def to_play(s):
    import ai_scenario as ai
    (ai.to_zoo if s.game == "file2" else ai.to_bar)(s)


def section_status(s, A):
    """The status screen over play: ITEM's cells, an item's actions, Combine's second choice, the tabs, Escape and the right button"""
    to_play(s)
    base = ACTIONS[s.game]
    # (File 1's Kevin starts with an empty pack: an ammunition item is put in his first slot, so there is something to click)
    import ai_abilities as abilities
    game = abilities.Game(s.game, s)
    if game.pack(0)[0] == 0:
        ammunition = next(i for i in range(1, 90) if game.item_class_flags(i) & 0x400)
        game.poke(game.record(0) + game.L["pack"], ammunition, 1)
    s.key("Tab", 0.3, wait=1.5)
    title = "status screen"
    A.note(title, "Tab opens it", s.screen() == "status screen", s.screen())
    s.snap("status")
    wrong = s.hover_all()
    A.note(title, "hover (items, tabs)", not wrong, f"{len(s.targets())} places" + (f"; wrong {wrong}" if wrong else ""))
    wrong = s.edges()
    A.note(title, "corners", not wrong, f"{len(wrong)} wrong {wrong[:3]}" if wrong else "")
    cells = [t for t in s.targets() if t[4] == base]
    # the partners' inventories are drawn for looking at: a click on one (the two columns left of the player's) opens nothing
    for name, x in (("first partner", 130), ("second partner", 235)):
        s.click(x, 130)
        time.sleep(0.6)
        A.note(title, f"click on the {name}'s inventory does nothing", s.screen() == "status screen" and byte_at(s, base + 4) == 0,
               f"screen '{s.screen()}', step {byte_at(s, base + 4)}")
    # flick: point at the weapon's panel, click the first item at once: the click opens the actions of the item it is on
    if cells:
        weapon = next((t for t in s.targets() if t[4] != base and t[4] != 0), None)
        if weapon:
            s.flick(centre(weapon), centre(cells[0]))
            time.sleep(0.8)
            A.note(title, "flick onto an item opens its actions", s.screen() == "item's actions" and byte_at(s, base) == cells[0][5],
                   f"screen '{s.screen()}', item {byte_at(s, base)}")
        else:
            s.click(*centre(cells[0]))
            time.sleep(0.8)
    A.note("item's actions", "reached", s.screen() == "item's actions", s.screen())
    rows = s.targets()
    s.snap("actions")
    wrong = s.hover_all()
    A.note("item's actions", "hover", not wrong, f"{len(rows)} rows" + (f"; wrong {wrong}" if wrong else ""))
    s.right_click(*centre(rows[0]))
    time.sleep(0.6)
    A.note("item's actions", "right click does nothing", s.screen() == "item's actions", s.screen())
    s.at(*centre(rows[0]))
    s.click(*centre(rows[0]))  # Combine
    time.sleep(1.0)
    step = byte_at(s, base + 4)
    A.note("combine's second choice", "Combine asks for a cell", step == 2, f"step {step}, screen '{s.screen()}'")
    s.snap("combine")
    targets = s.targets()
    A.note("combine's second choice", "the pointer's finder lists the cells", len(targets) >= 4, f"{len(targets)} places")
    cursor = lambda: byte_at(s, base + 2)
    wrong = []
    for t in targets:
        s.at(*centre(t))
        if cursor() != t[5]:
            wrong.append((t[:4], t[5], cursor()))
    A.note("combine's second choice", "hover puts the cursor under the pointer", not wrong, f"{len(targets)} cells" + (f"; wrong {wrong}" if wrong else ""))
    # flick: point at cell 0 and click cell 3 at once: the game gets cell 3 (its cursor byte is read as the click's press is taken)
    c0 = next(t for t in targets if t[5] == 0)
    c3 = next(t for t in targets if t[5] == 3)
    s.flick(centre(c0), centre(c3))
    A.note("combine's second choice", "flick: the click acts on the cell under it", cursor() == 3, f"cursor {cursor()}")
    s.snap("combine_after_click")
    # (the click on an empty cell ended Combine: the grid has the cursor again)
    # the partners' inventories: do the keys take the cursor to them (which character's items the grid shows is the work area's byte 5)
    work = s.peek(WORK[s.game])[0] & 0x1FFFFFFF
    shown = lambda: byte_at(s, work + 5)
    mine = shown()
    seen = []
    for key in ("Left", "Left", "Right", "Right"):
        s.key(key, 0.2, wait=0.8)
        seen.append((key, shown(), s.screen()))
    A.note(title, "keys Left and Right and the character whose items the grid shows", "n/a", f"mine {mine}, then {seen}")
    s.key("Return", 0.3, wait=1.5)
    A.note("item's actions", "Return on the item opens its actions", s.screen() == "item's actions", s.screen())
    s.key("Escape", 0.3, wait=1.5)
    A.note("item's actions", "Escape leaves the actions for the grid", s.screen() == "status screen", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    A.note(title, "Escape on the grid closes the status screen", s.screen() != "status screen", s.screen())
    # the tabs
    s.key("Tab", 0.3, wait=2.0)
    for t in s.targets():
        if t[4] == 0:
            s.click(*centre(t))
            time.sleep(1.5)
            A.note(title, f"click on a tab ({'next' if t[6] == 0x800 else 'previous'})", s.screen() == "status screen", f"screen '{s.screen()}'")
            break
    s.key("Tab", 0.3, wait=2.0)
    A.note(title, "Tab closes it", s.screen() != "status screen", s.screen())


def section_pause(s, A):
    """Escape in play opens the pause settings, on the first tab (Controls)"""
    to_play(s)
    s.key("Escape", 0.3, wait=2.0)
    f = s.focus()
    A.note("pause settings", "Escape opens them", s.screen() == "native settings", s.screen())
    s.snap("pause")
    A.note("pause settings", "they open on the first tab", f is not None and f["page"] == 0, f"{f}")


# The player's record (aim_check.py's layout): its position is three floats at +0x38
PLAYER = {"file1": 0x476DD0, "file2": 0x47BD30}


def position(s):
    import struct
    return struct.unpack("<3f", struct.pack("<3I", *s.peek(PLAYER[s.game] + 0x38, 3)))


def moved(a, b):
    return ((b[0] - a[0]) ** 2 + (b[2] - a[2]) ** 2) ** 0.5


def section_play(s, A):
    """Play: the movement keys walk and run the player (by his position in memory), Tab, M and Escape open the status screen, the map
    and the pause, and the mouse's buttons ready and fire the weapon (pictures)"""
    to_play(s)
    time.sleep(2.0)
    title = "play"
    steps = {}
    for key in ("W", "S", "A", "D"):
        before = position(s)
        s.key(key, 0.9, wait=0.8)
        after = position(s)
        steps[key] = (after[0] - before[0], after[2] - before[2])
        A.note(title, f"key {key} moves the player", moved(before, after) > 5.0, f"moved {moved(before, after):.1f}")
    dot = lambda a, b: a[0] * b[0] + a[1] * b[1]
    A.note(title, "W and S go opposite ways, A and D too", dot(steps["W"], steps["S"]) < 0 and dot(steps["A"], steps["D"]) < 0, f"{steps}")
    before = position(s)
    s.key("W", 0.9, wait=0.8)
    walk = moved(before, position(s))
    before = position(s)
    s.key("Left_Shift+W", 0.9, wait=0.8)
    run = moved(before, position(s))
    A.note(title, "Left Shift runs faster than walking", run > walk * 1.2, f"walk {walk:.1f}, run {run:.1f}")
    # the screens the keys open
    s.key("M", 0.3, wait=2.0)
    A.note(title, "M opens the map", s.screen() == "map", s.screen())
    s.snap("map")
    s.key("M", 0.3, wait=2.5)
    A.note(title, "M closes it", s.screen() != "map", s.screen())
    for key in ("Space", "Escape"):  # (whichever closes it, so the checks that follow start in play)
        if s.screen() == "map":
            s.key(key, 0.3, wait=2.5)
            A.note(title, f"{key} closes the map", s.screen() != "map", s.screen())
    s.key("Tab", 0.3, wait=1.5)
    A.note(title, "Tab opens the status screen", s.screen() == "status screen", s.screen())
    s.key("Tab", 0.3, wait=1.5)
    A.note(title, "Tab closes it", s.screen() != "status screen", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    A.note(title, "Escape opens the pause", s.screen() == "native settings", s.screen())
    s.snap("pause_after_tab_and_map")
    f = s.focus()
    A.note(title, "the pause opens on the first tab", f is not None and f["page"] == 0, f"{f}")
    s.key("Escape", 0.2, wait=1.5)
    A.note(title, "Escape closes it at once", s.screen() != "native settings", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    s.key("Down", 0.2, wait=0.6)
    f = s.focus()
    A.note(title, "Down on the tab list moves to the next tab", f is not None and f["page"] == 1, f"{f}")
    s.key("Escape", 0.2, wait=1.5)
    A.note(title, "Escape closes it from another tab", s.screen() != "native settings", s.screen())
    if s.screen() == "native settings":
        s.key("Backspace", 0.2, wait=1.5)
        A.note(title, "Backspace closes it (the pause's own back key)", s.screen() != "native settings", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    f = s.focus()
    A.note(title, "it opens on the first tab again", f is not None and f["page"] == 0 and f["on_tabs"], f"{f}")
    s.key("Escape", 0.3, wait=2.5)
    A.note(title, "the pause closes again", s.screen() == "no menu", s.screen())
    # (after the pause the keys are play's again: W walks)
    before = position(s)
    s.key("W", 0.9, wait=1.0)
    A.note(title, "W walks after the pause", moved(before, position(s)) > 5.0, f"moved {moved(before, position(s)):.1f}")
    # the mouse in play: the right button readies, the left fires (pictures to look at)
    s.send("down Mouse_Right")
    time.sleep(1.5)
    s.snap("ready")
    s.send("tap Mouse_Left")
    time.sleep(0.5)
    s.snap("fire")
    s.send("up Mouse_Right")
    time.sleep(0.5)
    A.note(title, "right button held, left clicked (pictures ready, fire)", "n/a", "see shots/ready.png and shots/fire.png")


def section_pictures(s, A):
    """The pictures the menu fixes are shown with (run at --scale 4): the options' Controls rows with the long labels, the Audio tab, the Display tab's
    Aspect ratio row, the difficulty box with Custom marked, the Custom page as it opens and one step down"""
    open_title_options(s)
    tabs = sorted(r for r in s.regions() if r[4] == "tab")
    names = ["controls", "camera", "gameplay", "comfort", "saves", "help", "display", "audio", "language", "default"]
    s.click(*centre(tabs[0]))
    s.key("Return", 0.2, wait=0.8)
    for n in range(7):
        s.key("PageDown", 0.2, wait=0.6)
        s.snap(f"options-controls-{n + 1}")
    for n, key in enumerate(("End", "PageUp")):  # (the last rows hold the long labels: Partner 1 follow/stay, Show controls (hold) ...)
        s.key(key, 0.2, wait=0.8)
        s.snap(f"options-controls-{'last' if n == 0 else 'last-but-ten'}")
    for page in (6, 7):
        s.click(*centre(tabs[page]))
        s.key("Return", 0.2, wait=0.8)
        for n in range(2):
            s.snap(f"options-{names[page]}-{n + 1}")
            s.key("PageDown", 0.2, wait=0.8)
    s.click(*centre(next(r for r in s.regions() if r[4] == "back")))
    s.wait_screen("title menu", 60)
    time.sleep(1.0)
    to_difficulty_from_title(s)
    time.sleep(1.0)
    s.snap("difficulty-1-box")
    for _ in range(4):
        s.key("Down", 0.2, wait=0.6)
    time.sleep(0.8)
    s.snap("difficulty-2-custom-marked-by-keys")
    s.key("Return", 0.2, wait=1.8)
    s.snap("custom-1-as-it-opens")
    s.key("Down", 0.2, wait=0.8)
    s.snap("custom-2-one-step-down")
    A.note("pictures", "taken", "n/a", f"in {s.folder}/shots")


def find_row(s, label):
    """The first row region named LABEL (any kind), with its window of the list left showing; None when the page has no such row"""
    for _ in scroll_windows(s):
        for r in rows_of(s):
            s.at(*centre(r))
            f = settle(s, 0.25)
            if f and f["label"] == label:
                return r
    return None


def quit_arrows(s):
    """The Quit row's two arrows on the pause settings' Gameplay tab (the pause is opened first when it is closed); None when not found"""
    if not on_native(s):
        s.key("Escape", 0.3, wait=3.0)
        time.sleep(1.5)
    tabs = sorted(r for r in s.regions() if r[4] == "tab")
    s.click(*centre(tabs[2]))
    settle(s)
    row = find_row(s, "Quit the scenario")
    if row is None:
        return None
    return tuple(next(r for r in rows_of(s, part="arrow") if r[5] == row[5] and r[6] == side) for side in (-1, 1))


def ask_quit(s, arrows):
    """Sets the Quit row to Quit (Stay first: the question is asked when the value becomes Quit)"""
    if settle(s)["value"] != "Stay":
        s.click(*centre(arrows[0]))
        time.sleep(0.6)
    s.click(*centre(arrows[1]))
    time.sleep(0.8)


def section_pause_settings(s, A):
    """The pause settings in play (the Camera tab's page as a sample of the checks the title's screen gets in full), then the quit question
    (Gameplay's 'Quit the scenario': set to Quit, which asks; answered with a click on No and with Escape)"""
    to_play(s)
    s.key("Escape", 0.3, wait=2.0)
    native_screen(s, A, "pause settings", only=(1,))
    title = "pause settings / quit question"
    arrows = quit_arrows(s)
    if arrows is None:
        A.note(title, "found", "blocked", "no 'Quit the scenario' row on the Gameplay tab")
        return
    ask_quit(s, arrows)
    A.note(title, "the right arrow sets Quit and asks the question", settle(s)["value"] == "Quit" and s.focus()["quit"], f"{s.focus()}")
    s.snap("quit_question")
    yes = next((r for r in s.regions() if r[4] == "yes"), None)
    no = next((r for r in s.regions() if r[4] == "no"), None)
    A.note(title, "the question has Yes and No places", yes is not None and no is not None, f"{yes} {no}")
    s.right_click(*centre(yes))
    time.sleep(0.6)
    A.note(title, "right click on Yes does nothing", s.focus()["quit"], f"{s.focus()}")
    s.click(*centre(no))
    time.sleep(0.8)
    A.note(title, "click on No stays in the scenario", not s.focus()["quit"] and on_native(s), f"{s.focus()}")
    ask_quit(s, arrows)
    s.key("Escape", 0.3, wait=2.5)
    A.note(title, "Escape cancels the question (and closes the pause, as SELECT does)", not on_native(s) or not s.focus()["quit"], f"screen '{s.screen()}'")


def section_pause_quit(s, A):
    """Quit the scenario through the pause settings: set to Quit, click Yes: the scenario is left for the title"""
    to_play(s)
    s.key("Escape", 0.3, wait=2.5)
    title = "pause settings / quit question"
    arrows = quit_arrows(s)
    if arrows is None:
        A.note(title, "found", "blocked", "no 'Quit the scenario' row on the Gameplay tab")
        return
    ask_quit(s, arrows)
    s.click(*centre(next(r for r in s.regions() if r[4] == "yes")))
    import ai_scenario as ai
    start = time.time()
    game_task = ai.TASKS[s.game]["game"]
    while time.time() - start < 120 and game_task in ai.tasks(s):
        time.sleep(2.0)
    A.note(title, "click on Yes leaves the scenario (the game's own task ends; the title loads)", game_task not in ai.tasks(s), f"tasks {[hex(t) for t in ai.tasks(s)]}")


def section_title_settings_short(s, A):
    """The same with only the Audio and Default tabs' pages (their sliders and actions), after a longer run found them wrong"""
    section_title_settings(s, A, only=(7, 9))


def screen_checks(s, A, name, back_to=None, wheel=True):
    """The checks every game menu gets: hover and corners over the places that set a cursor, the right button, the wheel, and Escape; the
    screen the Escape goes back to is `back_to` (None: not checked)"""
    title = name
    A.note(title, "named by the pointer's finder", s.screen() == name, s.screen())
    cursor_targets = [t for t in s.targets() if t[4] != 0]
    if cursor_targets:
        wrong = s.hover_all()
        A.note(title, "hover", not wrong, f"{len(cursor_targets)} places" + (f"; wrong {wrong}" if wrong else ""))
        wrong = s.edges()
        A.note(title, "corners", not wrong, f"{len(wrong)} wrong {wrong[:3]}" if wrong else "")
    else:
        A.note(title, "hover", None, "the places press buttons (no cursor to read)")
    targets = s.targets()
    if targets:
        t = targets[0]
        s.right_click(*centre(t[:4]))
        time.sleep(0.8)
        A.note(title, "right click does nothing", s.screen() == name, f"screen '{s.screen()}'")
    if back_to is not None:
        s.key("Escape", 0.3, wait=3.0)
        A.note(title, "Escape goes back", s.screen() == back_to, f"'{s.screen()}' (wanted '{back_to}')")


def section_title_screens(s, A):
    """The title menu and the screens its rows open"""
    s.to_title()
    rows = s.targets()
    screen_checks(s, A, "title menu")
    # flick: point at the first row and click OPTIONS at once
    s.flick(centre(rows[0][:4]), centre(rows[4][:4]))
    time.sleep(2.5)
    A.note("title menu", "flick: the click acts on the row under it", s.screen() == "native title settings", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    s.wait_screen("title menu", 60)
    for index in (0, 2, 3):
        s.click(*centre(rows[index][:4]))
        start = time.time()
        while s.screen() in ("title menu", "no menu") and time.time() - start < 40:
            time.sleep(1.0)
        time.sleep(1.5)
        name = s.screen()  # (File 1's COLLECTION asks a question first, File 2's opens a menu: each is checked as what it is)
        screen_checks(s, A, name, back_to="title menu" if index != 2 else None)
        asked = False
        for _ in range(3):
            if s.screen() == "title menu":
                break
            if s.screen() == "collection's question":  # (File 1's collection asks "Return to the top menu?" first: Yes leaves)
                asked = True
                s.click(*centre(s.targets()[0][:4]))  # (Yes is the question's first place)
                time.sleep(3.0)
            else:
                s.key("Escape", 0.3, wait=3.0)
        A.note(name, "Escape leads back to the title menu" + (" (through the game's own question, answered Yes)" if asked else ""),
               s.screen() == "title menu", f"'{s.screen()}'")
        s.wait_screen("title menu", 60)
        time.sleep(1.0)
    s.click(*centre(rows[1][:4]))  # NETWORK PLAY
    time.sleep(4.0)
    A.note("network play", "click on the row opens the Online screens or the game's own network menu", s.screen() != "title menu", f"'{s.screen()}'")
    s.snap("network_play")
    s.key("Escape", 0.3, wait=3.0)
    A.note("network play", "Escape goes back to the title menu", s.screen() == "title menu", s.screen())


def section_selects(s, A):
    """The selects from single play on: scenario, character, partners (File 2) and the difficulty: right click, Escape back one screen, the wheel"""
    s.to_title()
    s.click(*centre(s.targets()[0][:4]))
    advance(s, "scenario select")
    time.sleep(1.0)
    screen_checks(s, A, "scenario select")
    s.snap("scenario_select")
    s.wheel(-1)
    time.sleep(1.5)
    s.wheel(1)
    time.sleep(1.5)
    A.note("scenario select", "wheel turns the cards and back", s.screen() == "scenario select", s.screen())
    if s.game == "file2":
        s.key("Right", 0.3, wait=3.0)
    s.key("Return", 0.3, wait=3.0)
    advance(s, "character select")
    time.sleep(1.0)
    screen_checks(s, A, "character select", back_to="scenario select")
    s.key("Return", 0.3, wait=3.0)
    advance(s, "character select")
    s.key("Return", 0.3, wait=3.0)
    if s.game == "file2":
        advance(s, "partner select")
        time.sleep(1.0)
        screen_checks(s, A, "partner select", back_to="character select")


def picture_change(s, name_a, name_b):
    """How different two pictures are (mean difference of a pixel, 0 to 255)"""
    import numpy as np
    from PIL import Image
    a = np.asarray(Image.open(s.folder / "shots" / f"{name_a}.png").convert("L")).astype(int)
    b = np.asarray(Image.open(s.folder / "shots" / f"{name_b}.png").convert("L")).astype(int)
    return float(np.abs(a - b).mean())


def section_map(s, A):
    """The map over play: its Cancel hint, the wheel (zoom) and dragging (scroll) change the picture, the right button does nothing, Escape and
    the hint close it"""
    to_play(s)
    title = "map"
    s.key("M", 0.3, wait=2.5)
    A.note(title, "M opens it", s.screen() == "map", s.screen())
    s.snap("map_a")
    s.right_click(300, 250)
    time.sleep(1.0)
    A.note(title, "right click does nothing", s.screen() == "map", s.screen())
    s.at(300, 250)
    for _ in range(3):
        s.wheel(1)
    time.sleep(2.0)
    s.snap("map_b")
    change = picture_change(s, "map_a", "map_b")
    A.note(title, "the wheel zooms (the picture changes)", change > 1.0, f"mean difference {change:.2f}")
    s.drag(300, 250, 200, 200)
    time.sleep(1.5)
    s.snap("map_c")
    change = picture_change(s, "map_b", "map_c")
    A.note(title, "dragging scrolls it (the picture changes)", change > 1.0, f"mean difference {change:.2f}")
    cancel = [t for t in s.targets() if t[6] == 0x4000]
    A.note(title, "the Cancel hint is a place", bool(cancel), f"{len(s.targets())} places")
    if cancel:
        s.click(*centre(cancel[0][:4]))
        time.sleep(2.5)
        A.note(title, "a click on Cancel closes it", s.screen() != "map", s.screen())
    s.key("M", 0.3, wait=2.5)
    s.key("Escape", 0.3, wait=2.5)
    A.note(title, "Escape closes it", s.screen() != "map", s.screen())


SECTIONS = {"map": section_map, "pause-quit": section_pause_quit, "title-screens": section_title_screens, "selects": section_selects, "pause-settings": section_pause_settings, "title-settings-short": section_title_settings_short, "pictures": section_pictures, "play": section_play, "title-settings": section_title_settings, "difficulty": section_difficulty, "status": section_status, "pause": section_pause}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("sections", nargs="+", choices=sorted(SECTIONS))
    ap.add_argument("--out", default=None)
    ap.add_argument("--scale", type=int, default=2)
    a = ap.parse_args()
    out = Path(a.out or f"/private/tmp/claude-501/input/audit-{a.game}")
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "card" / "options.txt").write_text("pause_in_background = 0\n")
    A = Audit(a.game, out)
    for name in a.sections:
        with Session(a.game, out, scale=a.scale) as s:
            try:
                SECTIONS[name](s, A)
            except Exception as e:  # a section that cannot go on says where and what; the others still run
                A.note(name, "section ran to its end", "blocked", f"{type(e).__name__}: {e}; screen '{s.screen()}'")
    A.write()
    print(f"{len(A.results)} checks, {len(A.failures())} FAIL; {out}/audit.md")
    return 1 if A.failures() else 0


if __name__ == "__main__":
    sys.exit(main())
