#!/usr/bin/env python3
"""Checks of tools/playtest.py that need no game and no disc: the input makers, the door finder, the log reader, and the run's parts played
against a stand-in game (a dictionary for its memory, a clock that does not wait).

    python3 tests/test_playtest.py
"""
import os
import struct
import sys
import tempfile
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import playtest as P  # noqa: E402

M = P.MEMORY["file1"]


def word(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


class Clock:
    def __init__(self):
        self.t = 0.0

    def now(self):
        return self.t

    def sleep(self, seconds):
        self.t += seconds


class StandIn:
    """A game for the tests: peek and send on a dictionary of words. The frame counter moves on each read unless `frozen`; standing in a
    door of `doors` {(room, x, z): room it leads to} changes the room at the next read of it."""

    game = "file1"

    def __init__(self, room=1, doors=None, scenario=1):
        self.words = {M["room"]: room, M["room"] - 4: scenario << 16, M["frames"]: 0, M["player"] + M["hp"]: 60 | 100 << 16}
        self.doors, self.sent, self.frozen = doors or {}, [], False

    def peek(self, address, count=1):
        if address == M["frames"] and not self.frozen:
            self.words[address] += 1
        if address == M["room"]:
            at = M["player"] + P.POSITION
            x, z = (struct.unpack("<f", struct.pack("<I", self.words.get(a, 0)))[0] for a in (at, at + 8))
            self.words[address] = self.doors.get((self.words[address], x, z), self.words[address])
        return [self.words.get(address + 4 * i, 0) for i in range(count)]

    def send(self, line):
        self.sent.append(line)
        parts = line.split()
        if parts and parts[0] == "poke":
            at, value, size = int(parts[1], 16), int(parts[2], 16), int(parts[3]) if len(parts) > 3 else 4
            mask = (1 << 8 * size) - 1
            self.words[at] = (self.words.get(at, 0) & ~mask) | (value & mask)


def watch(game, clock, in_play=lambda g: True, **more):
    return P.Watch(game, in_play, lambda g: g.send("nudge"), lambda text: None, clock=clock.now, **more)


class Input(unittest.TestCase):
    def test_a_seed_gives_the_same_presses_and_another_seed_others(self):
        take = lambda seed: [a for a, _ in zip(P.random_actions(seed), range(300))]          # noqa: E731
        self.assertEqual(take(7), take(7))
        self.assertNotEqual(take(7), take(8))

    def test_random_input_uses_only_keys_the_port_binds(self):
        bound = {"W", "A", "S", "D", "Left_Shift", "E", "Space", "Escape", "Q", "Tab", "Down", "Right"}
        for action, _ in zip(P.random_actions(3), range(500)):
            for line, wait in action:
                verb, keys, hold = line.split()
                self.assertEqual(verb, "key")
                self.assertLessEqual(set(keys.split("+")), bound)
                self.assertGreater(wait, 0)

    def test_steps_file(self):
        actions = P.scripted_actions("# a comment\nkey W 2.0\nkey Left_Shift+W 1.5 0.5\n\nwait 3\nsnap here\nput 10 -20 5\npoke 3065AC 2 2\nraw display aspect 1\n")
        self.assertEqual(actions[0], [("key W 2.0", 2.5)])
        self.assertEqual(actions[1], [("key Left_Shift+W 1.5", 2.0)])
        self.assertEqual(actions[2], [("", 3.0)])
        self.assertEqual(actions[3][0][0], "snap here")
        self.assertEqual(actions[4][0][0], "put 10.0 -20.0 5.0")
        self.assertEqual(actions[5][0][0], "poke 3065ac 2 2")
        self.assertEqual(actions[6][0][0], "display aspect 1")

    def test_a_bad_step_names_its_line(self):
        with self.assertRaisesRegex(ValueError, "line 2"):
            P.scripted_actions("key W\njump 3\n")

    def test_the_example_steps_file_reads(self):
        self.assertTrue(P.scripted_actions((ROOT / "tests" / "playtest" / "steps-example.txt").read_text()))


GRAPH = {1: [(2, (10.0, 0.0, 0.0)), (4, (40.0, 0.0, 0.0))], 2: [(1, (11.0, 0.0, 0.0)), (3, (20.0, 0.0, 0.0))],
         3: [(2, (21.0, 0.0, 0.0))], 4: [(1, (41.0, 0.0, 0.0))], 9: []}
# (every door opens but the one from room 1 to room 4; nothing leads to room 9)
DOORS = {(1, 10.0, 0.0): 2, (2, 11.0, 0.0): 1, (2, 20.0, 0.0): 3, (3, 21.0, 0.0): 2}


class Doors(unittest.TestCase):
    def test_path(self):
        self.assertEqual(P.path_by_doors(GRAPH, 1, 1), [])
        self.assertEqual([room for room, _ in P.path_by_doors(GRAPH, 1, 3)], [2, 3])
        self.assertEqual(P.path_by_doors(GRAPH, 1, 3)[0][1], (10.0, 0.0, 0.0))
        self.assertIsNone(P.path_by_doors(GRAPH, 1, 9))
        self.assertIsNone(P.path_by_doors(GRAPH, 1, 3, closed={(2, 3)}))

    def test_nearest_room_not_seen(self):
        self.assertEqual(P.next_unseen(GRAPH, 1, {1}, set())[0], 2)
        self.assertEqual(P.next_unseen(GRAPH, 1, {1, 2, 4}, set())[0], 3)
        self.assertIsNone(P.next_unseen(GRAPH, 1, {1, 2, 3, 4}, set()))

    def test_tour_sees_what_the_doors_reach_and_ends(self):
        game, clock = StandIn(1, DOORS), Clock()
        seen, closed = P.tour(game, watch(game, clock), GRAPH, P.random_actions(1), 5, 2, lambda t: None, 10000, clock.sleep, clock.now)
        self.assertEqual(seen, {1, 2, 3})
        self.assertEqual(closed, {(1, 4)})

    def test_tour_stops_at_its_time(self):
        game, clock = StandIn(1, DOORS), Clock()
        seen, _ = P.tour(game, watch(game, clock), GRAPH, P.random_actions(1), 5, 2, lambda t: None, 6, clock.sleep, clock.now)
        self.assertLess(len(seen), 3)


class Watching(unittest.TestCase):
    def test_a_stopped_frame_counter_is_a_hang(self):
        game, clock = StandIn(), Clock()
        w = watch(game, clock, hang=20)
        w.look()
        game.frozen = True
        clock.sleep(15)
        w.look()
        clock.sleep(15)
        with self.assertRaises(P.Stopped) as stop:
            w.look()
        self.assertEqual(stop.exception.verdict, "HANG")

    def test_play_not_coming_back_is_stuck_and_is_nudged_first(self):
        game, clock = StandIn(), Clock()
        w = watch(game, clock, in_play=lambda g: False, stuck=90)
        clock.sleep(30)
        w.look()
        self.assertIn("nudge", game.sent)
        clock.sleep(70)
        with self.assertRaises(P.Stopped) as stop:
            w.look()
        self.assertEqual(stop.exception.verdict, "STUCK")

    def test_health_is_refilled_unless_mortal(self):
        game, clock = StandIn(), Clock()
        watch(game, clock).look()
        self.assertEqual(game.words[M["player"] + M["hp"]], 100 | 100 << 16)
        mortal = StandIn()
        watch(mortal, clock, mortal=True).look()
        self.assertEqual(mortal.words[M["player"] + M["hp"]], 60 | 100 << 16)

    def test_state(self):
        game = StandIn(room=7, scenario=28)
        at = M["player"] + P.POSITION
        game.words.update({at: word(1.5), at + 4: word(-2.0), at + 8: word(300.0)})
        now = P.state(game)
        self.assertEqual((now["scenario"], now["room"], now["x"], now["y"], now["z"], now["hp"], now["hp_max"]), (28, 7, 1.5, -2.0, 300.0, 60, 100))

    def test_play_lasts_its_seconds_and_takes_pictures(self):
        game, clock = StandIn(), Clock()
        done = P.play_for(game, watch(game, clock), P.random_actions(2), 60, 15, "play", clock.sleep, clock.now)
        self.assertGreater(done, 5)
        self.assertGreaterEqual(clock.now(), 60)
        self.assertLess(clock.now(), 75)
        self.assertEqual(len([line for line in game.sent if line.startswith("snap play_")]), 4)


class Forcing(unittest.TestCase):
    def test_actions_go_to_the_player_and_to_the_active_enemies(self):
        game, clock = StandIn(), Clock()
        second = M["enemies"] + 2 * M["enemy_size"]
        game.words[second] = 1                    # (one enemy active: the third record)
        notes = []
        done = P.force_actions(game, watch(game, clock), [0x10, 0x11], [0x05], 3, notes.append, clock.sleep)
        self.assertEqual(done, [("player", 0x10), ("player", 0x11), ("enemy", 0x05)])
        self.assertIn(f"poke {M['player'] + P.ACTION:x} 1001", game.sent)
        self.assertIn(f"poke {M['player'] + P.ACTION:x} 1101", game.sent)
        self.assertIn(f"poke {second + P.ACTION:x} 501", game.sent)
        self.assertEqual(len([line for line in game.sent if f"{second + P.ACTION:x}" in line and line.startswith("poke")]), 1)
        self.assertTrue(any("ended as [1, 5, 0, 0]" in n for n in notes))

    def test_no_enemy_is_said_not_counted(self):
        game, clock = StandIn(), Clock()
        notes = []
        self.assertEqual(P.force_actions(game, watch(game, clock), [], [0x05], 3, notes.append, clock.sleep), [])
        self.assertTrue(any("no record" in n for n in notes))

    def test_ranges(self):
        self.assertEqual(P.hex_range("0-1F"), list(range(32)))
        self.assertEqual(P.hex_range("A"), [10])
        self.assertEqual(P.hex_range(""), [])


class Log(unittest.TestCase):
    TEXT = ("[ps2] 60 frames, 60 vblanks\n[ps2] cdvd search file: \\NETBIO00.DAT;1 not found\n[ps2] syscall 0x7a (122) not done (a0=0 at 100)\n"
            "[ps2] syscall 0x7a (122) not done (a0=0 at 100)\n[ps2] fatal: jump to 00000000\n[ps2] ra=00100000 sp=0\n")

    def test_reads_fatals_missing_files_and_notes_once_each(self):
        found = P.read_log(self.TEXT)
        self.assertEqual(found["fatal"], ["jump to 00000000"])
        self.assertEqual(found["missing"], ["cdvd search file: \\NETBIO00.DAT;1 not found"])
        self.assertEqual(len(found["notes"]), 1)

    def test_known_lines_are_left_out(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "known.txt"
            path.write_text("# why\ncdvd search file: .NETBIO00\tthe original asks for it too\n")
            self.assertEqual(P.read_log(self.TEXT, P.known_lines(path))["missing"], [])

    def test_the_repo_list_of_known_lines_reads(self):
        for pattern in P.known_lines():
            self.assertTrue(pattern.pattern)

    def test_verdict_is_the_most_serious(self):
        self.assertEqual(P.verdict_of([]), "PASS")
        self.assertEqual(P.verdict_of([("MISSING", "a"), ("CRASH", "b"), ("STUCK", "c")]), "CRASH")
        self.assertEqual(P.verdict_of([("STUCK", "c"), ("HANG", "d")]), "HANG")


class Menus(unittest.TestCase):
    def test_file2_takes_wild_things_then_says_the_scenario(self):
        keys, options = P.menu_keys("file2", 40)
        self.assertFalse(any(callable(k) for k in keys))
        keys, options = P.menu_keys("file2", 6)
        game = StandIn()
        P.time.sleep, kept = (lambda s: None), P.time.sleep
        try:
            [k for k in keys if callable(k)][0](game)
        finally:
            P.time.sleep = kept
        self.assertEqual(game.sent, [f"poke {P.FILE2_CHOSEN_SCENARIO:x} 6 1"])
        self.assertEqual(options, [])

    def test_a_scenario_of_the_other_game_is_refused_before_anything_is_sent(self):
        # (`run file2 1` once stored 1 in File 2's select: the game started a scenario its disc does not have and stopped on a bad address)
        for game, scenario in (("file2", 1), ("file2", 41), ("file1", 40), ("file1", 3), ("file2", 0)):
            self.assertIn(f"{game} has no scenario {scenario}", P.not_its_scenario(game, scenario))
            with self.assertRaises(ValueError):
                P.menu_keys(game, scenario)
        self.assertIn("file1's Outbreak", P.not_its_scenario("file2", 1))
        self.assertIn("40 Wild Things", P.not_its_scenario("file2", 1))
        for game, number, _ in P.scenarios():
            self.assertIsNone(P.not_its_scenario(game, number))

    def test_the_run_command_refuses_it_and_starts_no_game(self):
        P.one_run, kept = (lambda a, folder: self.fail("a game was started")), P.one_run
        try:
            self.assertEqual(P.main(["playtest.py", "run", "file2", "1"]), 2)
        finally:
            P.one_run = kept

    def test_file1_unlocks_and_moves_along_its_select(self):
        self.assertEqual(P.menu_keys("file1", 1)[1], [])
        keys, options = P.menu_keys("file1", 28)
        self.assertEqual(keys.count(("Right", 3)), 2)
        self.assertEqual(options, ["Comfort: Unlock everything = On"])


    def test_the_classic_pass_sets_the_row_and_starts_from_the_custom_page(self):
        for game, scenario in (("file1", 1), ("file1", 41), ("file2", 40), ("file2", 10)):
            plain, classic = P.menu_keys(game, scenario), P.menu_keys(game, scenario, True)
            self.assertIn(P.CLASSIC_OPTION, classic[1])
            self.assertNotIn(P.CLASSIC_OPTION, plain[1])
            self.assertEqual(classic[0][-len(P.CLASSIC_KEYS):], P.CLASSIC_KEYS)
            self.assertNotIn(("Up", 1), classic[0])
            self.assertEqual(len([k for k in classic[0] if k == ("E", 10)]), 0)


class Lists(unittest.TestCase):
    def test_every_scenario_of_both_games_gets_a_tour_a_play_and_a_forced_run(self):
        lines = P.list_lines(P.GAMES, False, 180, graph_of=lambda game, number: {1: [], 2: []})
        runs = P.parse_list("\n".join(lines))
        self.assertEqual(len(runs), 44)
        self.assertEqual({(w[0], w[1]) for _, w in runs}, {(g, str(n)) for g, n, _ in P.scenarios()})
        self.assertEqual(len({g for g, _, _ in P.scenarios()}), 2)
        self.assertEqual(len(P.scenarios()), 11)

    def test_one_game_only(self):
        runs = P.parse_list("\n".join(P.list_lines(["file2"], True, 180, graph_of=lambda game, number: {1: [], 2: []})))
        self.assertEqual({w[0] for _, w in runs}, {"file2"})
        self.assertEqual(len(runs), 6 * 6)

    def test_the_lists_in_the_repo_cover_every_scenario_and_every_line_is_a_run(self):
        for name, per in (("runlist.tsv", 4), ("runlist-quick.tsv", 2), ("runlist-rooms.tsv", 5)):
            runs = P.parse_list((ROOT / "tests" / "playtest" / name).read_text())
            self.assertEqual(len({n for n, _ in runs}), len(runs), name)
            for _, words in runs:
                P.run_parser().parse_args(words)
            for game, number, _ in P.scenarios():
                mine = [w for _, w in runs if w[:2] == [game, str(number)]]
                self.assertGreaterEqual(len(mine), per, f"{name} {game} {number}")
                self.assertTrue(any("--classic" in w for w in mine) and any("--classic" not in w for w in mine), f"{name} {game} {number}")


class Pictures(unittest.TestCase):
    def test_sheet_and_report(self):
        try:
            from PIL import Image
        except ImportError:
            self.skipTest("this Python has no Pillow (the picture sheets need it)")
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            (out / "a" / "shots").mkdir(parents=True)
            for i in range(7):
                Image.new("RGB", (64, 48), (i * 30, 0, 0)).save(out / "a" / "shots" / f"p{i}.png")
            self.assertEqual(P.contact_sheet(out / "a" / "shots", out / "a" / "sheet.png", "title"), 7)
            with Image.open(out / "a" / "sheet.png") as sheet:
                self.assertEqual(sheet.size, (1600, 18 + 2 * 238))
            self.assertEqual(P.contact_sheet(out / "none", out / "none.png", "title"), 0)
            results = [dict(name="a", game="file1", scenario=1, kind="play", verdict="PASS", seconds=1.0, problems=[], rooms=[1, 2]),
                       dict(name="b", game="file2", scenario=40, kind="tour", verdict="CRASH", seconds=2.0, problems=[["CRASH", "fatal: x | y"]],
                            rooms=[3], rooms_missed=[5])]
            self.assertEqual(P.report(out, results, ["every file1 run: no disc"]), {"PASS": 1, "CRASH": 1})
            text = (out / "report.md").read_text()
            self.assertIn("2 runs: 1 PASS, 1 CRASH.", text)
            self.assertIn("| b | CRASH | fatal: x / y |", text)
            self.assertIn("Skipped: every file1 run: no disc", text)
            self.assertIn("- b: [5]", text)
            self.assertEqual(len((out / "report.tsv").read_text().splitlines()), 3)


# A program standing in for the game's: it makes the --control FIFO, answers peek and poke as the runtime's log does, counts frames, and
# ends on quit. FAKE_FATAL_AFTER=N: it says "fatal" and ends with status 1 at its N-th line; FAKE_DEAF=1: it stops answering after the first peek.
FAKE = r"""#!/usr/bin/env python3
import os, sys
a = sys.argv
fifo = a[a.index("--control") + 1]
os.mkfifo(fifo)
words, lines = {0x%x: 1 << 16}, 0
fatal, deaf = int(os.environ.get("FAKE_FATAL_AFTER", 0)), os.environ.get("FAKE_DEAF")
while True:
    with open(fifo) as f:
        for line in f:
            p = line.split()
            lines += 1
            if fatal and lines >= fatal:
                print("[ps2] fatal: jump to 00000000", flush=True)
                sys.exit(1)
            if p[0] == "quit":
                sys.exit(0)
            if p[0] == "peek" and not (deaf and lines > 1):
                at = int(p[1], 16)
                words[0x%x] = words.get(0x%x, 0) + 1
                print("[ps2] peek %%08x:" %% at + "".join(" %%08x" %% words.get(at + 4 * i, 0) for i in range(int(p[2]))), flush=True)
            if p[0] == "poke":
                words[int(p[1], 16)] = int(p[2], 16)
""" % (M["room"] - 4, M["frames"], M["frames"])


class WholeRun(unittest.TestCase):
    """One run from start to result against the stand-in program (the menus left out: they are tools/ai_scenario.py's, seen in real runs)"""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.build = Path(self.folder.name) / "build"
        self.build.mkdir()
        program = self.build / "biohazard-file1"
        program.write_text(FAKE)
        program.chmod(0o755)
        disc = Path(self.folder.name) / "disc.iso"
        disc.write_bytes(b"")
        self.kept = (P.enter, dict(os.environ))
        os.environ["FILE1_DISC"] = str(disc)
        P.enter = lambda game, scenario, settle, classic=False: P.state(game)

    def tearDown(self):
        P.enter = self.kept[0]
        os.environ.clear()
        os.environ.update(self.kept[1])
        self.folder.cleanup()

    def run_it(self, *more):
        a = P.run_parser().parse_args(["file1", "1", "--seconds", "2", "--build", str(self.build), *more])
        return P.one_run(a, Path(self.folder.name) / "out" / "r")

    def test_can_run_says_what_is_not_there(self):
        self.assertIsNone(P.can_run("file1", self.build))
        self.assertIn("not built", P.can_run("file2", self.build))
        os.environ["FILE1_DISC"] = "/nowhere/disc.iso"
        self.assertIn("no file1 disc", P.can_run("file1", self.build))

    def test_a_clean_run_passes_and_leaves_its_files(self):
        r = self.run_it()
        self.assertEqual((r["verdict"], r["problems"]), ("PASS", []))
        self.assertGreater(r["actions"], 0)
        out = Path(self.folder.name) / "out" / "r"
        self.assertTrue((out / "result.json").exists() and (out / "game.log").exists())
        self.assertIn("pause_in_background = 0", (out / "card" / "options.txt").read_text())

    def test_a_fatal_is_a_crash(self):
        os.environ["FAKE_FATAL_AFTER"] = "12"
        r = self.run_it()
        self.assertEqual(r["verdict"], "CRASH")
        self.assertTrue(any("fatal: jump to 00000000" in p[1] for p in r["problems"]))

    def test_no_answer_is_a_hang(self):
        os.environ["FAKE_DEAF"] = "1"
        r = self.run_it()
        self.assertEqual(r["verdict"], "HANG")
        self.assertIn("no answer", r["problems"][0][1])

    def test_the_time_limit_stops_the_game(self):
        r = self.run_it("--seconds", "30", "--limit", "3")
        self.assertEqual(r["verdict"], "HANG")
        self.assertLess(r["seconds"], 20)

    def test_a_forced_run_that_fails_is_marked_forced(self):
        os.environ["FAKE_FATAL_AFTER"] = "20"
        r = self.run_it("--kind", "force", "--player", "0-3", "--per", "0.2")
        self.assertEqual(r["verdict"], "FORCED")

    def test_the_wrong_scenario_is_stuck(self):
        P.enter = self.kept[0]
        fake = types.SimpleNamespace(through_menus=lambda game, keys: None)
        sys.modules["ai_scenario"], kept = fake, sys.modules.get("ai_scenario")
        try:
            a = P.run_parser().parse_args(["file1", "2", "--seconds", "1", "--settle", "0", "--build", str(self.build)])
            r = P.one_run(a, Path(self.folder.name) / "out" / "wrong")
        finally:
            if kept is not None:
                sys.modules["ai_scenario"] = kept
            else:
                del sys.modules["ai_scenario"]
        self.assertEqual(r["verdict"], "STUCK")
        self.assertIn("scenario 1 came up, not 2", r["problems"][0][1])
        self.assertIn("Comfort: Unlock everything = On", (Path(self.folder.name) / "out" / "wrong" / "card" / "options.txt").read_text())

    def test_a_classic_pass_whose_gate_did_not_come_on_is_stuck(self):
        P.enter = self.kept[0]
        fake = types.SimpleNamespace(through_menus=lambda game, keys: None)
        sys.modules["ai_scenario"], kept = fake, sys.modules.get("ai_scenario")
        try:
            a = P.run_parser().parse_args(["file1", "1", "--seconds", "1", "--settle", "0", "--classic", "--build", str(self.build)])
            r = P.one_run(a, Path(self.folder.name) / "out" / "classic")
        finally:
            if kept is not None:
                sys.modules["ai_scenario"] = kept
            else:
                del sys.modules["ai_scenario"]
        self.assertEqual(r["verdict"], "STUCK")
        self.assertIn("gate did not come on", r["problems"][0][1])
        self.assertIn(P.CLASSIC_OPTION, (Path(self.folder.name) / "out" / "classic" / "card" / "options.txt").read_text())


if __name__ == "__main__":
    unittest.main()
