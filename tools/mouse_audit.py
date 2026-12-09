#!/usr/bin/env python3
"""Drives a game headless with the mouse and keys, for checking every menu (docs/research/mouse-audit.md).

    from mouse_audit import Session
    with Session("file2", out) as s:
        s.to_title()
        s.click(320, 200)          # the game's 640 x 448 picture
        s.snap("title")

A Session is ai_scenario's Run (the game on the --control FIFO) with the pointer's commands, the menu the pointer's finders
named last (the runtime logs "pointer: NAME (N targets)" each time it changes) and pictures at 4x in OUT/shots/NAME.png."""
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as ai  # noqa: E402

WIDTH, HEIGHT = 640.0, 448.0


class Session(ai.Run):
    def __init__(self, game, folder, scale=4, extra=()):
        folder = Path(folder)
        (folder / "shots").mkdir(parents=True, exist_ok=True)
        super().__init__(game, folder, {"BH_POINTER_LOG": "1"}, ("--mute", "--scale", str(scale), *extra))

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.quit()

    def screen(self):
        """The menu the pointer's finders named last ('no menu' when none)"""
        text = self.log.read_text(errors="replace")
        found = list(re.finditer(r"pointer: (.*?) \(\d+ (?:targets|regions)\)|native: closed", text))
        if not found or found[-1].group(0) == "native: closed":
            return "no menu"  # (a native screen logs its closing: the finders log no change when none was up before it)
        return found[-1].group(1)

    def regions(self):
        """The places of the native screen named last (src/native_settings.cpp logs them): (x0, y0, x1, y1, part, index, column,
        kind of the row, -1 for a part that is no row's); the last of a list is the topmost, as the screen's own hit test takes it"""
        lines = self.log.read_text(errors="replace").splitlines()
        start = max((n for n, line in enumerate(lines) if "pointer: native " in line and " regions)" in line), default=None)
        if start is None:
            return []
        found = []
        for line in lines[start + 1:]:
            m = re.search(r"\s+region (-?\d+),(-?\d+)-(-?\d+),(-?\d+) (\w+) (-?\d+) (-?\d+) kind (-?\d+)$", line)
            if not m:
                break
            found.append((*map(int, m.groups()[:4]), m.group(5), int(m.group(6)), int(m.group(7)), int(m.group(8))))
        return found

    def custom_box(self):
        """The difficulty screen's Custom box (src/native_settings.cpp): (cursor is on it, (x0, y0, x1, y1)) from the last line it
        logged, or None before one"""
        found = re.findall(r"native: difficulty custom (\d) box (\d+),(\d+)-(\d+),(\d+)", self.log.read_text(errors="replace"))
        if not found:
            return None
        last = found[-1]
        return last[0] == "1", tuple(int(g) for g in last[1:])

    def focus(self):
        """Where the native screen's cursor is, from its last 'native:' line: a dict (page, on_tabs, row, col, scroll, capture,
        quit, label, value), or for the name entry (ask_row, ask_col, text); None before one was logged"""
        lines = [line for line in self.log.read_text(errors="replace").splitlines() if "native: " in line]
        if not lines:
            return None
        text = lines[-1].split("native: ", 1)[1]
        m = re.match(r"ask row (\d+) col (\d+) text '(.*)'$", text)
        if m:
            return {"ask_row": int(m.group(1)), "ask_col": int(m.group(2)), "text": m.group(3)}
        m = re.match(r"page (\d+) (tab, row|row) (-?\d+) col (\d+) scroll (\d+) capture (\d) quit (\d) '(.*)' = '(.*)'$", text)
        if not m:
            return None
        return {"page": int(m.group(1)), "on_tabs": m.group(2) == "tab, row", "row": int(m.group(3)), "col": int(m.group(4)),
                "scroll": int(m.group(5)), "capture": m.group(6) == "1", "quit": m.group(7) == "1", "label": m.group(8),
                "value": m.group(9)}

    def targets(self):
        """The targets of the menu named last, from the pointer's log: (x0, y0, x1, y1, cursor, value, press, times)"""
        lines = self.log.read_text(errors="replace").splitlines()
        start = max(n for n, line in enumerate(lines) if "pointer: " in line and " targets)" in line and "no menu" not in line)
        found = []
        for line in lines[start + 1:]:
            m = re.search(r"target (-?\d+),(-?\d+)-(-?\d+),(-?\d+) cursor ([0-9a-f]+) = (-?\d+), press ([0-9a-f]+) x(\d+)", line)
            if m:
                found.append(tuple(int(g, 16) if n in (4, 6) else int(g) for n, g in enumerate(m.groups())))
            elif "pointer: " in line or "text " in line:
                break
        return found

    def hover_all(self):
        """Points at the centre of each target that sets a cursor and reads the cursor back: the targets whose cursor isn't
        where it should be, as (target, value read)"""
        wrong = []
        for t in self.targets():
            x0, y0, x1, y1, cursor, value = t[:6]
            if cursor == 0:
                continue
            self.at((x0 + x1) / 2, (y0 + y1) / 2)
            word = self.peek(cursor & ~3)[0]
            shift = 8 * (cursor & 3)
            if (word >> shift) & 0xFF != value & 0xFF and (word >> shift) & 0xFFFF != value & 0xFFFF:
                wrong.append((t, (word >> shift) & 0xFFFF))
        return wrong

    def _cursor_is(self, target):
        x0, y0, x1, y1, cursor, value = target[:6]
        word = self.peek(cursor & ~3)[0] >> (8 * (cursor & 3))
        return word & 0xFF == value & 0xFF or word & 0xFFFF == value & 0xFFFF

    def edges(self, inset=1.5):
        """Points at each target's four corners (just inside them) and checks the cursor is that of the first target
        containing the point, as the pointer's engine picks it: the corners whose cursor was another, as (point, expected)"""
        ts = self.targets()
        wrong = []
        for t in ts:
            if t[4] == 0:
                continue
            for x, y in ((t[0] + inset, t[1] + inset), (t[2] - inset, t[1] + inset), (t[0] + inset, t[3] - inset),
                         (t[2] - inset, t[3] - inset)):
                first = next((u for u in ts if u[0] <= x < u[2] and u[1] <= y < u[3]), None)
                if first is None or first[4] == 0:
                    continue
                self.at(x, y)
                if not self._cursor_is(first):
                    wrong.append(((x, y), first[:6]))
        return wrong

    def flick(self, hover, click, button="Mouse_Left"):
        """Points at one place and clicks another at once, with no pause: the click acts on what is under it"""
        self.send(f"mouse {hover[0] / WIDTH:.5f} {hover[1] / HEIGHT:.5f}")
        self.send(f"mouse {click[0] / WIDTH:.5f} {click[1] / HEIGHT:.5f}")
        self.send(f"tap {button}")
        time.sleep(1.0)

    def wait_screen(self, name, timeout=60):
        start = time.time()
        while time.time() - start < timeout:
            if name in self.screen():
                return True
            time.sleep(0.5)
        raise RuntimeError(f"{self.folder}: waited {timeout}s for '{name}', the screen is '{self.screen()}'")

    def to_title(self):
        ai.to_title_menu(self)

    def at(self, x, y):
        """Moves the pointer over (x, y) of the 640 x 448 picture, a few game frames' time to take it"""
        self.send(f"mouse {x / WIDTH:.5f} {y / HEIGHT:.5f}")
        time.sleep(0.25)

    def click(self, x, y, button="Mouse_Left"):
        self.at(x, y)
        self.send(f"tap {button}")
        time.sleep(0.6)

    def right_click(self, x, y):
        self.click(x, y, "Mouse_Right")

    def wheel(self, lines):
        self.send(f"wheel {lines}")
        time.sleep(0.5)

    def drag(self, x0, y0, x1, y1, steps=8):
        """The left button down at (x0, y0), the pointer moved to (x1, y1) in steps, the button up"""
        self.at(x0, y0)
        self.send("down Mouse_Left")
        time.sleep(0.4)
        for n in range(1, steps + 1):
            self.at(x0 + (x1 - x0) * n / steps, y0 + (y1 - y0) * n / steps)
        time.sleep(1.5)
        self.send("up Mouse_Left")
        time.sleep(0.5)

    def snap(self, name):
        """A picture NAME.png in OUT/shots (a second of the same name replaces it); returns its path once it is written"""
        path = self.folder / "shots" / f"{name}.png"
        before = path.stat().st_mtime if path.exists() else 0
        self.send(f"snap {name}")
        for _ in range(100):
            time.sleep(0.2)
            if path.exists() and path.stat().st_mtime > before:
                time.sleep(0.3)
                return path
        raise RuntimeError(f"{self.folder}: no picture {name}")

    def word(self, address):
        return self.peek(address)[0]
