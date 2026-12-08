#!/usr/bin/env python3
"""Host a game in one game and join it from another, headless and muted, on this machine only (never a real server).

    online_two_games.py GAME [--join address|code] [--out DIR] [--write-checklist]

GAME   file1 | file2
Starts the room directory's server (build/online_mock_server, no made-up rooms) on a free loopback port, then two games (A and B, each with its own
settings and memory card folder and its own pictures folder) and plays the keys of both, one after another, with a picture of each game every 2 seconds.
A: sets a name, opens Host a game, picks a scenario, the Custom difficulty with numbers that are not the default, opens the room.
B: sets another name, joins A's room by its address (or, with --join code, by its room code), and both reach the room page.
Then: B marks ready and votes, both chat, A locks the scenario and starts. The game's log lines say what each side saw; the script reads them and
prints one PASS or FAIL line a step with the evidence (and with --write-checklist adds them to docs/research/online-checklist.md).
One slot job runs both games (the owner allowed it for this test): python3 .../slot.py -k game -n 3 -- python3 tools/online_two_games.py file2
Uses the binaries of the build folder named by $BH_BUILD (default build)."""
import argparse
import fcntl
import os
import re
import shutil
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402
import online_screens as screens  # noqa: E402

BUILD = os.environ.get("BH_BUILD", "build")
ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"


def room_code(address, port):
    """The room code of a numbered address (the same as src/online_code.cpp makes)"""
    a, b, c, d = (int(x) for x in address.split("."))
    bits = (a << 40) | (b << 32) | (c << 24) | (d << 16) | port
    values = [(bits >> (5 * (9 - n))) & 31 for n in range(10)]
    check = (7 + sum(v * (n + 3) for n, v in enumerate(values))) % 32
    text = "".join(ALPHABET[v] for v in values)
    return f"{text[:5]}-{text[5:]}-{ALPHABET[check]}"


class Player:
    """One game: its folders, its control line and a thread that takes a picture every 2 seconds"""

    def __init__(self, game, folder, name):
        self.name = name
        self.folder = folder
        (folder / "card").mkdir(parents=True)
        (folder / "shots").mkdir()
        self.run = None
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.count = 0
        self.thread = None

    def start(self, game, env):
        self.run = ai_scenario.Run(game, self.folder, env, ["--mute", "--scale", "4"])
        self.thread = threading.Thread(target=self.pictures, daemon=True)
        self.thread.start()

    def pictures(self):
        while not self.stop.wait(2.0):
            self.snap(f"t{self.count:04d}")
            self.count += 1

    def snap(self, label):
        with self.lock:
            try:
                self.run.send(f"snap {label}")
            except OSError:
                pass

    def key(self, name, seconds=0.3):
        with self.lock:
            self.run.key(name, seconds)

    def log(self):
        return self.run.log.read_text(errors="replace")

    def quit(self):
        self.stop.set()
        if self.run is not None:
            self.run.quit()


def play(players, steps):
    """steps: (player name, verb, argument); a wait is for both"""
    for who, verb, arg in steps:
        if verb == "wait":
            time.sleep(float(arg))
        elif verb == "key":
            players[who].key(arg)
        elif verb == "snap":
            players[who].snap(arg)


def to_button(who, row, col):
    """From wherever the browser's cursor is to the button `col` of row `row` (row 0: Playing as, Show; row 1: Host, Join, Refresh, [Quick join,] Lobby, Help; then the servers)"""
    steps = keys(who, *(["Up"] * 6 + ["Left"] * 8 + ["Down"] * row + ["Left"] * 8 + ["Right"] * col))
    return steps


def keys(who, *names):
    return [(who, "key", n) for n in names]


def typed(who, text, start=(6, 3)):
    steps, cursor = screens.type_name(text, start)
    return [(who, "key", s[1]) for s in steps], cursor


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--join", choices=["address", "code"], default="address")
    ap.add_argument("--out", default=None)
    ap.add_argument("--write-checklist", action="store_true")
    a = ap.parse_args()
    game = a.game
    os.makedirs("/private/tmp/claude-501/online", exist_ok=True)
    lock = open("/private/tmp/claude-501/online/run.lock", "w")
    fcntl.flock(lock, fcntl.LOCK_EX)
    out = Path(a.out or f"/private/tmp/claude-501/online/two-{game}-{a.join}")
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    port = screens.free_port()
    screens.ROOT = ROOT
    exe_dir = ROOT / BUILD
    import subprocess
    server = subprocess.Popen([str(exe_dir / "online_mock_server"), "--port", str(port)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                              start_new_session=True)
    if not server.stdout.readline().startswith("port "):
        print("FAIL the room directory's server did not start")
        return 1
    players = {"A": Player(game, out / "a", "Kevin"), "B": Player(game, out / "b", "Mark")}
    # A's list holds the server (so it can host there); B's holds only the PS2 server: it joins by the address it is told
    # The names are set in the file (the keyboard flow of naming is covered by tools/online_screens.py's tour); A's list holds the server
    (out / "a" / "card" / "online.txt").write_text(f"username=Kevin\nserver=Test server|127.0.0.1|{port}\n")
    (out / "b" / "card" / "online.txt").write_text("username=Mark\n")
    results = []

    def check(step, ok, evidence):
        results.append((step, ok, evidence))

    def found(who, pattern):
        m = re.search(pattern, players[who].log())
        return m.group(0) if m else None

    try:
        for who in players:
            players[who].start(game, {})
        for who in players:
            ai_scenario.to_title_menu(players[who].run)
        play(players, keys("A", "Down") + [("A", "wait", 1)] + keys("A", "E") + [("A", "wait", 3)])
        play(players, keys("B", "Down") + [("B", "wait", 1)] + keys("B", "E") + [("B", "wait", 3)])

        # A hosts: the host page's rows (Server, Room name, Scenario, Difficulty, [Game mode,] Players, rule set, four numbers, options, Open the room)
        host = to_button("A", 1, 0) + keys("A", "E") + [("A", "wait", 2), ("A", "snap", "host-page")]
        host = [("A", "wait", 2), ("A", "snap", "browser")] + host
        host += keys("A", "Down", "Down", "Right", "Right")                 # Scenario: two on from the first
        host += keys("A", "Down", "Right", "Right", "Right")                # Difficulty: Custom
        if game == "file1":
            host += keys("A", "Down")                                       # Game mode left alone
        host += keys("A", "Down", "Right")                                  # Players: three
        host += keys("A", "Down")                                           # the rule set row, left as it is
        host += keys("A", "Down", "Right", "Right")                         # virus rise x2
        host += keys("A", "Down", "Left", "Left")                           # bite x0
        host += keys("A", "Down", "Right")                                  # damage x1.5
        host += keys("A", "Down", "Right", "Right")                         # timer x2
        host += [("A", "wait", 1), ("A", "snap", "host-custom")]
        host += keys("A", *(["Down"] * (4 if game == "file2" else 2)))      # to Open the room
        host += keys("A", "E") + [("A", "wait", 4), ("A", "snap", "room-made")]
        play(players, host)
        made = found("A", r"online: room made: .*")
        check("A hosts a room with the Custom difficulty and non-default numbers", made is not None and "difficulty 4" in made and "rules v4,b0,d3,t4" in made,
              made or "no 'room made' line in A's log")
        address = f"127.0.0.1:{port}"
        what = address if a.join == "address" else room_code("127.0.0.1", port)

        # B joins by the address (or the room code)
        join = [("B", "wait", 2), ("B", "snap", "browser")] + to_button("B", 1, 1) + keys("B", "E") + [("B", "wait", 1), ("B", "snap", "join-entry")]
        typing, cursor = typed("B", what)
        join += typing + [("B", "key", s[1]) for s in screens.to_ok(cursor)] + [("B", "wait", 3), ("B", "snap", "join-added")]
        # the server's rooms are loaded; the room is the row after the server's
        join += to_button("B", 3, 0)[:-8] + keys("B", "Down") + [("B", "wait", 2), ("B", "snap", "join-room-row")]   # row 2 the PS2 server, 3 the one just added, 4 its room
        join += keys("B", "E") + [("B", "wait", 4), ("B", "snap", "room-joined")]
        play(players, join)
        joined = found("B", r"online: room entered: .*")
        check(f"B joins by {a.join} ({what})", joined is not None, joined or "no 'room entered' line in B's log")
        a_sees = found("A", r"online: room changed: .*players \[Kevin, Mark\].*")
        b_sees = found("B", r"online: room entered: .*players \[Kevin, Mark\].*") or found("B", r"online: room changed: .*players \[Kevin, Mark\].*")
        check("A sees B in the room", a_sees is not None, a_sees or "A never logged a room with both players")
        check("B sees A in the room", b_sees is not None, b_sees or "B never logged a room with both players")
        rules_b = found("B", r"online: room (entered|changed): .*rules v4,b0,d3,t4 = .*")
        check("B sees the host's rules (multipliers logged)", rules_b is not None, rules_b or "no line with the host's rules in B's log")

        # The waiting room: B ready and votes, both chat, A locks, A starts
        play(players, keys("B", "Down", "Down", "E") + [("B", "wait", 2)])              # Ready (row 2 for a joiner)
        play(players, keys("B", "Down", "Right") + [("B", "wait", 2), ("B", "snap", "b-voted")])   # Vote
        play(players, keys("B", "Up", "Up", "Up") + keys("B", "Down", "E") + [("B", "wait", 1)])   # Say something
        say_b, cursor = typed("B", "hello from B")
        play(players, say_b + [("B", "key", s[1]) for s in screens.to_ok(cursor)] + [("B", "wait", 2)])
        play(players, keys("A", "Down", "E") + [("A", "wait", 1)])
        say_a, cursor = typed("A", "hello from A")
        play(players, say_a + [("A", "key", s[1]) for s in screens.to_ok(cursor)] + [("A", "wait", 2), ("A", "snap", "a-chatted")])
        check("chat from A reaches B", found("B", r"online: chat Kevin: hello from A") is not None, found("B", r"online: chat Kevin: hello from A") or "not in B's log")
        check("chat from B reaches A", found("A", r"online: chat Mark: hello from B") is not None, found("A", r"online: chat Mark: hello from B") or "not in A's log")
        ready_a = found("A", r"online: waiting room: ready \[Mark\].*")
        check("the ready mark shows on A", ready_a is not None, ready_a or "no 'ready [Mark]' line in A's log")
        play(players, keys("A", "Down", "Down", "Down", "Down", "Down") + keys("A", "E") + [("A", "wait", 2), ("A", "snap", "a-locked")])   # Lock (row 6 from Say)
        locked = found("B", r"online: waiting room: .*map locked")
        check("A locks the map and B is told", locked is not None, locked or "no 'map locked' line in B's log")
        voted = found("A", r"online: waiting room: ready .*votes \[Mark=\d+\].*")
        check("B's vote reaches A", voted is not None, voted or "no vote line in A's log")
        play(players, keys("A", "Up", "Up", "Up", "Up", "Up", "Up") + keys("A", "E") + [("A", "wait", 4), ("A", "snap", "a-started"), ("B", "snap", "b-started")])
        start_a = found("A", r"online: the scenario starts: .*")
        start_b = found("B", r"online: the scenario starts: .*")
        rules_start_b = found("B", r"online: the room's rules arrived: .*")
        rules_start_a = found("A", r"online: the room's rules arrived: .*")
        same = start_a is not None and start_a == start_b and rules_start_a is not None and rules_start_a == rules_start_b and "seed" in start_a
        check("A starts; both receive the same scenario, rules and seed", same, f"A: {start_a} {rules_start_a} / B: {start_b} {rules_start_b}")
    finally:
        for who in players:
            players[who].quit()
        server.terminate()

    lines = [f"- {'PASS' if ok else 'FAIL'}: {step}: {evidence}" for step, ok, evidence in results]
    print("\n".join(lines))
    print("pictures:", out / "a" / "shots", out / "b" / "shots")
    if a.write_checklist:
        path = ROOT / "docs" / "research" / "online-checklist.md"
        with open(path, "a") as f:
            f.write(f"\n### Two games on this machine, {game}, join by {a.join} ({time.strftime('%Y-%m-%d %H:%M')})\n\nPictures: {out}/a/shots and {out}/b/shots.\n\n" + "\n".join(lines) + "\n")
    return 0 if all(ok for _, ok, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
