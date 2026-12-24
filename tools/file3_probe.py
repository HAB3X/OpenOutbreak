#!/usr/bin/env python3
"""Plays a game headless into its first scenario and reports where the player is: for trying a patched room (File 3 feasibility, docs/research/file3-feasibility.md).

    file3_probe.py GAME --out DIR [--patch FILE]... [--scale 2] [--walk 8] [--wait 12] [--hop X,Z]... [--peek ADDR:WORDS]... [--arg=--watch --arg=ADDR:WORDS ...]

GAME      file1 (the bar, "Outbreak") or file2 (the zoo, "Wild Things"); the English patch is laid first, then each --patch in order
--walk    seconds of walking forward (W) after play starts, with a picture before, during and after
--wait    seconds to let the room settle after play starts

Prints one line per measurement: the room number and the player's position (the addresses of tools/bh_autoplay.py's KNOWN), and writes
pictures to DIR/shots and the game's log to DIR/game.log. Muted, no window, one game at a time through the caller's job queue."""
import argparse
import shutil
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402
import bh_autoplay as A  # noqa: E402

SCENARIO = {"file1": 1, "file2": 40, "file3": 40}


def floats(run, address, count):
    return [round(struct.unpack("<f", struct.pack("<I", w))[0], 1) for w in run.peek(address, count)]


def where(run, info):
    room = run.peek(info["room_at"])[0]
    x, z = floats(run, info["player"] + 0x38, 1)[0], floats(run, info["player"] + 0x40, 1)[0]
    hp = run.peek(info["player"] + info["hp"])[0]
    return f"room_word={room:#x} x={x} z={z} hp={hp}"


CHOSEN_SCENARIO = 0x308073     # File 2's byte the scenario select writes the chosen scenario's number to (game_005bee20 copies it to the stage at 0x3137BA when play starts)


def select_keys(number, room=None):
    """The presses on File 3's scenario select to choose `number` (in `room`: through the room browser, whose grid is 5 wide): its columns are File 1's
    and File 2's scenarios in the registry's order, the cursor starts at the first"""
    import bh_file3_registry as reg
    registry = reg.load()
    mine = next(s for s in registry["scenario"] if s["number"] == number)
    column = [s["number"] for s in registry["scenario"] if s["source"] == mine["source"]]
    keys = [lambda r: r.send("snap select_first")] + ([("Right", 0.6)] if mine["source"] == "file2" else []) + [("Down", 0.4)] * column.index(number)
    if room is None:
        return keys + [lambda r: r.send(f"snap select_{number}"), ("E", 5)]
    found = reg.rooms(registry)[number]
    index = [r[0] for r in found].index(room)
    return keys + [("Q", 1.0), lambda r: r.send(f"snap rooms_{number}")] + [("Down", 0.4)] * (index // 5) + [("Right", 0.4)] * (index % 5) + \
        [lambda r: r.send(f"snap rooms_{number}_room{room}"), ("E", 5)]


def choose_scenario(run, number):
    """The scenario select has been answered (File 2): the number it chose is replaced, as File 3's own select does"""
    run.send(f"poke {CHOSEN_SCENARIO:x} {number:x} 1")
    time.sleep(0.5)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=["file1", "file2", "file3"])
    ap.add_argument("--out", required=True)
    ap.add_argument("--patch", action="append", default=[])
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--arg", action="append", default=[], help="another option for the game, e.g. --arg=--watch --arg=4912a0:1 (repeat)")
    ap.add_argument("--hop", action="append", default=[], help="X,Z[,Y]: stand the player there (a door's centre; Y the height the door's area starts at), wait, report the room; repeat for a chain of doors")
    ap.add_argument("--peek", action="append", default=[], help="ADDR:WORDS: print that memory after the room has settled (hex address)")
    ap.add_argument("--peek-end", action="append", default=[], help="ADDR:WORDS: print that memory at the end (after the hops and the walk)")
    ap.add_argument("--as-scenario", type=int, help="File 2 only: the scenario chosen in the select is replaced by this number (the byte the select writes it to, poked once chosen)")
    ap.add_argument("--scenario", type=int, help="File 3: the scenario to choose on its own scenario select (any of config/file3.toml's)")
    ap.add_argument("--room", type=int, help="with --scenario: open the room browser (Q) and start in this room")
    ap.add_argument("--character", type=int, default=0, help="presses of Right on the game's character select before choosing (0: the first character)")
    ap.add_argument("--hop-wait", type=float, help="seconds to wait after each hop (default: --wait)")
    ap.add_argument("--walk", type=float, default=8)
    ap.add_argument("--wait", type=float, default=12)
    a = ap.parse_args()
    folder = Path(a.out)
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n")
    extra = ["--scale", str(a.scale), "--mute"]
    for p in a.patch:
        extra += ["--patch", p]
    extra += a.arg
    run = S.Run(a.game, folder, {}, args=tuple(extra))
    info = A.KNOWN[(a.game, SCENARIO[a.game])]
    try:
        keys = A.keys_for(info["menus"])
        if a.scenario is not None:
            keys = keys[:2] + select_keys(a.scenario, a.room) + keys[4:]       # (title, new game; File 3's select; then the game's own character, partner and difficulty)
        elif a.as_scenario is not None:
            keys = keys[:4] + [lambda r: choose_scenario(r, a.as_scenario)] + keys[4:]       # (after title, new game, Right, the scenario select's confirm)
        if a.character:
            at = next(i for i, k in enumerate(keys) if not callable(k) and k == ("E", 4) and i >= 3)      # (the character select's confirm)
            keys = keys[:at] + [lambda r: r.send("snap character_select")] + [("Right", 0.8)] * a.character + [lambda r: r.send("snap character_chosen")] + keys[at:]
        S.through_menus(run, keys)
        print("in play", flush=True)
        time.sleep(a.wait)
        print("start:", where(run, info), flush=True)
        for spec in a.peek:
            at, _, count = spec.partition(":")
            print(f"peek {at}:", " ".join(f"{w:08x}" for w in run.peek(int(at, 16), int(count or 1))), flush=True)
        run.send("snap 01_start")
        time.sleep(2)
        for n, hop in enumerate(a.hop, 1):
            x, z, *y = (float(v) for v in hop.split(","))
            run.send(f"poke {info['player'] + 0x38:x} {A.float_hex(x)}")
            run.send(f"poke {info['player'] + 0x40:x} {A.float_hex(z)}")
            if y:
                run.send(f"poke {info['player'] + 0x3C:x} {A.float_hex(y[0])}")
            time.sleep(a.hop_wait if a.hop_wait is not None else a.wait)
            print(f"hop {n} ({x}, {z}):", where(run, info), flush=True)
            run.send(f"snap 1{n}_hop")
            time.sleep(2)
        if a.walk > 0:
            run.send(f"key W {a.walk / 2}")
            time.sleep(a.walk / 2 + 0.5)
            print("walking:", where(run, info), flush=True)
            run.send("snap 02_walking")
            run.send(f"key W {a.walk / 2}")
            time.sleep(a.walk / 2 + 0.5)
            print("end:", where(run, info), flush=True)
            run.send("snap 03_end")
            time.sleep(2)
        for spec in a.peek_end:
            at, _, count = spec.partition(":")
            print(f"peek-end {at}:", " ".join(f"{w:08x}" for w in run.peek(int(at, 16), int(count or 1))), flush=True)
    except (OSError, RuntimeError) as error:
        fatal = [line for line in (folder / "game.log").read_text(errors="replace").splitlines() if "fatal" in line]
        print("stopped:", fatal[-1] if fatal else error, flush=True)
        sys.exit(1)
    finally:
        run.quit()


if __name__ == "__main__":
    main()
