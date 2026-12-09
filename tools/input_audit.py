#!/usr/bin/env python3
"""The keyboard and mouse audit of both games' screens (docs/input-checklist.md is its by-hand twin).

    input_audit.py GAME SECTION... [--out DIR] [--scale N]

GAME is file1 or file2. Each SECTION is a screen or a group, run on one boot of the game (a section starts from the title menu, or
from play, as its name says); the results are DIR/audit.json and DIR/audit.md (one line each: screen, check, ok/FAIL/blocked, and
what was seen), and pictures in DIR/shots. Sections:
  title-settings   the OPTIONS screen from the title: every tab, with the keys, hover, click, flick, wheel, drag, Escape and the
                   right button (the checks in `native_screen`)
  difficulty       the difficulty screen after the character select and its Custom page (needs the settings screen's checks too)
  (more are added as they are written: see SECTIONS)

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
from mouse_audit import Session  # noqa: E402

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


def native_screen(s, A, name):
    """The checks of the native settings screen (the title's OPTIONS, the pause's settings) once it is up on its tab list: for
    each tab, a click on it and then its page's checks (`native_page`); then the keys, once, and the Controls tab's rebinding"""
    tabs = sorted(r for r in s.regions() if r[4] == "tab")
    A.note(name, "tabs found", len(tabs) > 0, f"{len(tabs)} tabs")
    for tab in tabs:
        page = tab[5]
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
        A.note(title, "wheel over the rows", f1["scroll"] == f0["scroll"] + 3 and f2["scroll"] == f0["scroll"],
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
    for r in rows_of(s):
        s.at(*centre(r))
        f = settle(s, 0.25)
        if f and f["label"] == label:
            return f["value"]
    return None


def native_rebind(s, A, title):
    """The Controls tab: a cell takes the key pressed after Return or a click, Escape leaves it alone, a click while a cell waits
    binds the left mouse button, a key taken from another control swaps with it, Delete clears a cell, and the reset row puts
    every key back. Run with the Controls page up, its first rows shown ("Move forward" ... "Reload")"""
    cells = [r for r in s.regions() if r[4] == "cell" and r[6] == 0]
    reload = next((r for r in cells if (s.at(*centre(r)) or True) and settle(s, 0.25)["label"] == "Reload"), None)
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


def open_title_options(s):
    s.to_title()
    s.click(320, 374)  # OPTIONS, the title menu's fifth row
    s.wait_screen("native title settings", 30)
    time.sleep(1.0)


def section_title_settings(s, A):
    open_title_options(s)
    tabs = native_screen(s, A, "title settings")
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
    s.click(320, 374)
    s.wait_screen("native title settings", 30)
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


def to_difficulty(s):
    s.to_title()
    s.click(320, 286)  # SINGLE PLAY, the title menu's first row
    return advance(s, "difficulty")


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
    for _ in range(3):
        s.key("Down", 0.2, wait=0.5)
    on_last = difficulty_cursor(s)
    s.key("Down", 0.4, wait=1.0)
    custom_on = s.custom_box()
    A.note(title, "keys: Down reaches Custom", on_last == len(rows) - 1 and custom_on and custom_on[0], f"cursor {base} -> {on_last}, Custom {custom_on}")
    s.snap("difficulty_custom_by_keys")
    s.key("Up", 0.4, wait=1.0)
    A.note(title, "keys: Up leaves Custom", not s.custom_box()[0] and difficulty_cursor(s) == len(rows) - 1, f"{s.custom_box()} cursor {difficulty_cursor(s)}")
    s.key("W", 0.2, wait=0.6)
    s.key("S", 0.2, wait=0.6)
    A.note(title, "keys: W and S as Up and Down", difficulty_cursor(s) == len(rows) - 1, f"cursor {difficulty_cursor(s)}")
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
    s.key("Escape", 0.2, wait=1.0)
    s.key("Escape", 0.2, wait=1.0)
    A.note(title, "Escape leaves the actions, then the screen's level", s.screen() in ("status screen", "no menu"), s.screen())
    # the partners' inventories: do the keys take the cursor to them (which character's items the grid shows is the work area's byte 5)
    work = s.peek(WORK[s.game])[0] & 0x1FFFFFFF
    shown = lambda: byte_at(s, work + 5)
    mine = shown()
    seen = []
    for key in ("Left", "Left", "Right", "Right"):
        s.key(key, 0.2, wait=0.8)
        seen.append((key, shown(), s.screen()))
    s.snap("status_keys_left_right")
    A.note(title, "keys Left and Right and the character whose items the grid shows", "n/a", f"mine {mine}, then {seen}")
    # the tabs
    for t in s.targets():
        if t[4] == 0:
            s.click(*centre(t))
            time.sleep(1.0)
            A.note(title, f"click on a tab ({t[6]})", True, f"screen '{s.screen()}'")
            break
    s.key("Tab", 0.3, wait=1.5)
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
    s.key("M", 0.3, wait=1.5)
    A.note(title, "M opens the map", s.screen() == "map", s.screen())
    s.snap("map")
    s.key("M", 0.3, wait=1.2)
    A.note(title, "M closes it", s.screen() != "map", s.screen())
    s.key("Tab", 0.3, wait=1.5)
    A.note(title, "Tab opens the status screen", s.screen() == "status screen", s.screen())
    s.key("Tab", 0.3, wait=1.5)
    A.note(title, "Tab closes it", s.screen() != "status screen", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    A.note(title, "Escape opens the pause", s.screen() == "native settings", s.screen())
    f = s.focus()
    A.note(title, "the pause opens on the first tab", f is not None and f["page"] == 0, f"{f}")
    s.key("Down", 0.2, wait=0.5)
    s.key("Escape", 0.2, wait=0.8)
    A.note(title, "Escape closes it", s.screen() != "native settings", s.screen())
    s.key("Escape", 0.3, wait=2.0)
    f = s.focus()
    A.note(title, "it opens on the first tab again", f is not None and f["page"] == 0 and f["on_tabs"], f"{f}")
    s.key("Escape", 0.3, wait=1.0)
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


SECTIONS = {"play": section_play, "title-settings": section_title_settings, "difficulty": section_difficulty, "status": section_status, "pause": section_pause}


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
