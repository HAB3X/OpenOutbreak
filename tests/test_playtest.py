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
    """A game for the tests: peek and send on a dictionary of words. The frame counter moves on each read unless `frozen`; a room change
    asked for as the game's doors ask (P.jump) is answered at once, unless the room is one of `shut`."""

    game = "file1"

    def __init__(self, room=1, shut=(), scenario=1, unscripted=()):
        self.words = {M["room"]: room, M["room"] - 4: scenario << 16, M["frames"]: 0, M["player"] + M["hp"]: 60 | 100 << 16,
                      M["game"]: P.PHASE_PLAYING, M["player"] + P.ACTION: P.ACTION_CLASS}
        self.shut, self.sent, self.frozen = set(shut), [], False
        for n in range(0x80):          # (the offline script's table of routines for each room)
            self.words[M["offline_rooms"] + n * P.OFFLINE_ROOM_SIZE + P.OFFLINE_ROOM_ROUTINES] = 0 if n in unscripted else 0x900000 + n

    def peek(self, address, count=1):
        if address == M["frames"] and not self.frozen:
            self.words[address] += 1
        return [self.words.get(address + 4 * i, 0) for i in range(count)]

    def send(self, line):
        self.sent.append(line)
        parts = line.split()
        if parts and parts[0] == "poke":
            at, value, size = int(parts[1], 16), int(parts[2], 16), int(parts[3]) if len(parts) > 3 else 4
            mask = (1 << 8 * size) - 1
            self.words[at] = (self.words.get(at, 0) & ~mask) | (value & mask)
            if at == M["room"] + P.CHANGE_ASKED and value & 1 and self.words[M["game"]] & 0xFF == P.PHASE_PLAYING:
                self.words[at] &= ~0xFF          # (the game clears the request as it answers)
                wanted = self.words[M["room"] + P.NEXT_ROOM]
                if wanted not in self.shut:
                    self.words[M["room"]] = wanted
                    self.arrived_at = self.words[M["game"] + P.ARRIVAL_DOOR]


def watch(game, clock, in_play=lambda g: True, **more):
    return P.Watch(game, in_play, lambda g, tries: g.send("nudge"), lambda text: None, clock=clock.now, **more)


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


class Area:
    """A door record as tools/bh_rdt.py gives it"""

    def __init__(self, leads_to, other_door, tag=0):
        self.tag, self.leads_to, self.other_door = tag, leads_to, other_door


# (room 1's doors join door 0 of room 2 and door 5 of room 4; an exit (tag 1) of room 3 names room 9, which no door leads to; room 7 is not on the disc)
ROOMS = {1: [Area(2, 0), Area(4, 5)], 2: [Area(1, 3), Area(3, 1), Area(7, 0)], 3: [Area(2, 2), Area(9, 0, tag=1)], 4: [Area(1, 6)], 9: []}


class Rooms(unittest.TestCase):
    def test_each_room_a_door_leads_to_has_the_door_to_arrive_at(self):
        self.assertEqual(P.arrival_doors(ROOMS), {1: 3, 2: 0, 3: 1, 4: 5})

    def test_a_jump_asks_as_a_door_does(self):
        game = StandIn(1, scenario=6)
        P.jump(game, 6, 4, 5)
        g, room = M["game"], M["room"]
        self.assertEqual(game.sent, [f"poke {g + 0x35:x} 5 1", f"poke {g + 0x37:x} 1 1", f"poke {room + 4:x} 6 2", f"poke {room + 6:x} 4 2",
                                     f"poke {room - 4:x} 1 1"])
        self.assertEqual(P.state(game)["room"], 4)
        self.assertEqual(P.state(game)["scenario"], 6)

    def test_tour_sees_every_room_a_door_leads_to(self):
        game, clock = StandIn(1), Clock()
        seen, failed = P.tour(game, watch(game, clock), 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, lambda t: None, 10000, None, clock.sleep, clock.now)
        self.assertEqual((seen, failed), ({1, 2, 3, 4}, []))
        self.assertEqual(game.arrived_at, 5)

    def test_a_room_that_does_not_come_up_is_said_and_the_tour_goes_on(self):
        game, clock, said = StandIn(1, shut={3}), Clock(), []
        seen, failed = P.tour(game, watch(game, clock), 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, said.append, 10000, None, clock.sleep, clock.now)
        self.assertEqual((seen, failed), ({1, 2, 4}, [3]))
        self.assertEqual(said[-1], "room 3 did not come up (the game says room 2)")

    def test_a_room_the_offline_script_has_nothing_for_is_not_entered(self):
        # (End of the Road's room 67: entering it started the player's script thread from address 0 and the game stopped)
        game, clock, said, progress = StandIn(1, unscripted={3}), Clock(), [], {}
        seen, failed = P.tour(game, watch(game, clock), 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, said.append, 10000, progress, clock.sleep, clock.now)
        self.assertEqual((seen, failed, progress["unscripted"]), ({1, 2, 4}, [], [3]))
        self.assertNotIn(f"poke {M['room'] + P.NEXT_ROOM:x} 3 2", game.sent)
        self.assertIn("room 3 left out: the offline script has no routines for it", said)

    def test_the_offline_script_is_asked_once_the_player_is_free(self):
        # (End of the Road fills its tables in during the opening: asked at the first frames, every room looked unscripted)
        game, clock = StandIn(1), Clock()
        at = M["offline_rooms"] + 2 * P.OFFLINE_ROOM_SIZE + P.OFFLINE_ROOM_ROUTINES
        table, game.words[at], game.words[M["game"]] = game.words[at], 0, 4
        kept, reads = game.peek, []

        def peek(address, count=1):
            reads.append(address)
            if reads.count(M["game"]) == 4:          # (the opening ends: the tables are there and the player is free)
                game.words[at], game.words[M["game"]] = table, P.PHASE_PLAYING
            return kept(address, count)
        game.peek = peek
        self.assertEqual(P.go_to_room(game, watch(game, clock), 1, 2, 0, 10, clock.sleep, clock.now), 2)

    def test_the_room_change_waits_for_play(self):
        game, clock, playing = StandIn(1), Clock(), [False, False, True]
        w = watch(game, clock, in_play=lambda g: playing.pop(0) if len(playing) > 1 else playing[0])
        self.assertEqual(P.go_to_room(game, w, 1, 2, 0, 10, clock.sleep, clock.now), 2)
        self.assertEqual(game.sent[:2], ["nudge", "nudge"])          # (out of play: the Watch's nudge, and no request yet)

    def test_the_room_change_waits_out_a_scripted_scene(self):
        # (File 2's tasks say play during a scripted scene, but the game answers a room change only in its playing phase)
        game, clock = StandIn(1), Clock()
        game.words[M["game"]] = 4
        kept, reads = game.peek, []

        def peek(address, count=1):
            reads.append(address)
            if reads.count(M["game"]) == 7:          # (each look and each door check reads the phase)
                game.words[M["game"]] = P.PHASE_PLAYING          # (the scene ends)
            return kept(address, count)
        game.peek = peek
        self.assertEqual(P.go_to_room(game, watch(game, clock), 1, 2, 0, 10, clock.sleep, clock.now), 2)
        self.assertGreaterEqual(clock.t, 3)

    def test_the_room_change_waits_for_a_player_who_could_use_a_door(self):
        game = StandIn(1)
        self.assertTrue(P.free_to_leave(game))
        game.words[M["player"] + P.ACTION] = P.ACTION_CLASS | 0x06 << 8          # (running)
        self.assertTrue(P.free_to_leave(game))
        game.words[M["player"] + P.ACTION] = P.ACTION_CLASS | 0x23 << 8          # (a scripted motion)
        self.assertFalse(P.free_to_leave(game))
        game.words[M["player"] + P.ACTION] = 5                                   # (held by an enemy: class 5)
        self.assertFalse(P.free_to_leave(game))

    def test_a_tour_that_is_stopped_says_what_it_saw_and_where(self):
        game, clock, progress = StandIn(1), Clock(), {}
        w = watch(game, clock)
        looked, kept = [], w.look

        def look():
            now = kept()
            looked.append(now["room"])
            if now["room"] == 3:
                raise P.Stopped("CRASH", "the game ended")
            return now
        w.look = look
        with self.assertRaises(P.Stopped):
            P.tour(game, w, 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, lambda t: None, 10000, progress, clock.sleep, clock.now)
        self.assertEqual((progress["seen"], progress["at"]), ({1, 2}, 3))

    def test_a_later_part_of_a_tour_leaves_out_what_the_earlier_saw(self):
        game, clock = StandIn(1), Clock()
        progress = {"seen": {1, 2, 3}}
        seen, _ = P.tour(game, watch(game, clock), 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, lambda t: None, 10000, progress, clock.sleep, clock.now)
        self.assertEqual(seen, {1, 2, 3, 4})
        self.assertEqual([line for line in game.sent if line.startswith(f"poke {M['room'] + P.NEXT_ROOM:x} ")], [f"poke {M['room'] + P.NEXT_ROOM:x} 4 2"])
        self.assertFalse(any(line.startswith("snap room01") for line in game.sent))

    def test_tour_stops_at_its_time(self):
        game, clock = StandIn(1), Clock()
        seen, _ = P.tour(game, watch(game, clock), 1, P.arrival_doors(ROOMS), P.random_actions(1), 5, 3, lambda t: None, 6, None, clock.sleep, clock.now)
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

    def test_a_screen_left_up_gets_tab_and_escape_in_turn(self):
        # (End of the Road's tour: a pause menu stayed up for 90 s because only Tab, the status screen's key, was pressed)
        import ai_scenario as S
        game, clock, tasks = StandIn(), Clock(), S.TASKS["file1"]
        game.words.update({tasks["count"]: 3, tasks["list"]: tasks["game"], tasks["list"] + 4: tasks["base"], tasks["list"] + 8: tasks["status"]})
        w = P.Watch(game, S.in_play, P.nudge, lambda text: None, clock=clock.now)
        for _ in range(4):
            w.look()
            clock.sleep(1)
        self.assertEqual([line for line in game.sent if line.startswith("key")], ["key Tab 0.3", "key Escape 0.3", "key Tab 0.3", "key Escape 0.3"])
        game.words[tasks["count"]] = 2          # (the screen closes: play is on, and the next screen starts with Tab again)
        game.words[tasks["play_state"] & ~3] = tasks["playing"] << 8 * (tasks["play_state"] & 3)
        w.look()
        self.assertEqual(w.nudges, 0)

    def test_a_scenario_the_game_ends_stops_the_run_and_says_why(self):
        # (Decisions, Decisions' tour: the character collapsed in room 88 and the results screen waited for OK; play "did not come back")
        game, clock = StandIn(room=88), Clock()
        w = watch(game, clock, in_play=lambda g: False)
        game.words[M["game"]] = P.PHASE_RESULTS
        game.words[M["game"] + 0xA4] = 1 << 24          # (byte 0xA7: the character is out)
        with self.assertRaises(P.Ended) as end:
            w.look()
        self.assertIn("the player's character collapsed in room 88", end.exception.reason)
        game.words[M["game"] + 0xA4] = 0
        game.words[M["game"]] = P.PHASE_SCENARIO_END
        with self.assertRaises(P.Ended) as end:
            w.look()
        self.assertIn("the scenario was done", end.exception.reason)
        game.words[M["game"]] = P.PHASE_PLAYING
        self.assertIsNone(P.scenario_ended(game))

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
    def test_actions_go_to_the_player_one_after_another(self):
        game, clock = StandIn(), Clock()
        notes = []
        done = P.force_actions(game, watch(game, clock), [0x05, 0x11], 3, notes.append, clock.sleep)
        self.assertEqual(done, [0x05, 0x11])
        at = f"poke {M['player'] + P.ACTION:x} "
        self.assertEqual([line for line in game.sent if line.startswith(at)], [at + "501", at + "1101"])
        self.assertTrue(any("ended as [1, 17, 0, 0]" in n for n in notes))

    def test_an_action_that_needs_something_set_up_is_left_out_and_said(self):
        # (File 1's 0x17, the walk through a door, forced with no door: the game changed room on nothing and stopped in the room script)
        game, clock = StandIn(), Clock()
        notes = []
        done = P.force_actions(game, watch(game, clock), [0x16, 0x17, 0x18, 0x19], 3, notes.append, clock.sleep)
        self.assertEqual(done, [0x19])
        self.assertEqual([line for line in game.sent if line.startswith(f"poke {M['player'] + P.ACTION:x} ")][1:], [])
        self.assertIn("player action 17 left out: it needs a door to go through", notes)

    def test_a_number_past_the_players_table_is_left_out(self):
        self.assertEqual(P.forceable([0, 0xE1, 0xE2, 0x100]), ([0, 0xE1], [(0xE2, "the player's table has no such action"),
                                                                           (0x100, "the player's table has no such action")]))

    def test_the_run_lists_range_keeps_the_actions_that_start_by_themselves(self):
        kept, left_out = P.forceable(P.hex_range("0-1F"))
        self.assertEqual(len(kept) + len(left_out), 32)
        self.assertEqual([n for n, _ in left_out], sorted(P.NEEDS_SETUP))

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
    def stored(self, game, scenario, classic=False):
        """What the menus' store step sends for a scenario ([] when the select's own choice is kept)"""
        keys, _ = P.menu_keys(game, scenario, classic)
        stand_in = StandIn()
        P.time.sleep, kept = (lambda s: None), P.time.sleep
        try:
            for step in keys:
                if callable(step):
                    step(stand_in)
        finally:
            P.time.sleep = kept
        return stand_in.sent

    def test_the_selects_own_scenario_needs_no_store(self):
        self.assertEqual(self.stored("file1", 1), [])
        self.assertEqual(self.stored("file2", 40), [])
        self.assertEqual(P.menu_keys("file1", 1), ([("E", 3), ("E", 4), ("E", 3), ("E", 3), ("E", 3), ("E", 10)], []))

    def test_another_scenario_is_stored_with_its_place_on_the_wheel(self):
        # (the boot record's byte 3 and byte 6; File 1's wheel is Outbreak, Hellfire, The Hive, Below Freezing Point, Decisions)
        self.assertEqual(self.stored("file2", 6), ["poke 308073 6 1", "poke 308076 5 1"])
        self.assertEqual(self.stored("file1", 2), ["poke 2f88b3 2 1", "poke 2f88b6 3 1"])
        self.assertEqual(self.stored("file1", 35, classic=True), ["poke 2f88b3 23 1", "poke 2f88b6 1 1"])
        self.assertEqual(self.stored("file1", 41), ["poke 2f88b3 29 1", "poke 2f88b6 4 1"])

    def test_the_store_comes_straight_after_the_selects_confirm(self):
        for game in P.GAMES:
            for scenario in P.WHEEL[game]:
                keys, options = P.menu_keys(game, scenario)
                self.assertEqual(options, [])          # (nothing is unlocked for a run: the save stays a new card's)
                if any(callable(k) for k in keys):
                    self.assertTrue(callable(keys[len(P.TO_SELECT[game])]))

    def test_the_wheels_hold_each_games_scenarios(self):
        for game in P.GAMES:
            self.assertEqual(sorted(P.WHEEL[game]), sorted(n for g, n, _ in P.scenarios() if g == game))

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

    def test_the_classic_pass_sets_the_row_and_starts_from_the_custom_page(self):
        for game, scenario in (("file1", 1), ("file1", 41), ("file2", 40), ("file2", 10), ("file2", 6)):
            plain, classic = P.menu_keys(game, scenario), P.menu_keys(game, scenario, True)
            self.assertIn(P.CLASSIC_OPTION, classic[1])
            self.assertNotIn(P.CLASSIC_OPTION, plain[1])
            self.assertEqual(classic[0][-len(P.CLASSIC_START):], P.CLASSIC_START)
            # (everything before the difficulty box is the plain run's: the box must not have been confirmed already)
            keys = lambda found: [k for k in found if not callable(k)]          # noqa: E731
            self.assertEqual(keys(classic[0][:-len(P.CLASSIC_START)]), keys(plain[0][:-len(P.START[game])]))
            self.assertNotIn(("Up", 1), classic[0])
            self.assertEqual(len([k for k in classic[0] if k == ("E", 10)]), 0)


    def test_training_ground_has_no_difficulty_box_and_so_no_classic_pass(self):
        # (its game starts from the second partner's confirm: a press meant for the box would land in the game)
        keys, _ = P.menu_keys("file2", 20)
        self.assertEqual([k for k in keys if not callable(k)], P.TO_SELECT["file2"] + P.TO_DIFFICULTY["file2"])
        self.assertIn("no difficulty box", P.no_classic_pass("file2", 20))
        with self.assertRaises(ValueError):
            P.menu_keys("file2", 20, classic=True)
        self.assertIsNone(P.no_classic_pass("file2", 40))
        self.assertIsNone(P.no_classic_pass("file1", 1))
        P.one_run, kept = (lambda a, folder: self.fail("a game was started")), P.one_run
        try:
            self.assertEqual(P.main(["playtest.py", "run", "file2", "20", "--classic"]), 2)
        finally:
            P.one_run = kept


class Lists(unittest.TestCase):
    def test_every_scenario_of_both_games_gets_a_tour_a_play_and_a_forced_run(self):
        lines = P.list_lines(P.GAMES, False, 180, rooms_of=lambda game, number: {1: [], 2: []})
        runs = P.parse_list("\n".join(lines))
        self.assertEqual(len(runs), 43)          # (four for each of the eleven, less Training Ground's Classic pass)
        self.assertEqual({(w[0], w[1]) for _, w in runs}, {(g, str(n)) for g, n, _ in P.scenarios()})
        self.assertEqual(len({g for g, _, _ in P.scenarios()}), 2)
        self.assertEqual(len(P.scenarios()), 11)

    def test_one_game_only(self):
        runs = P.parse_list("\n".join(P.list_lines(["file2"], True, 180, rooms_of=lambda game, number: {1: [], 2: []})))
        self.assertEqual({w[0] for _, w in runs}, {"file2"})
        self.assertEqual(len(runs), 6 * 6 - 1)

    def test_the_lists_in_the_repo_cover_every_scenario_and_every_line_is_a_run(self):
        for name, per in (("runlist.tsv", 4), ("runlist-quick.tsv", 2), ("runlist-rooms.tsv", 5)):
            runs = P.parse_list((ROOT / "tests" / "playtest" / name).read_text())
            self.assertEqual(len({n for n, _ in runs}), len(runs), name)
            for _, words in runs:
                P.run_parser().parse_args(words)
            for game, number, _ in P.scenarios():
                mine = [w for _, w in runs if w[:2] == [game, str(number)]]
                classic = not P.no_classic_pass(game, number)
                self.assertGreaterEqual(len(mine), per if classic else per - 1, f"{name} {game} {number}")
                self.assertEqual(any("--classic" in w for w in mine), classic, f"{name} {game} {number}")
                self.assertTrue(any("--classic" not in w for w in mine), f"{name} {game} {number}")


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
die = int(os.environ.get("FAKE_DIE_AFTER", 0))
while True:
    with open(fifo) as f:
        for line in f:
            p = line.split()
            lines += 1
            if die and lines == die:          # (the character collapses: the results phase, byte 0xA7 set)
                words[0x%x], words[0x%x] = 13, 1 << 24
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
""" % (M["room"] - 4, M["game"], M["game"] + 0xA4, M["frames"], M["frames"])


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

    def test_all_goes_on_with_a_tour_the_game_ended_in(self):
        # (End of the Road's tour: the game stopped on the way into room 67, with six rooms still to see)
        asked = []

        def one_run(a, folder):
            asked.append((folder.name, list(a.skip_rooms)))
            first = not a.skip_rooms
            r = dict(name=folder.name, game=a.game, scenario=a.scenario, kind=a.kind, seconds=1.0, rooms=[],
                     verdict="CRASH" if first else "PASS", problems=[["CRASH", "the tour ended in room 3"]] if first else [],
                     rooms_seen=[1, 2] if first else [4], rooms_missed=[3, 4] if first else [], tour_stopped_in=3 if first else None)
            folder.mkdir(parents=True, exist_ok=True)
            (folder / "result.json").write_text(P.json.dumps(r))
            return r
        runs = Path(self.folder.name) / "list.tsv"
        runs.write_text("t\tfile1\t1\t--kind tour\n")
        out = Path(self.folder.name) / "all"
        P.one_run, kept = one_run, P.one_run
        try:
            P.run_all([str(runs), "--out", str(out), "--build", str(self.build)])
        finally:
            P.one_run = kept
        self.assertEqual(asked, [("t", []), ("t-part2", [1, 2, 3])])
        report = (out / "report.md").read_text()
        self.assertIn("2 runs: 1 PASS, 1 CRASH", report)
        self.assertNotIn("did not see", report)          # (the second part saw the rest)
        self.assertEqual(P.json.loads((out / "t" / "result.json").read_text())["continued_in"], "t-part2")

    def test_a_death_ends_the_run_with_no_fault(self):
        os.environ["FAKE_DIE_AFTER"] = "30"
        r = self.run_it("--seconds", "60")
        self.assertEqual((r["verdict"], r["problems"]), ("PASS", []))
        self.assertIn("the player's character collapsed", r["ended"])
        self.assertLess(r["seconds"], 60)

    def test_all_goes_on_with_a_tour_the_player_died_in_and_enters_that_room_again(self):
        asked = []

        def one_run(a, folder):
            asked.append((folder.name, list(a.skip_rooms)))
            first = not a.skip_rooms
            r = dict(name=folder.name, game=a.game, scenario=a.scenario, kind=a.kind, seconds=1.0, rooms=[], verdict="PASS", problems=[],
                     rooms_seen=[1, 2] if first else [3, 4], rooms_missed=[3, 4] if first else [], tour_stopped_in=3 if first else None)
            if first:
                r["ended"] = "the player's character collapsed in room 2: ..."
            folder.mkdir(parents=True, exist_ok=True)
            (folder / "result.json").write_text(P.json.dumps(r))
            return r
        runs = Path(self.folder.name) / "list.tsv"
        runs.write_text("t\tfile1\t1\t--kind tour\n")
        out = Path(self.folder.name) / "all"
        P.one_run, kept = one_run, P.one_run
        try:
            P.run_all([str(runs), "--out", str(out), "--build", str(self.build)])
        finally:
            P.one_run = kept
        self.assertEqual(asked, [("t", []), ("t-part2", [1, 2])])          # (room 3 not left out: the game ended the scenario)
        report = (out / "report.md").read_text()
        self.assertIn("2 runs: 2 PASS", report)
        self.assertIn("- t: the player's character collapsed in room 2", report)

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
        # (a run changes no setting of the player's: no scenario is unlocked to reach it)
        self.assertNotIn("Unlock", (Path(self.folder.name) / "out" / "wrong" / "card" / "options.txt").read_text())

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
