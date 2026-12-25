#!/usr/bin/env python3
"""The automated playthrough test: starts a game with no window and no sound, takes it into a scenario (and a room), plays it with random or
scripted input, and says whether it passed.

    playtest.py list [--game file1|file2] [--rooms] [--quick] [--seconds N]   the run list, one run a line, on standard output
    playtest.py run GAME SCENARIO [options]                              one run
    playtest.py all LIST.tsv --out DIR [--game G] [--only TEXT] [--resume]   every run of a list, one game at a time
    playtest.py missed DIR                                               a list of room runs for the rooms the tours in DIR did not reach
    playtest.py sheet DIR                                                the picture sheets and report.md of DIR made again

GAME is file1 or file2. A run needs only that game's disc (local.json, or $FILE1_DISC / $FILE2_DISC); `all` skips the runs of a game whose
disc or program is not there and says so. SCENARIO is the scenario's number (config/file3.toml lists the eleven): File 1's are 1, 2, 28,
35 and 41, File 2's are 20, 40, 10, 26, 15 and 6. A number is not a place in the select: `run file2 1` is refused, because scenario 1 is
File 1's and File 2's disc has no scripts for it (started anyway, File 2 runs a script pointer that was never set and stops).

Options of `run` (the columns of a list line are the same words):
  --kind play     from the scenario's start (or --room), input for --seconds
         tour     every room a door leads to, --stay seconds in each: the game is asked for its own room change to each in turn, as
                  a door asks, so no door has to be unlocked (--room-wait: seconds a room gets to come up)
         force    the player's action numbers set one after another (--player A-B, hexadecimal; --per seconds each). Actions that
                  carry on from something the game sets up first (a door, a lift, an item, a spot to walk to) are left out and said
  --room N        start in room N. --warp start: the scenario's opening records say that room (a small patch, built from the disc).
                  --warp jump: the game's own room change, asked for once play has started. The default (auto) is start when the
                  scenario has such records and jump when it has none (four scenarios have none).
  --seed N        random input from this seed (default 1; the same seed gives the same presses). --steps FILE: scripted input instead.
  --seconds N     how long the play lasts on the clock (default 120). --limit N: the whole run's time limit (default 600); the game is
                  stopped when it runs out.
  --classic       the Classic pass: the scenario is started with the "Classic (PS2)" row on (the Original gate, src/original.h), so the
                  untouched game is what is played; the run checks the gate came on
  --mortal        do not refill the player's health (by default it is refilled so a run is not ended by a death)
  --out DIR --build DIR --scale N

What a run can end as: PASS; CRASH (the program ended or said "fatal"); HANG (the game's frame counter stopped, or no answer, or the time
limit ran out); STUCK (the menus did not lead into the scenario, the wrong scenario or room came up, a room did not come up, or play did not
come back); MISSING (the log names a file the disc does not have). A forced-action run that fails ends as FORCED: no player presses
led to the action, so a person has to look before it is called a fault of the game or the port.
Each run's folder holds game.log, shots/, sheet.png (the pictures on one page) and result.json; `all` writes report.md and report.tsv.

Nothing here starts a game unless `run` or `all` is called. Wrap those in the shared game slot:
    python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 -- python3 tools/playtest.py all tests/playtest/runlist.tsv --out DIR
"""
import argparse
import json
import os
import random
import re
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
os.environ.setdefault("PS2_RUNTIME_DIR", str(ROOT / "ps2-native-runtime"))       # (tools/bh_archive.py finds its disc reader there)
sys.path.insert(0, str(ROOT / "tools"))

GAMES = ("file1", "file2")
# Where each game keeps what a run reads. The records' fields are src/partner_ai.cpp's Layout; the frame counter is tools/replay_run.py's;
# `game` is the game task's state (the decompilation's gGame), and the room is a field of its settings record (gOptions, 0x1C before it).
MEMORY = {"file1": dict(player=0x476DD0, hp=0x544, room=0x3065AC, frames=0x23BA98, game=0x48BF60,
                        offline_rooms=0x84E2B0),
          "file2": dict(player=0x47BD30, hp=0x540, room=0x3137BC, frames=0x24ACA0, game=0x4912A0,
                        offline_rooms=0x805850)}
# The settings record's fields, from the room's (include/options.h: the change asked for at 0x18, the scenario 0x1A, the room 0x1C,
# the scenario and room to change to 0x20 and 0x22), and the game state's (include/game.h: the door to arrive at 0x35, how 0x37)
CHANGE_ASKED, STAGE, NEXT_STAGE, NEXT_ROOM = -4, -2, 4, 6
ARRIVAL_DOOR, ARRIVAL_KIND = 0x35, 0x37
ARRIVE_BY_DOOR = 1
# What the scenario's offline script has for each room (the decompilation's gPartnerRooms, include/sgl.h: 0xA4 bytes a room, the
# room's table of script routines at 0x94). The game starts the player's script thread from that table on entering a room
# (Script_RunOwnRoomThread). A room the script has nothing for has no table: entering it runs a script from address 0 and the game
# stops ("call to ...: no code there"), on the PS2 as here. Its doors never lead a player there, so the tool does not either.
OFFLINE_ROOM_SIZE, OFFLINE_ROOM_ROUTINES = 0xA4, 0x94
# The game state's first byte is the phase of the game task (room_change/game_phases.h): only the playing phase answers a room change;
# a scripted scene (phase 4) does not, and the tasks alone do not tell it from play in File 2
PHASE_PLAYING = 2
# The phases a scenario ends in (game_phases.h): 12 when the game ends it, 13 its results screen, which waits for the player's OK.
# The game ends it when the player's character collapses (the game state's byte 0xA7, set as the character falls: ScenarioEnd_Countdown
# fades out for 80 frames and ends the scenario) or when the scenario is done. Health refilled on each look does not stop every death:
# a hit or a hold between two looks can take all of it. Seen in File 1's Decisions, Decisions tour (rooms 86 and 88, after 13 minutes):
# the results said YOU DIED, the game showed no task of its own (the results run without the game's frame jobs) and waited for OK.
PHASE_SCENARIO_END, PHASE_RESULTS = 12, 13
CHARACTER_OUT = 0xA7
# The longest the player's being free is waited for before a room change is asked for anyway (End of the Road's opening lasts 70 s)
SCENE_WAIT = 120
POSITION = 0x38          # three floats: x, y, z
ACTION = 0x08            # four bytes: what the record is doing (the class of routine, the action's number, two more)
# src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/force_actions.py (CC0): an action of our own player is forced by storing
# (1, number, 0, 0) there. Class 1 is the player's table of 226 routines (the decompilation's jtbl_006DED10, the same numbers in both
# games; read from each game's memory in a run). An enemy's record reads tables of its own type, each of another length, so the
# player's numbers are not forced on enemies: most would name no routine of theirs.
ACTION_CLASS = 1
PLAYER_ACTIONS = 226
# Actions that carry on from what the code that starts them has set up. Forced bare they act on whatever was left there: File 1's 0x17
# (walk to the door's spot and go through) asked for a room change with no room named, and the room script then ran an instruction
# that has no routine ("call to 00000000"). The original game would do the same, so these are left out.
NEEDS_SETUP = {0x0F: "a lift to step into", 0x10: "a lift to step into", 0x12: "a spot to walk to", 0x13: "a spot to walk to",
               0x14: "a spot to walk to", 0x16: "an item to pick up", 0x17: "a door to go through", 0x18: "a door to go through",
               0x1A: "an item to pick up", 0x1B: "a door to go through", 0x1D: "a door to push"}
# The record the menus fill in and a new game is set up from (the decompilation's BootInfo, include/boot_info.h, the same first
# bytes in both games): byte 3 is the scenario's number and byte 6 its place on the scenario select's wheel. The select writes both as
# it is confirmed (title.c run_scenario_step, title_f2.c) and game setup copies the number to the stage (game_setup.c). Measured in runs.
BOOT_INFO = {"file1": 0x2F88B0, "file2": 0x308070}
BOOT_SCENARIO, BOOT_WHEEL_PLACE = 3, 6
# Each game's scenarios by their place on the wheel (the pairs of the decompilation's D_00358EE8). The wheel is not in story order.
WHEEL = {"file1": (1, 35, 28, 2, 41), "file2": (20, 40, 10, 26, 15, 6)}
VERDICTS = ("PASS", "MISSING", "STUCK", "HANG", "CRASH")          # least to most serious
KNOWN_LINES = ROOT / "tests" / "playtest" / "known_log_lines.txt"
MOST_TOUR_PARTS = 6      # the runs `all` gives one tour: a new one each time the game ends in a room


class Stopped(Exception):
    """The run cannot go on: (verdict, what happened)"""

    def __init__(self, verdict, reason):
        super().__init__(reason)
        self.verdict, self.reason = verdict, reason


class Ended(Exception):
    """The game ended the scenario by itself (the player died, or the scenario was done): no fault, but play cannot go on (`reason`)"""

    def __init__(self, reason):
        super().__init__(reason)
        self.reason = reason


# ---------------------------------------------------------------------------------------------------------------------------------------
# Input: random (by seed) and scripted. An action is a list of (control line, seconds to wait after it).

MOVES = ("W", "W", "W", "W", "A", "D", "S")
HOLDS = (0.3, 0.7, 1.0, 2.5, 5.0)


def random_actions(seed):
    """An endless series of actions from a seed. The mix (mostly moving, often the action button, now and then the ad-lib, the pause, an
    attack with the weapon ready, the status screen) follows the upstream port's random runs.
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/rnd.py (CC0); the keys are this port's default bindings (src/controls.cpp)"""
    r = random.Random(seed)
    while True:
        k = r.random()
        if k < 0.62:
            move, hold = r.choice(MOVES), r.choice(HOLDS)
            keys = f"Left_Shift+{move}" if r.random() < 0.35 else move
            yield [(f"key {keys} {hold}", hold + r.choice((0.1, 0.5, 1.5)))]
        elif k < 0.85:
            yield [("key E 0.3", r.choice((0.5, 1.2, 2.0)))]
        elif k < 0.90:
            yield [("key Space 0.3", 1.0)]
        elif k < 0.92:
            yield [("key Escape 0.3", 1.2), ("key Down 0.3", 0.7), ("key Escape 0.3", 1.2)]          # the pause menu, and out of it
        elif k < 0.96:
            yield [("key Q 2.0", 1.0), ("key E 0.3", 1.5)]                                         # ready the weapon, attack
        else:
            yield [("key Tab 0.3", 1.3), ("key Down 0.3", 0.7), ("key Right 0.3", 0.7), ("key Tab 0.3", 1.3)]      # the status screen


def scripted_actions(text):
    """The actions of a steps file, one a line:
        key NAMES [HOLD] [WAIT]     a key press (names as bindings.txt has them, + between keys held together, _ for a space)
        stick X Y [HOLD] [WAIT]     the left stick
        wait SECONDS
        snap NAME                   a picture
        put X Z [Y]                 the player put at that place
        poke ADDRESS VALUE [BYTES]  a store into the game's memory (hexadecimal)
        raw COMMAND...              any line of the runtime's --control
    Blank lines and lines starting with # are skipped."""
    actions = []
    for number, line in enumerate(text.splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        verb, rest = words[0], words[1:]
        try:
            if verb == "key":
                hold = float(rest[1]) if len(rest) > 1 else 0.3
                actions.append([(f"key {rest[0]} {hold}", hold + (float(rest[2]) if len(rest) > 2 else 0.5))])
            elif verb == "stick":
                hold = float(rest[2]) if len(rest) > 2 else 0.5
                actions.append([(f"stick {float(rest[0])} {float(rest[1])} {hold}", hold + (float(rest[3]) if len(rest) > 3 else 0.2))])
            elif verb == "wait":
                actions.append([("", float(rest[0]))])
            elif verb == "snap":
                actions.append([(f"snap {rest[0]}", 1.0)])
            elif verb == "put":
                actions.append([("put " + " ".join(str(float(v)) for v in rest[:3]), 0.5)])
            elif verb == "poke":
                actions.append([(f"poke {int(rest[0], 16):x} {int(rest[1], 16):x} {int(rest[2]) if len(rest) > 2 else 4}", 0.2)])
            elif verb == "raw" and rest:
                actions.append([(" ".join(rest), 0.5)])
            else:
                raise ValueError("no such step")
        except (IndexError, ValueError) as error:
            raise ValueError(f"steps line {number} ({line.strip()!r}): {error}") from None
    return actions


# ---------------------------------------------------------------------------------------------------------------------------------------
# The log

FATAL = re.compile(r"\bfatal: (.*)")
NOT_FOUND = re.compile(r"(cdvd search file: .* not found|\b(?:cannot open|no such file|missing file)\b.*)", re.I)
NOT_DONE = re.compile(r"\[ps2\] (.*(?:not done|isn't one of|unknown).*)")


def known_lines(path=KNOWN_LINES):
    """The log lines known to be harmless (regular expressions, one a line): lines the original game also causes, each with its reason"""
    if not Path(path).exists():
        return []
    return [re.compile(line.split("\t")[0]) for line in Path(path).read_text().splitlines() if line.strip() and not line.startswith("#")]


def read_log(text, known=()):
    """What a game's log says went wrong: {"fatal": [...], "missing": [...], "notes": [...]}, each line once, the known harmless ones left out"""
    found = {"fatal": [], "missing": [], "notes": []}
    for line in text.splitlines():
        if any(k.search(line) for k in known):
            continue
        for key, pattern in (("fatal", FATAL), ("missing", NOT_FOUND), ("notes", NOT_DONE)):
            m = pattern.search(line)
            if m:
                if m.group(1) not in found[key]:
                    found[key].append(m.group(1))
                break
    return found


def verdict_of(problems):
    """The most serious verdict of a run's problems [(verdict, text)]; PASS when there are none"""
    return max((p[0] for p in problems), key=VERDICTS.index, default="PASS")


# ---------------------------------------------------------------------------------------------------------------------------------------
# The game

class Game:
    """One game, no window, no sound, driven through the runtime's --control FIFO. Its process group is ended when `limit` seconds are up."""

    def __init__(self, game, folder, build, limit, scale=1, patches=(), options=()):
        self.game, self.folder = game, Path(folder)
        self.fifo, self.log = self.folder / "c", self.folder / "game.log"
        self.timed_out, self._read, self._text = False, 0, ""
        shutil.rmtree(self.folder, ignore_errors=True)
        (self.folder / "card").mkdir(parents=True)
        (self.folder / "shots").mkdir()
        (self.folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{line}\n" for line in options))
        command = [str(Path(build) / f"biohazard-{game}"), "--disc", disc_of(game), "--headless", "--mute", "--scale", str(scale), "--fps",
                   "--run-seconds", str(int(limit) + 60), "--control", str(self.fifo), "--snapshots", str(self.folder / "shots"),
                   "--memcards", str(self.folder / "card"), "--settings", str(self.folder / "card")]
        for patch in patches:
            command += ["--patch", str(patch)]
        with open(self.log, "w") as log:
            self.process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        self._timer = threading.Timer(limit, self._time_up)
        self._timer.daemon = True
        self._timer.start()
        for _ in range(600):
            if self.fifo.exists():
                return
            if self.process.poll() is not None:
                break
            time.sleep(0.1)
        self.quit()
        raise Stopped("CRASH", "the game did not start (no control FIFO); see game.log")

    def _time_up(self):
        self.timed_out = True
        self.kill()

    def alive(self):
        return self.process.poll() is None

    def send(self, line):
        if not line:
            return
        for _ in range(40):          # (the FIFO has no reader for a moment between two lines, and for good once the game has ended)
            try:
                fd = os.open(self.fifo, os.O_WRONLY | os.O_NONBLOCK)
                os.write(fd, (line + "\n").encode())
                os.close(fd)
                return
            except OSError:
                if not self.alive():
                    break
                time.sleep(0.05)
        if not self.alive():
            raise Stopped("HANG" if self.timed_out else "CRASH", "the game ended" + (" (time limit)" if self.timed_out else ""))
        raise Stopped("HANG", "the game stopped reading its control FIFO")

    def key(self, keys, hold=0.3, wait=0.0):
        self.send(f"key {keys.replace(' ', '_')} {hold}")
        time.sleep(hold + 0.35 + wait)

    def _new_log(self):
        with open(self.log, "rb") as f:
            f.seek(self._read)
            data = f.read()
        self._read += len(data)
        return data.decode(errors="replace")

    def peek(self, address, words=1):
        self._text = self._text[-400:] + self._new_log()
        mark = len(self._text)
        self.send(f"peek {address:x} {words}")
        tag = f"peek {address:08x}:"
        for _ in range(100):
            time.sleep(0.05)
            self._text += self._new_log()
            at = self._text.find(tag, mark)
            if at >= 0 and "\n" in self._text[at:]:
                return [int(w, 16) for w in self._text[at + len(tag):].split("\n")[0].split()]
            if not self.alive():
                break
        if not self.alive():
            raise Stopped("HANG" if self.timed_out else "CRASH", "the game ended" + (" (time limit)" if self.timed_out else ""))
        raise Stopped("HANG", f"no answer to peek {address:x} in 5 s")

    def kill(self):
        if self.alive():
            try:
                os.killpg(self.process.pid, signal.SIGKILL)          # (this run's own process group)
            except ProcessLookupError:
                pass

    def quit(self):
        self._timer.cancel()
        if self.alive():
            try:
                self.send("quit")
            except Stopped:
                pass
            try:
                self.process.wait(10)
            except subprocess.TimeoutExpired:
                self.kill()
        self.process.wait()
        return self.process.returncode


def disc_of(game):
    return os.environ.get(f"{game.upper()}_DISC") or json.loads((ROOT / "local.json").read_text()).get(game, "")


def can_run(game, build):
    """None, or why this game cannot be run here"""
    program = Path(build) / f"biohazard-{game}"
    if not program.exists():
        return f"{program} is not built"
    try:
        disc = disc_of(game)
    except (OSError, ValueError):
        disc = ""
    if not disc or not Path(disc).exists():
        return f"no {game} disc (local.json or ${game.upper()}_DISC)"
    return None


# ---------------------------------------------------------------------------------------------------------------------------------------
# Reading and writing the game's memory (a `game` here is anything with peek and send: the tests use a stand-in)

def floats(game, address, count):
    return [struct.unpack("<f", struct.pack("<I", w))[0] for w in game.peek(address, count)]


def float_hex(value):
    return f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}"


def state(game):
    """Where the game is: the scenario and room it says, the player's place and health, the game's frame counter"""
    m = MEMORY[game.game]
    stage = game.peek(m["room"] + CHANGE_ASKED)[0] >> 16          # (the word holds the change asked for and the scenario)
    room = game.peek(m["room"])[0] & 0xFF
    x, y, z = floats(game, m["player"] + POSITION, 3)
    hp = game.peek(m["player"] + m["hp"])[0]
    signed = lambda v: v - 0x10000 if v & 0x8000 else v          # noqa: E731
    return {"scenario": stage, "room": room, "x": round(x, 1), "y": round(y, 1), "z": round(z, 1), "hp": signed(hp & 0xFFFF),
            "hp_max": signed(hp >> 16), "frames": game.peek(m["frames"])[0]}


def put_player(game, x, z, y=None):
    at = MEMORY[game.game]["player"] + POSITION
    game.send(f"poke {at:x} {float_hex(x)}")
    game.send(f"poke {at + 8:x} {float_hex(z)}")
    if y is not None:
        game.send(f"poke {at + 4:x} {float_hex(y)}")


def jump(game, scenario, room, door):
    """Asks the game for its own room change, as its doors do when the player goes through one (the decompilation's door_zones.c): the
    room to load and the door of it to arrive at are stored where a door stores them, then the request the playing phase answers
    (GamePhase_Playing: it closes the menus and runs the change-room phase). No door has to be unlocked and the player need not be near
    one. The game answers only in play."""
    m = MEMORY[game.game]
    game.send(f"poke {m['game'] + ARRIVAL_DOOR:x} {door:x} 1")
    game.send(f"poke {m['game'] + ARRIVAL_KIND:x} {ARRIVE_BY_DOOR:x} 1")
    game.send(f"poke {m['room'] + NEXT_STAGE:x} {scenario:x} 2")
    game.send(f"poke {m['room'] + NEXT_ROOM:x} {room:x} 2")
    game.send(f"poke {m['room'] + CHANGE_ASKED:x} 1 1")


def playable_offline(game, room):
    """Whether the scenario's offline script has routines for `room` (see OFFLINE_ROOM_ROUTINES): asked of a game in play"""
    return game.peek(MEMORY[game.game]["offline_rooms"] + room * OFFLINE_ROOM_SIZE + OFFLINE_ROOM_ROUTINES)[0] != 0


def refill_health(game, now):
    if 0 < now["hp_max"] and now["hp"] < now["hp_max"]:
        m = MEMORY[game.game]
        game.send(f"poke {m['player'] + m['hp']:x} {now['hp_max']:x} 2")


def force_action(game, record, number):
    game.send(f"poke {record + ACTION:x} {ACTION_CLASS | number << 8:x}")


def action_of(game, record):
    return list(struct.pack("<I", game.peek(record + ACTION)[0]))


def do(game, action, sleep=time.sleep):
    for line, wait in action:
        if line.startswith("put "):
            x, z, *y = (float(v) for v in line.split()[1:])
            put_player(game, x, z, y[0] if y else None)
        else:
            game.send(line)
        sleep(wait)


# ---------------------------------------------------------------------------------------------------------------------------------------
# The parts of a run. Each takes the game, the run's settings and `note` (a function taking a line for the run's own log); `sleep` and
# `clock` can be replaced (the tests run these against a stand-in game with no waiting).

class Watch:
    """Keeps an eye on the game between actions: the frame counter must move (HANG), play must come back (STUCK), health is refilled.
    A scenario the game ends by itself (scenario_ended) stops the run with Ended: its results screen is not play that fails to come back."""

    def __init__(self, game, in_play, nudge, note, mortal=False, hang=20.0, stuck=90.0, clock=time.time):
        self.game, self.in_play, self.nudge, self.note, self.mortal = game, in_play, nudge, note, mortal
        self.hang, self.stuck, self.clock = hang, stuck, clock
        self.frames, self.moved, self.played = None, clock(), clock()
        self.rooms, self.samples, self.playing, self.nudges = [], [], False, 0

    def look(self):
        now = state(self.game)
        t = self.clock()
        if now["frames"] != self.frames:
            self.frames, self.moved = now["frames"], t
        elif t - self.moved > self.hang:
            raise Stopped("HANG", f"the game's frame counter stood at {now['frames']} for {self.hang:.0f} s (room {now['room']})")
        ended = scenario_ended(self.game)
        if ended:
            raise Ended(f"{ended} in room {now['room']}: the game ended the scenario and showed its results, which wait for the player's OK, "
                        "so the run ends there")
        self.playing = bool(self.in_play(self.game))
        if self.playing:
            self.played, self.nudges = t, 0
            if not self.mortal:
                refill_health(self.game, now)
        elif t - self.played > self.stuck:
            raise Stopped("STUCK", f"play did not come back for {self.stuck:.0f} s (room {now['room']})")
        else:
            self.nudge(self.game, self.nudges)
            self.nudges += 1
        if not self.rooms or self.rooms[-1] != now["room"]:
            self.rooms.append(now["room"])
            self.note(f"room {now['room']}")
        self.samples.append(now)
        return now


def play_for(game, watch, actions, seconds, snap_every, name="play", sleep=time.sleep, clock=time.time):
    """Input for `seconds`, a picture every `snap_every`; returns how many actions were done"""
    start, shot, done = clock(), 0, 0
    for action in actions:
        if clock() - start >= seconds:
            break
        now = watch.look()
        if (clock() - start) // snap_every >= shot:
            game.send(f"snap {name}_{shot:02d}_room{now['room']}")
            shot += 1
        do(game, action, sleep)
        done += 1
    return done


def wait_until(watch, done, seconds, sleep=time.sleep, clock=time.time, every=1.0):
    """Looks at the game every `every` seconds until `done(what the look gave)` or `seconds` are up; the last look"""
    start = clock()
    while True:
        now = watch.look()
        if done(now) or clock() - start >= seconds:
            return now
        sleep(every)


def scenario_ended(game):
    """What ended the scenario when the game is in its scenario-end or results phase: "the player's character collapsed" or "the scenario
    was done"; None in any other phase"""
    m = MEMORY[game.game]
    if game.peek(m["game"])[0] & 0xFF not in (PHASE_SCENARIO_END, PHASE_RESULTS):
        return None
    out = game.peek(m["game"] + (CHARACTER_OUT & ~3))[0] >> 8 * (CHARACTER_OUT & 3) & 0xFF
    return "the player's character collapsed" if out else "the scenario was done"


def free_to_leave(game):
    """The game is in its playing phase and the player stands, turns, walks or runs (actions 0 to 8 of class 1): what a door needs
    before it lets the player through. In a scripted scene, or with the player held, hurt or busy, a room change would cut it short."""
    m = MEMORY[game.game]
    kind, number = action_of(game, m["player"])[:2]
    return game.peek(m["game"])[0] & 0xFF == PHASE_PLAYING and kind == ACTION_CLASS and number <= 8


def go_to_room(game, watch, scenario, room, door, wait, sleep=time.sleep, clock=time.time):
    """The game's own room change to `room`, arriving at its door `door` (jump), asked for once the player could use a door
    (free_to_leave); the room the game then says. None, with nothing asked, when the offline script has nothing for the room
    (playable_offline: its tables are filled in by the time the player is free, not at a scenario's first frames).
    A cutscene on the way is the Watch's to skip. `wait`: how long the room gets to load and play to come back."""
    wait_until(watch, lambda now: watch.playing and free_to_leave(game), SCENE_WAIT, sleep, clock)
    if not playable_offline(game, room):
        return None
    jump(game, scenario, room, door)
    return wait_until(watch, lambda now: now["room"] == room and watch.playing, wait, sleep, clock)["room"]


def tour(game, watch, scenario, arrivals, actions, stay, wait, note, budget, progress=None, sleep=time.sleep, clock=time.time):
    """Every room of `arrivals` {room: a door of it to arrive at}, in order: the game is asked for its own room change to each, the room
    it then says is read, and `stay` seconds are played there. Returns (rooms seen, rooms that did not come up).
    A room the offline script has nothing for is not entered (playable_offline).
    `progress` is kept up to date for a tour that is stopped on the way: "seen" (rooms in it at the start are not visited again),
    "failed", "unscripted", and "at", the room being entered or played (None between rooms).
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/rooms.py (CC0): the method (each room in turn, stay, seen and bad)"""
    start = clock()
    progress = progress if progress is not None else {}
    seen, failed, unscripted = progress.setdefault("seen", set()), progress.setdefault("failed", []), progress.setdefault("unscripted", [])
    progress["at"] = current = watch.look()["room"]
    if current not in seen:
        seen.add(current)
        play_for(game, watch, actions, stay, stay, f"room{current:02d}", sleep, clock)
    for room in sorted(arrivals):
        progress["at"] = None
        if clock() - start >= budget:
            break
        if room in seen:
            continue
        progress["at"] = room
        after = go_to_room(game, watch, scenario, room, arrivals[room], wait, sleep, clock)
        if after is None:
            unscripted.append(room)
            note(f"room {room} left out: the offline script has no routines for it")
            continue
        if after != room:
            failed.append(room)
            note(f"room {room} did not come up (the game says room {after})")
            continue
        seen.add(room)
        play_for(game, watch, actions, stay, stay, f"room{room:02d}", sleep, clock)
    progress["at"] = None
    return seen, failed


def forceable(numbers):
    """The numbers that can be forced on the player, and those left out with why: [numbers], [(number, why)]"""
    left_out = [(n, "the player's table has no such action" if n >= PLAYER_ACTIONS else f"it needs {NEEDS_SETUP[n]}")
                for n in numbers if n >= PLAYER_ACTIONS or n in NEEDS_SETUP]
    return [n for n in numbers if n < PLAYER_ACTIONS and n not in NEEDS_SETUP], left_out


def force_actions(game, watch, numbers, per, note, sleep=time.sleep):
    """Each action number of `numbers` that can be forced (forceable) stored in turn in the player's record, `per` seconds each; what
    the record's action was afterwards is noted. Returns the numbers done."""
    record = MEMORY[game.game]["player"]
    numbers, left_out = forceable(numbers)
    for number, why in left_out:
        note(f"player action {number:02X} left out: {why}")
    for number in numbers:
        watch.look()
        force_action(game, record, number)
        note(f"player action {number:02X} forced")
        game.send(f"snap force_{number:02X}")
        sleep(per)
        note(f"player action {number:02X}: ended as {action_of(game, record)}")
    return numbers


# ---------------------------------------------------------------------------------------------------------------------------------------
# Into a scenario (the menus), with what is measured kept apart from what is not

CLASSIC_OPTION = "Difficulty: Classic (PS2) = On"
CLASSIC_LOG = "[original] the untouched game is on for this scenario"          # (src/original.cpp says so as the gate comes on)
# The presses from the title menu to the difficulty box, the scenario select's confirm third from the end of each (measured: a picture
# after each press). File 1: SINGLE PLAY, SCENARIO, the select's confirm, the character. File 2: SINGLE PLAY, new game, Right to Wild
# Things (a new card's cursor is on Training Ground), the select's confirm, the character, the two partners.
TO_SELECT = {"file1": [("E", 3), ("E", 4), ("E", 3)], "file2": [("E", 4), ("E", 6), ("Right", 3), ("E", 4)]}
TO_DIFFICULTY = {"file1": [("E", 3)], "file2": [("E", 4), ("E", 4), ("E", 3)]}
# The difficulty box opens with its cursor on Normal. A normal run confirms it (File 2: Up to Easy first, as the earlier runs did), and
# the last press skips the opening.
START = {"file1": [("E", 3), ("E", 10)], "file2": [("Up", 1), ("E", 10)]}
# Training Ground has no difficulty box: its game starts from the second partner's confirm (the decompilation's lists_f2.c: the
# wheel's first place leaves the select there). The port's Custom page hangs under that box, so the Classic gate cannot be switched
# on for it, by the tool or by a player.
NO_DIFFICULTY_BOX = {("file2", 20)}
# The Classic pass: the gate comes on only for a scenario started from the Custom page of the difficulty box (src/native_settings.cpp).
# From Normal, Down goes to Hard, Very Hard, then the port's Custom box (a fourth Down does nothing there); confirm opens its page and
# START (Tab) plays. The run looks for CLASSIC_LOG and ends as STUCK when the gate did not come on.
CLASSIC_START = [("Down", 0.6)] * 4 + [("E", 2), ("Tab", 10)]


def not_its_scenario(game, scenario):
    """None, or why `game` cannot start scenario number `scenario`: it is not one of that game's own (config/file3.toml)"""
    own = [(number, title) for source, number, title in scenarios() if source == game]
    if any(number == scenario for number, _ in own):
        return None
    other = [f" (it is {source}'s {title})" for source, number, title in scenarios() if number == scenario]
    return (f"{game} has no scenario {scenario}{other[0] if other else ''}: its scenarios are "
            + ", ".join(f"{number} {title}" for number, title in own))


def choose_scenario(game, scenario):
    """A step for the menus: the scenario the select just confirmed is replaced in the boot record, with its place on the wheel"""
    at = BOOT_INFO[game]

    def step(run):
        run.send(f"poke {at + BOOT_SCENARIO:x} {scenario:x} 1")
        run.send(f"poke {at + BOOT_WHEEL_PLACE:x} {WHEEL[game].index(scenario):x} 1")
        time.sleep(0.5)
    return step


def no_classic_pass(game, scenario):
    """None, or why the Classic pass cannot be made for this scenario"""
    if (game, scenario) in NO_DIFFICULTY_BOX:
        return f"{game}'s scenario {scenario} has no difficulty box, so its Custom page and the Classic (PS2) row cannot be reached"
    return None


def menu_keys(game, scenario, classic=False):
    """The presses from the title menu into a scenario with the first character, and the options the run needs.
    The select itself is always confirmed on the scenario a new card's cursor can reach (File 1: Outbreak, the only one open; File 2:
    Wild Things). Any other is then stored where the select stores its choice, so no scenario has to be unlocked first."""
    # (a number the disc has no scenario for must never be stored: the game would start a scenario with no scripts)
    why = not_its_scenario(game, scenario) or (no_classic_pass(game, scenario) if classic else None)
    if why:
        raise ValueError(why)
    keys = list(TO_SELECT[game])
    if scenario != {"file1": 1, "file2": 40}[game]:
        keys.append(choose_scenario(game, scenario))
    keys += TO_DIFFICULTY[game]
    if (game, scenario) not in NO_DIFFICULTY_BOX:
        keys += CLASSIC_START if classic else START[game]
    return keys, [CLASSIC_OPTION] if classic else []


def enter(game, scenario, settle, classic=False):
    """From boot through the menus into play; the scenario that came up is checked, and with `classic` that the Original gate came on"""
    import ai_scenario as S
    keys, _ = menu_keys(game.game, scenario, classic)
    try:
        S.through_menus(game, keys)
    except RuntimeError as error:
        if not game.alive():
            raise Stopped("HANG" if game.timed_out else "CRASH", f"the game ended in the menus ({error})") from None
        raise Stopped("STUCK", str(error)) from None
    time.sleep(settle)
    now = state(game)
    if now["scenario"] != scenario:
        raise Stopped("STUCK", f"scenario {now['scenario']} came up, not {scenario} (the menu presses for it are not right)")
    if classic and CLASSIC_LOG not in game.log.read_text(errors="replace"):
        raise Stopped("STUCK", "the Classic (PS2) gate did not come on (the presses to the Custom page's START are not right)")
    return now


def scenario_rooms(game, scenario):
    """{room: its areas} of a scenario on the player's disc (each room's first variant; tools/bh_rdt.py reads them)"""
    import bh_archive
    import bh_rdt
    pack = bh_archive.Archive(game).open(f"/NETBIO00.DAT/r{scenario:03d}.afs")
    rooms = {}
    for name, node in pack.members():
        m = re.fullmatch(r"r\d{3}(\d\d)00\.rdt", name, re.I)
        if m:
            rooms[int(m.group(1))] = bh_rdt.Room(node.read()).areas
    return rooms


def arrival_doors(rooms):
    """{room: the number of a door of it to arrive at} for every room of `rooms` (scenario_rooms') that a door of another room joins.
    A door record (tag 0) names the room it leads to and the door it joins there; the first that names a room is taken, wherever it is."""
    arrivals = {}
    for room in sorted(rooms):
        for area in rooms[room]:
            if area.tag == 0 and area.leads_to in rooms and area.leads_to != room:
                arrivals.setdefault(area.leads_to, area.other_door)
    return arrivals


def start_patch(game, scenario, room, out, base=()):
    """A patch whose only change is the room the scenario's characters start in (tools/bh_studio.py's moved_start), laid over `base`"""
    import bh_studio
    import bh_studio_build
    members = bh_studio.moved_start(game, scenario, {"start_room": room})
    bh_studio_build.compose(game, {"rooms": {}}, str(out), list(base), members=members)
    return out


# ---------------------------------------------------------------------------------------------------------------------------------------
# One run

def hex_range(text):
    if not text:
        return []
    first, _, last = text.partition("-")
    return list(range(int(first, 16), int(last or first, 16) + 1))


def one_run(a, folder):
    """Runs the game for the settings `a` and returns the result (also written to folder/result.json)"""
    import ai_scenario as S
    folder = Path(folder)
    lines, problems = [], []
    started = time.time()

    def note(text):
        lines.append(f"{time.time() - started:6.1f}  {text}")

    result = {"game": a.game, "scenario": a.scenario, "kind": a.kind, "room": a.room, "seed": a.seed, "classic": a.classic, "name": folder.name}
    game, rooms, arrivals, touring = None, {}, {}, None
    try:
        english = Path(a.build) / f"english-{a.game}.patch"
        patches = [english] if english.exists() else []
        warp = None
        if a.room is not None:
            import bh_studio
            # (auto: the opening records when the scenario has them, the doors when it does not)
            warp = a.warp if a.warp != "auto" else "start" if bh_studio.start_room(a.game, a.scenario) is not None else "jump"
            result["warp"] = warp
        if warp == "start":
            folder.parent.mkdir(parents=True, exist_ok=True)
            try:
                patches = [start_patch(a.game, a.scenario, a.room, folder.parent / f"{folder.name}.patch", patches)]
            except ValueError as error:
                raise Stopped("STUCK", f"{error}: use --warp jump") from None
        rooms = scenario_rooms(a.game, a.scenario) if a.kind == "tour" or warp == "jump" else {}
        arrivals = arrival_doors(rooms)
        if warp == "jump" and a.room not in arrivals:
            raise Stopped("STUCK", f"no door leads to room {a.room}, so the game has no place to arrive there")
        game = Game(a.game, folder, a.build, a.limit, a.scale, patches, menu_keys(a.game, a.scenario, a.classic)[1])
        now = enter(game, a.scenario, a.settle, a.classic)
        note(f"in play: scenario {now['scenario']} room {now['room']}")
        game.send("snap 00_start")
        watch = Watch(game, S.in_play, nudge, note, a.mortal)
        if warp == "jump" and now["room"] != a.room:
            if go_to_room(game, watch, a.scenario, a.room, arrivals[a.room], a.room_wait) is None:
                raise Stopped("STUCK", f"the offline script has no routines for room {a.room}: the game cannot be in it")
        if a.room is not None and state(game)["room"] != a.room:
            raise Stopped("STUCK", f"room {state(game)['room']} came up, not {a.room}")
        actions = iter(scripted_actions(Path(a.steps).read_text())) if a.steps else random_actions(a.seed)
        if a.kind == "tour":
            touring = {"seen": set(a.skip_rooms)}
            tour(game, watch, a.scenario, arrivals, actions, a.stay, a.room_wait, note, a.limit - (time.time() - started) - 30, touring)
        elif a.kind == "force":
            result["forced"] = len(force_actions(game, watch, hex_range(a.player), a.per, note))
        else:
            result["actions"] = play_for(game, watch, actions, a.seconds, a.snap_every)
        watch.look()
        game.send("snap 99_end")
        time.sleep(1.5)
        result["rooms"] = watch.rooms
    except Stopped as stop:
        problems.append((stop.verdict, stop.reason))
    except Ended as end:
        note(end.reason)
        result["ended"] = end.reason
    finally:
        if game is not None:
            was_alive = game.alive()
            code = game.quit()
            if game.timed_out:
                if not any(p[0] == "HANG" for p in problems):
                    problems.append(("HANG", f"the time limit of {a.limit} s ran out"))
            elif not was_alive and code != 0 and not any(p[0] == "CRASH" for p in problems):
                problems.append(("CRASH", f"the program ended with status {code}"))
    if touring is not None:
        seen = touring["seen"]
        result["rooms_seen"], result["rooms_missed"] = sorted(seen - set(a.skip_rooms)), sorted(set(rooms) - seen)
        # (a room no door leads to can only be a scenario's start: `--room N --warp start`)
        result["rooms_no_door"] = sorted(set(rooms) - set(arrivals) - seen)
        # (rooms the game cannot be in offline: files on the disc the scenario's offline script has nothing for)
        result["rooms_unscripted"] = sorted(touring.get("unscripted", []))
        problems += [("STUCK", f"room {room} did not come up when the game was asked to change to it") for room in touring.get("failed", [])]
        if touring.get("at") is not None:
            # (the run ended in this room: `all` goes on with the rest in a run of its own)
            result["tour_stopped_in"] = touring["at"]
            if "ended" not in result:          # (a scenario the game ended is no fault: `all` goes on with the rest all the same)
                problems.append((problems[-1][0] if problems else "STUCK", f"the tour ended in room {touring['at']}"))
    log = read_log((folder / "game.log").read_text(errors="replace") if (folder / "game.log").exists() else "", known_lines())
    problems += [("CRASH", f"fatal: {line}") for line in log["fatal"]] + [("MISSING", line) for line in log["missing"]]
    verdict = verdict_of(problems)
    if a.kind == "force" and verdict != "PASS":
        verdict = "FORCED"
    try:
        pictures = contact_sheet(folder / "shots", folder / "sheet.png", f"{a.game} scenario {a.scenario} {folder.name}: {verdict}")
    except ImportError:          # (the verdict does not need the sheet; `playtest.py sheet DIR` makes it later with a Python that has Pillow)
        pictures = len(list((folder / "shots").glob("*.png"))) if (folder / "shots").exists() else 0
        result["sheet"] = "not made: this Python has no Pillow"
    result.update(verdict=verdict, problems=[list(p) for p in problems], notes=log["notes"][:20], seconds=round(time.time() - started, 1),
                  log=lines, pictures=pictures)
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "result.json").write_text(json.dumps(result, indent=1))
    return result


def nudge(game, tries=0):
    """Out of play: a cutscene is skipped (Escape), a screen of the game's closed, as tools/ai_scenario.py's wait_for_play does. The
    status screen and the pause menu run the same task and close on different keys (Tab, Escape), so the two take turns by `tries`,
    the nudges made since play was last on: a pause opened by a press meant to close one would stay up for good on Tab alone."""
    import ai_scenario as S
    t = S.TASKS[game.game]
    active = S.tasks(game)
    if t["status"] in active:
        game.send("key Escape 0.3" if tries % 2 else "key Tab 0.3")
    elif t["cutscene"] in active:
        game.send("key Escape 0.3")


# ---------------------------------------------------------------------------------------------------------------------------------------
# Pictures and reports

def contact_sheet(shots, out, title, columns=5, size=(320, 224)):
    """The pictures of a folder on one page, each with its name under it. Returns how many.
    src: github.com/GalaxyNostalgia/Outbreak-PC tools/dev/session/sheet.sh (CC0): the idea of one sheet a run"""
    from PIL import Image, ImageDraw
    pictures = sorted(Path(shots).glob("*.png"), key=lambda p: p.stat().st_mtime) if Path(shots).exists() else []
    if not pictures:
        return 0
    label, head = 14, 18
    rows = -(-len(pictures) // columns)
    sheet = Image.new("RGB", (size[0] * columns, head + (size[1] + label) * rows), (16, 16, 16))
    draw = ImageDraw.Draw(sheet)
    draw.text((4, 3), title, fill=(255, 255, 255))
    for i, path in enumerate(pictures):
        x, y = (i % columns) * size[0], head + (i // columns) * (size[1] + label)
        try:
            sheet.paste(Image.open(path).convert("RGB").resize(size), (x, y))
        except OSError:
            draw.text((x + 4, y + 4), "unreadable picture", fill=(255, 80, 80))
        draw.text((x + 4, y + size[1] + 1), path.stem[:50], fill=(200, 200, 200))
    sheet.save(out)
    return len(pictures)


def report(out, results, skipped=()):
    """report.tsv (a line a run) and report.md (the counts, then every run that did not pass with its reason) in `out`"""
    out = Path(out)
    counts = {}
    for r in results:
        counts[r["verdict"]] = counts.get(r["verdict"], 0) + 1
    order = [v for v in ("PASS", "CRASH", "HANG", "STUCK", "MISSING", "FORCED") if v in counts]
    md = ["# Playthrough test", "", f"{len(results)} runs: " + ", ".join(f"{counts[v]} {v}" for v in order) + ".", ""]
    md += [f"Skipped: {text}" for text in skipped] + ([""] if skipped else [])
    failed = [r for r in results if r["verdict"] != "PASS"]
    if failed:
        md += ["| Run | Verdict | Why | Pictures |", "|---|---|---|---|"]
        md += [f"| {r['name']} | {r['verdict']} | {'; '.join(p[1] for p in r['problems'])[:300].replace('|', '/')} | {r['name']}/sheet.png |" for r in failed]
        md.append("")
    ended = [r for r in results if r.get("ended")]
    if ended:
        md += ["Runs the game ended by itself (no fault: a tour goes on in a further run):", ""]
        md += [f"- {r['name']}: {r['ended']}" for r in ended]
        md.append("")
    missed = [r for r in results if r.get("rooms_missed") and not r.get("continued_in")]
    if missed:
        md += ["Rooms the tours did not see (`playtest.py missed` makes a run that starts in each):", ""]
        for r in missed:
            no_door = r.get("rooms_no_door", [])
            unscripted = r.get("rooms_unscripted", [])
            md.append(f"- {r['name']}: {r['rooms_missed']}" + (f"; no door leads to {no_door}" if no_door else "")
                      + (f"; the offline script has nothing for {unscripted}" if unscripted else ""))
        md.append("")
    (out / "report.md").write_text("\n".join(md))
    rows = ["name\tgame\tscenario\tkind\tverdict\tseconds\trooms\twhy"]
    rows += [f"{r['name']}\t{r['game']}\t{r['scenario']}\t{r['kind']}\t{r['verdict']}\t{r['seconds']}\t{','.join(map(str, r.get('rooms', [])))}\t"
             f"{'; '.join([p[1] for p in r['problems']] + ([r['ended']] if r.get('ended') else []))}" for r in results]
    (out / "report.tsv").write_text("\n".join(rows) + "\n")
    return counts


# ---------------------------------------------------------------------------------------------------------------------------------------
# The run list

def scenarios():
    """[(game, number, name)] of both games, in the scenario selects' order (config/file3.toml)"""
    import bh_file3_registry as reg
    return [(s["source"], s["number"], s["name"]) for s in reg.load()["scenario"]]


def list_lines(games, rooms, seconds, quick=False, rooms_of=scenario_rooms):
    """The run list's lines: for each scenario a tour of its rooms, a play from its start, the same play as the Classic pass, and a forced-action run; with `rooms` a run
    starting in each room too; with `quick` only a one-minute play. `name TAB game TAB scenario TAB options`"""
    lines = []
    for game, number, title in scenarios():
        if game not in games:
            continue
        tag = f"{game}-s{number:02d}"
        lines.append(f"# {title} ({game}, scenario {number})")
        if quick:
            lines.append(f"{tag}-quick\t{game}\t{number}\t--kind play --seconds 60 --seed 1 --limit 420")
            if not no_classic_pass(game, number):
                lines.append(f"{tag}-quick-classic\t{game}\t{number}\t--kind play --seconds 60 --seed 1 --limit 420 --classic")
            continue
        found = sorted(rooms_of(game, number))
        # (a tour's time limit: the way in, then each room's loading, a cutscene skipped and its stay)
        lines.append(f"{tag}-tour\t{game}\t{number}\t--kind tour --stay 12 --limit {300 + 30 * len(found)}")
        lines.append(f"{tag}-play\t{game}\t{number}\t--kind play --seconds {seconds} --seed 1")
        if not no_classic_pass(game, number):
            lines.append(f"{tag}-classic\t{game}\t{number}\t--kind play --seconds {seconds} --seed 1 --classic")
        lines.append(f"{tag}-force\t{game}\t{number}\t--kind force --player 0-1F --per 2 --limit 600")
        if rooms:
            for room in found:
                lines.append(f"{tag}-room{room:02d}\t{game}\t{number}\t--kind play --room {room} --seconds 45 --seed {room + 1}")
    return lines


def run_parser():
    ap = argparse.ArgumentParser(prog="playtest.py run", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=GAMES)
    ap.add_argument("scenario", type=int)
    ap.add_argument("--kind", choices=("play", "tour", "force"), default="play")
    ap.add_argument("--room", type=int)
    ap.add_argument("--warp", choices=("auto", "start", "jump"), default="auto")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--steps")
    ap.add_argument("--seconds", type=float, default=120)
    ap.add_argument("--stay", type=float, default=20)
    ap.add_argument("--player", default="")
    ap.add_argument("--per", type=float, default=3)
    ap.add_argument("--limit", type=float, default=600)
    ap.add_argument("--settle", type=float, default=8)
    ap.add_argument("--room-wait", type=float, default=30)
    ap.add_argument("--skip-rooms", type=lambda text: [int(n) for n in text.split(",") if n], default=[],
                    help="a tour does not visit these (the rooms an earlier part of it saw, and the one it ended in)")
    ap.add_argument("--snap-every", type=float, default=15)
    ap.add_argument("--mortal", action="store_true")
    ap.add_argument("--classic", action="store_true")
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--build", default=str(ROOT / "build"))
    ap.add_argument("--out", default=str(ROOT / "build" / "playtest"))
    ap.add_argument("--name")
    return ap


def parse_list(text):
    """[(name, argument list for run_parser)] of a run list"""
    runs = []
    for line in text.splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        name, game, scenario, options = (line.split("\t") + [""])[:4]
        runs.append((name, [game, scenario] + options.split()))
    return runs


def run_all(argv):
    ap = argparse.ArgumentParser(prog="playtest.py all")
    ap.add_argument("list")
    ap.add_argument("--out", required=True)
    ap.add_argument("--build", default=str(ROOT / "build"))
    ap.add_argument("--game", choices=GAMES)
    ap.add_argument("--only", help="only the runs whose name contains this")
    ap.add_argument("--resume", action="store_true", help="keep the runs of --out that already have a result")
    o = ap.parse_args(argv)
    out = Path(o.out)
    out.mkdir(parents=True, exist_ok=True)
    results, skipped = [], []
    cannot = {g: can_run(g, o.build) for g in GAMES}
    for g, why in cannot.items():
        if why and (o.game in (None, g)):
            skipped.append(f"every {g} run: {why}")
    for name, words in parse_list(Path(o.list).read_text()):
        if (o.game and words[0] != o.game) or (o.only and o.only not in name) or cannot[words[0]]:
            continue
        why = not_its_scenario(words[0], int(words[1])) or (no_classic_pass(words[0], int(words[1])) if "--classic" in words else None)
        if why:
            skipped.append(f"{name}: {why}")
            continue
        done = out / name / "result.json"
        if o.resume and done.exists():
            parts = [done] + sorted(out.glob(f"{name}-part*/result.json"))          # (a tour's further runs with it)
            results += [json.loads(part.read_text()) for part in parts]
            continue
        # A tour the game ended in goes on in another run, without the rooms already seen and the one it ended in
        part, skip = 1, []
        while True:
            a = run_parser().parse_args(words + ["--build", o.build] + (["--skip-rooms", ",".join(map(str, skip))] if skip else []))
            print(f"{name} ...", end=" ", flush=True)
            r = one_run(a, out / name)                       # one game at a time: the next starts when this one has ended
            print(f"{r['verdict']} ({r['seconds']:.0f} s)" + "".join(f"\n    {p[0]}: {p[1]}" for p in r["problems"])
                  + (f"\n    ended: {r['ended']}" if r.get("ended") else ""), flush=True)
            results.append(r)
            report(out, results, skipped)
            if r.get("tour_stopped_in") is None or not r.get("rooms_missed") or part >= MOST_TOUR_PARTS:
                break
            # (the room it ended in is left out too, unless the game ended the scenario itself: that room was not at fault)
            skip = sorted(set(skip) | set(r["rooms_seen"]) | (set() if r.get("ended") else {r["tour_stopped_in"]}))
            part += 1
            name = f"{name.split('-part')[0]}-part{part}"
            r["continued_in"] = name
            (out / r["name"] / "result.json").write_text(json.dumps(r, indent=1))
    counts = report(out, results, skipped)
    print(f"{len(results)} runs: " + ", ".join(f"{n} {v}" for v, n in sorted(counts.items())) + f"; report: {out / 'report.md'}")
    for text in skipped:
        print("skipped:", text)
    return 0 if all(r["verdict"] in ("PASS", "FORCED") for r in results) and results else 1


def stored_results(folder):
    return [json.loads(p.read_text()) for p in sorted(Path(folder).glob("*/result.json"))]


def main(argv):
    if len(argv) < 2 or argv[1] not in ("list", "run", "all", "missed", "sheet"):
        print(__doc__)
        return 2
    verb, rest = argv[1], argv[2:]
    if verb == "list":
        ap = argparse.ArgumentParser(prog="playtest.py list")
        ap.add_argument("--game", choices=GAMES)
        ap.add_argument("--rooms", action="store_true")
        ap.add_argument("--quick", action="store_true")
        ap.add_argument("--seconds", type=int, default=180)
        o = ap.parse_args(rest)
        print("\n".join(list_lines([o.game] if o.game else GAMES, o.rooms, o.seconds, o.quick)))
        return 0
    if verb == "run":
        a = run_parser().parse_args(rest)
        why = not_its_scenario(a.game, a.scenario) or (no_classic_pass(a.game, a.scenario) if a.classic else None) or can_run(a.game, a.build)
        if why:
            print(f"cannot run: {why}")
            return 2
        name = a.name or f"{a.game}-s{a.scenario:02d}-{a.kind}" + (f"-room{a.room:02d}" if a.room is not None else "")
        r = one_run(a, Path(a.out) / name)
        print(f"{name}: {r['verdict']} in {r['seconds']:.0f} s; {r['pictures']} pictures: {Path(a.out) / name / 'sheet.png'}")
        for p in r["problems"]:
            print(f"  {p[0]}: {p[1]}")
        if r.get("ended"):
            print(f"  ended: {r['ended']}")
        return 0 if r["verdict"] in ("PASS", "FORCED") else 1
    if verb == "all":
        return run_all(rest)
    if verb == "missed":
        for r in stored_results(rest[0]):
            for room in r.get("rooms_missed", []):
                print(f"{r['game']}-s{r['scenario']:02d}-room{room:02d}\t{r['game']}\t{r['scenario']}\t--kind play --room {room} --seconds 45 --seed {room + 1}")
        return 0
    results = stored_results(rest[0])
    for r in results:
        folder = Path(rest[0]) / r["name"]
        contact_sheet(folder / "shots", folder / "sheet.png", f"{r['game']} scenario {r['scenario']} {r['name']}: {r['verdict']}")
    report(rest[0], results)
    print(f"{len(results)} runs: {Path(rest[0]) / 'report.md'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
