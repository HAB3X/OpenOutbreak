#!/usr/bin/env python3
"""The Online screens, headless, against the mock directory server on the loopback (never a real server).

    online_screens.py GAME SCENARIO [--out DIR] [--name NAME] [--ps2-in-room]

GAME      file1 | file2
SCENARIO  a name from SCENARIOS below: the keys and pictures of one visit to the screens
--out     where the pictures and the game's log go (default /private/tmp/claude-501/online/GAME-SCENARIO)
--name    the username to start with (default none: the screens ask for one)

Starts tools/online_mock_server (build/online_mock_server --demo), writes the game's online.txt to list it, boots the game muted to the title
menu (tools/ai_scenario.py), opens NETWORK PLAY and plays the scenario's steps. A step is (verb, argument): key (the game's keys: E confirms,
Tab and Space go back, arrows move), wait (seconds), snap (a picture, scale 4), mouse (x, y over the picture, 0 to 1), click, wheel, expect
(a line the game's log must have), noexpect (a line it must not have). Exits 1 when an expectation fails."""
import argparse
import fcntl
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402


import socket
import urllib.parse


class Peer:
    """A second player on the mock server, speaking the directory protocol from here (the games' own client code is what the game under test runs)"""

    def __init__(self, port, name, game):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.buffer = b""
        self.pushes = []
        reply = self.ask("HELLO", version=1, game=game, name=name)
        assert reply[0].startswith("SERVER"), reply

    @staticmethod
    def line(verb, **fields):
        return verb + "".join(f" {k}={urllib.parse.quote(str(v), safe='-_.:')}" for k, v in fields.items()) + "\n"

    def read(self, timeout=1.0):
        """Every line that arrives within the time"""
        self.sock.settimeout(timeout)
        lines = []
        try:
            while True:
                data = self.sock.recv(4096)
                if not data:
                    break
                self.buffer += data
                while b"\n" in self.buffer:
                    text, self.buffer = self.buffer.split(b"\n", 1)
                    lines.append(text.decode())
                self.sock.settimeout(0.3)
        except socket.timeout:
            pass
        return lines

    def ask(self, verb, **fields):
        self.sock.sendall(self.line(verb, **fields).encode())
        got = []
        for _ in range(10):
            lines = self.read(1.0)
            got += lines
            if any(l.split(" ")[0] in ("OK", "ERR", "SERVER", "END") for l in lines):
                break
        self.pushes += got
        return got

    def verbs(self):
        return [l.split(" ")[0] for l in self.pushes]


TITLE_NETWORK = [("key", "Down"), ("wait", 1), ("key", "E"), ("wait", 3)]

# The browser's rows from the top (File 2 has the Quick join row, File 1 does not): 0 Playing as, 1 Host a game, 2 Join by address, 3 Refresh,
# 4 Show, [5 Quick join,] Help, then the PS2 server, the mock server and its rooms
def row(game, name):
    base = {"name": 0, "host": 1, "address": 2, "refresh": 3, "show": 4}
    if name in base:
        return base[name]
    quick = 1 if game == "file2" else 0
    return {"help": 5 + quick, "ps2": 6 + quick, "mock": 7 + quick, "room1": 8 + quick, "room2": 9 + quick, "room3": 10 + quick}[name]


def down(n):
    return [("key", "Down")] * n


def up(n):
    return [("key", "Up")] * n


# The on-screen keyboard: its rows, and the cursor's moves (the game clamps the column to the row it moves to)
KEYS = ["ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz", "0123456789", ".-_:/@!?'"]


def type_name(text, start=(6, 3)):
    """The keys that move the keyboard's cursor to each letter and press it (E), from `start`"""
    steps, (r, c) = [], start
    for ch in text:
        target = (6, 0) if ch == " " else next((i, rowtext.index(ch)) for i, rowtext in enumerate(KEYS) if ch in rowtext)
        while r != target[0]:
            step = 1 if target[0] > r else -1
            steps.append(("key", "Down" if step > 0 else "Up"))
            r += step
            c = min(c, (len(KEYS[r]) if r < 6 else 5) - 1)
        while c != target[1]:
            step = 1 if target[1] > c else -1
            steps.append(("key", "Right" if step > 0 else "Left"))
            c += step
        steps.append(("key", "E"))
    return steps, (r, c)


def to_ok(cursor):
    """From a keyboard cursor to OK (row 6, column 3), then press it"""
    r, c = cursor
    steps = []
    while r < 6:
        steps.append(("key", "Down"))
        r += 1
    while c != 3:
        steps.append(("key", "Right" if c < 3 else "Left"))
        c += 1 if c < 3 else -1
    return steps + [("key", "E")]


def mouse_at(index, first=0):
    """The picture's place (0 to 1 across and down) of the list's row `index`, the list scrolled to `first`"""
    return (300 / 640, (56 + (index - first) * 26 + 10) / 448)


ROOM_RULES = "v4,b0,d5,t4"


def peer_hosts(ctx):
    ctx["peer"] = Peer(ctx["port"], "Mark", ctx["game"])
    reply = ctx["peer"].ask("HOST", game=ctx["game"], name="Peer room", scenario=2, max=4, ruleset="Rough", rules=ROOM_RULES)
    assert any(l.startswith("OK") for l in reply), reply


def peer_changes_rules(ctx):
    ctx["peer"].ask("SETRULES", rules="v1,b1,d1,t1", ruleset="Gentle")
    ctx["peer"].ask("CHAT", text="hello from the host")


def peer_starts(ctx):
    ctx["peer"].ask("START")


def peer_joins(ctx):
    ctx["peer"] = Peer(ctx["port"], "Mark", ctx["game"])
    reply = ctx["peer"].ask("JOIN", id="r1")
    assert any(l.startswith("OK") for l in reply), reply


def peer_sees_rule_set(ctx):
    lines = ctx["peer"].ask("LIST", game=ctx["game"])
    room = next((l for l in lines if l.startswith("ROOM")), "")
    assert "ruleset=Rough" in room and f"rules={urllib.parse.quote(ROOM_RULES, safe='-_.:')}" in room, room
    print("peer saw", room)


def peer_chats(ctx):
    ctx["peer"].ask("CHAT", text="ready when you are")


def peer_ps2_joins(ctx):
    if ctx["ps2"]:
        reply = ctx["peer"].ask("ADMIN", what="ps2join", id="r1")
        assert any(l.startswith("OK") for l in reply), reply


def peer_expects_start(ctx):
    rules, original = ("v2,b2,d2,t2", 1) if ctx["ps2"] else (ROOM_RULES, 0)
    ctx["peer"].pushes += ctx["peer"].read(4.0)
    starts = [l for l in ctx["peer"].pushes if l.startswith("START")]
    assert starts, f"the peer got no START: {ctx['peer'].pushes}"
    assert f"rules={urllib.parse.quote(rules, safe='-_.:')}" in starts[-1], starts[-1]
    assert f"original={original}" in starts[-1], starts[-1]
    print("peer got", starts[-1])


# which scenarios want the mock's demo rooms, and which start with no name set
DEMO = {"restyle": True, "preview": False, "tour": True, "mouse": True, "join": False, "host": False, "ps2": True, "original": True}
NO_NAME = {"tour"}


PAGES = {"file1": ["areas", "motd", "chat", "members", "partners", "messages", "info", "records", "rankings", "aftergame", "actionlog", "notices", "kinds"],
         "file2": ["areas", "motd", "chat", "members", "partners", "messages", "friends", "search", "quick", "info", "records", "rankings", "aftergame", "kinds"]}


def preview_tour(game):
    """With --online-preview: the browser, a room, the host page, help, then each of the lobby's pages (Down to it, E, a picture, Tab back)"""
    lobby_button = 4 if game == "file2" else 3      # (Host, Join, Refresh, [Quick join], Lobby, Help)
    steps = [("wait", 3), ("snap", "01-browser"), ("key", "Down"), ("key", "Right"), ("key", "E"), ("wait", 1), ("snap", "02-address-entry"), ("key", "Tab"), ("wait", 1),
             ("key", "Right"), ("key", "E"), ("wait", 2), ("snap", "03-after-refresh")]
    steps += [("key", "Right")] * (lobby_button - 2) + [("key", "E"), ("wait", 1), ("snap", "04-lobby-list")]
    for i, name in enumerate(PAGES[game]):
        steps += [("key", "E"), ("wait", 1), ("snap", f"10-{i:02d}-{name}"), ("key", "Tab"), ("wait", 1), ("key", "Down")]
    steps += [("key", "Tab"), ("wait", 1), ("key", "Right"), ("key", "E"), ("wait", 1), ("snap", "05-help")]
    return steps


def scenarios(game):
    name_keys, cursor = type_name("Kevin")
    buttons = 4 if game == "file2" else 3   # (Host, Join address, Refresh, [Quick join], Help: the Help button's place in the buttons' row)
    return {
        "preview": preview_tour(game),
        # the restyled screens one after another, with a name set and the mock's demo rooms: browser and its cards, help (a section unfolded), the host page
        # (the Custom difficulty), the name entry, a joined room
        "restyle": [("wait", 3), ("snap", "r01-browser"), ("key", "Down"), ("wait", 1), ("snap", "r02-browser-buttons"), ("key", "Down"), ("wait", 1),
                    ("snap", "r03-ps2-server"), ("key", "Down"), ("key", "Down"), ("wait", 1), ("snap", "r04-room-card")] + up(3) + [
                    ("key", "Right")] * buttons + [("key", "E"), ("wait", 1), ("snap", "r05-help")] + down(7) + [("key", "E"), ("wait", 1), ("snap", "r06-help-unfolded"),
                    ("key", "Escape"), ("wait", 1)] + [("key", "Left")] * buttons + [("key", "E"), ("wait", 1), ("snap", "r07-host")] + down(3) + [("key", "Right")] * 3 + [
                    ("wait", 1), ("snap", "r08-host-custom"), ("key", "Escape"), ("wait", 1), ("key", "Up"), ("key", "E"), ("wait", 1), ("snap", "r09-name-entry"),
                    ("key", "Right"), ("key", "E"), ("wait", 1), ("snap", "r09b-after-cancel")] + down(4) + [("key", "E"), ("wait", 4), ("snap", "r10-room")],
        # every screen once, with a name set from the keyboard
        "tour": [("wait", 2), ("snap", "01-browser-no-name"), ("key", "E"), ("wait", 1), ("snap", "02-name-entry")] + name_keys + [
                 ("snap", "03-name-typed")] + to_ok(cursor) + [("wait", 1), ("snap", "04-browser-named")] + down(row(game, "ps2")) + [
                 ("wait", 1), ("snap", "05-ps2-server")] + down(2) + [("wait", 1), ("snap", "06-room-card")] + up(row(game, "room1") - row(game, "help")) + [
                 ("key", "E"), ("wait", 1), ("snap", "07-help"), ("key", "Tab"), ("wait", 1)] + up(row(game, "help") - row(game, "host")) + [
                 ("key", "E"), ("wait", 1), ("snap", "08-host"), ("key", "Right"), ("wait", 1), ("snap", "09-host-ps2"), ("key", "Left"),
                 ("wait", 1), ("key", "Tab"), ("wait", 1), ("snap", "10-back-to-browser")],
        # the mouse: hover, and a click on another row right after hovering one
        "mouse": [("wait", 3), ("snap", "m01-browser")] + down(row(game, "room1")) + [("wait", 1), ("snap", "m02-room1-card")] + down(1) + [
                  ("wait", 1), ("snap", "m03-room2-card"), ("mouse", *mouse_at(row(game, "refresh"))), ("wait", 1), ("snap", "m04-hover-refresh"),
                  ("mouse", *mouse_at(row(game, "refresh"))), ("mouse", *mouse_at(row(game, "help"))), ("click",), ("wait", 1),
                  ("snap", "m05-clicked-help-after-hovering-refresh"), ("expect", "online: the Help page is up")],
        # a room made by a peer: join it, the host's rules change under us, the scenario starts, on to the game's own network setup
        "join": [("do", peer_hosts)] + down(row(game, "refresh")) + [("key", "E"), ("wait", 3)] + down(row(game, "room1") - row(game, "refresh")) + [
                 ("wait", 1), ("snap", "j01-browser-with-room"), ("key", "E"), ("wait", 3), ("snap", "j02-room-joined"), ("do", peer_changes_rules),
                 ("wait", 3), ("snap", "j03-rules-changed"), ("do", peer_starts), ("wait", 3), ("snap", "j04-started"),
                 ("expect", "online: the room's rules arrived: v1,b1,d1,t1"), ("key", "E"), ("wait", 5), ("snap", "j05-handover-caution"),
                 ("expect", "online: on to the game's network setup with Mock server")],
        # the PS2 servers' way: choose the PS2 server and the game's own network setup carries on (its caution screen), as it always did
        "ps2": [("wait", 3), ("snap", "p01-browser")] + down(2) + [("wait", 1), ("snap", "p02-ps2-server"), ("key", "E"), ("wait", 8),
                ("snap", "p03-games-own-caution"), ("expect", "online: on to the game's network setup with obsrv.org")],
        # the same without our screens (BH_ONLINE_SCREENS_OFF): the game's own caution screen straight from the title, for comparing the two
        "original": [("wait", 8), ("snap", "o01-games-own-caution"), ("noexpect", "online: on to the game's network setup")],
        # we make the room, with rules; a peer joins and chats; we start; the peer must get the rules before anything loads
        "host": [("key", "Down"), ("key", "E"), ("wait", 1), ("snap", "h01-host-page")] + down(6) + [
                ("key", "Right"), ("key", "Right"), ("key", "Down"), ("key", "Left"), ("key", "Left"), ("key", "Down"), ("key", "Right"),
                ("key", "Right"), ("key", "Right"), ("key", "Down"), ("key", "Right"), ("key", "Right"), ("wait", 1), ("snap", "h02-host-rules-set"),
                ("key", "Down"), ("key", "E"), ("wait", 1), ("snap", "h03-rule-set-name")] + type_name("Rough")[0] + to_ok(type_name("Rough")[1]) + [
                ("wait", 1), ("snap", "h04-rule-set-saved"), ("key", "Down"), ("key", "Down"), ("key", "E"), ("wait", 3), ("snap", "h05-room-open"),
                ("do", peer_joins), ("do", peer_sees_rule_set), ("wait", 2), ("do", peer_chats), ("do", peer_ps2_joins), ("wait", 3),
                ("snap", "h06-peer-joined"), ("key", "E"), ("wait", 3), ("snap", "h07-started"), ("do", peer_expects_start)],
    }


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def mock_server(demo, ps2, port):
    """Starts the mock directory server on the port; returns the process"""
    exe = ROOT / "build" / "online_mock_server"
    args = ["--port", str(port)] + (["--demo"] if demo else []) + (["--ps2"] if ps2 and demo else [])
    process = subprocess.Popen([str(exe), *args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, start_new_session=True)
    line = process.stdout.readline()
    if not line.startswith("port "):
        raise RuntimeError(f"the mock server did not start: {line!r}")
    return process


# Scenarios that end in the game's own network setup: nothing after them in one run
TERMINAL = {"join", "ps2", "original"}
BACK_TO_TITLE = [("key", "Tab"), ("wait", 1), ("key", "Tab"), ("wait", 1), ("key", "Tab"), ("wait", 2)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("scenarios", help="one or several, comma separated, run in one game: " + ", ".join(sorted(DEMO)))
    ap.add_argument("--out", default=None)
    ap.add_argument("--name", default="Kevin")
    ap.add_argument("--scale", default="4", help="the pictures' scale (4 for the review pictures, 2 for a quick look: a 4x run writes about 4 GB)")
    ap.add_argument("--ps2-in-room", action="store_true")
    a = ap.parse_args()
    # One game of this agent's at a time, whatever the slots allow (the lead's rule): a lock the runs wait on in turn
    os.makedirs("/private/tmp/claude-501/online", exist_ok=True)
    lock = open("/private/tmp/claude-501/online/run.lock", "w")
    fcntl.flock(lock, fcntl.LOCK_EX)
    names = a.scenarios.split(",")
    assert all(n in DEMO for n in names), names
    assert not any(n in TERMINAL for n in names[:-1]), "a scenario that goes on to the game's network setup is the run's last"
    out = Path(a.out or f"/private/tmp/claude-501/online/{a.game}-{'-'.join(names)}" + ("-ps2" if a.ps2_in_room else ""))
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    port = free_port()
    lines = [] if names[0] in NO_NAME else [f"username={a.name}"]
    lines.append(f"server=Mock server|127.0.0.1|{port}")
    (out / "card" / "online.txt").write_text("\n".join(lines) + "\n")
    env = {"BH_ONLINE_SCREENS_OFF": "1"} if names == ["original"] else {}
    server = mock_server(DEMO[names[0]], a.ps2_in_room, port)
    (out / "shots").mkdir(exist_ok=True)   # (the runtime writes the pictures into it)
    run = ai_scenario.Run(a.game, out, env, ["--mute", "--scale", a.scale] + (["--online-preview"] if "preview" in names else []))
    ctx = {"port": port, "game": a.game, "ps2": a.ps2_in_room, "run": run}
    failed = []
    try:
        ai_scenario.to_title_menu(run)
        for n, name in enumerate(names):
            if n > 0:
                server.terminate()
                server.wait()
                server = mock_server(DEMO[name], a.ps2_in_room, port)
                time.sleep(1)
            steps = TITLE_NETWORK + scenarios(a.game)[name] + ([] if name in TERMINAL or n == len(names) - 1 else BACK_TO_TITLE)
            for step in steps:
                verb, *args = step
                if verb == "key":
                    run.key(args[0], 0.3)
                elif verb == "wait":
                    time.sleep(float(args[0]))
                elif verb == "snap":
                    run.send(f"snap {args[0]}")
                    time.sleep(2.0)
                elif verb == "mouse":
                    run.send(f"mouse {args[0]} {args[1]}")
                    time.sleep(0.4)
                elif verb == "click":
                    run.send("tap mouse_left")
                    time.sleep(0.6)
                elif verb == "do":
                    try:
                        args[0](ctx)
                    except AssertionError as error:
                        failed.append(f"{args[0].__name__}: {error}")
                elif verb in ("expect", "noexpect"):
                    log = run.log.read_text(errors="replace")
                    if (args[0] in log) != (verb == "expect"):
                        failed.append(f"{verb} {args[0]!r}")
    finally:
        run.quit()
        server.terminate()
    if failed:
        print("FAILED:", *failed, sep="\n  ")
        return 1
    print("ok", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
