#!/usr/bin/env python3
"""A tour of File 3's maps for a video: each scenario is started on File 3's own select and the player is put in each door of a chain of rooms in turn
(the door's own area, so the game changes room as it does for a player), a picture taken in each room.

    file3_tour.py OUT_DIR [--patch FILE.patch] [--scenario N]... [--rooms 9] [--scale 2]

Per scenario one headless game (muted), run one after another by this script (give it to the slot queue as one job). Writes OUT_DIR/<scenario>/shots/*.png and OUT_DIR/list.tsv
(PATH, caption, small caption: file3_video.py's input). The chain: from the room the characters start in, along the doors to rooms not yet seen (the longest simple path
found in the scenario's door graph, `tools/bh_rdt.py`'s areas), `--rooms` rooms at most. A door that does not open (locked by the scenario's script) leaves the
player where he was: the picture is then of that room and the caption says so."""
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import bh_archive as archive  # noqa: E402
import bh_file3_registry as reg  # noqa: E402
import bh_rdt as rdt  # noqa: E402
import bh_studio  # noqa: E402


def door_graph(source, number):
    """{room: [(room it leads to, (x, z, y) of the area's centre and low edge)]} of a scenario's rooms (variant 0): the doors (tag 0) and the exits that name their arrival (tag 1)"""
    pack = archive.Archive(source).open(f"/NETBIO00.DAT/r{number:03d}.afs")
    graph = {}
    for name, node in pack.members():
        m = re.fullmatch(r"r\d{3}(\d\d)00\.rdt", name, re.I)
        if not m:
            continue
        room = rdt.Room(node.read())
        doors = []
        for a in room.areas:
            if a.tag in (0, 1) and a.leads_to is not None:
                xs, zs = [p[0] for p in a.quad], [p[1] for p in a.quad]
                doors.append((a.leads_to, (sum(xs) / 4, sum(zs) / 4, a.height[0] + 10)))
        graph[int(m.group(1))] = doors
    return graph


def traverse(graph, start, limit):
    """A walk through the door graph that sees every room reachable from `start` by its doors (at most `limit` rooms), coming back along the same door to go on:
    [(room entered, the door of the room left that leads there, whether the room is new)]"""
    seen, hops = {start}, []

    def walk(room):
        for to, door in graph.get(room, []):
            if to in graph and to not in seen and len(seen) < limit and any(t == room for t, _ in graph[to]):      # (only where there is a way back)
                seen.add(to)
                hops.append((to, door, True))
                walk(to)
                back = next((c for t, c in graph[to] if t == room), None)
                if back is not None:
                    hops.append((room, back, False))

    walk(start)
    while hops and not hops[-1][2]:          # (no need to walk back at the end)
        hops.pop()
    return hops


def plan(source, number, limit):
    graph = door_graph(source, number)
    start = bh_studio.start_room(source, number)
    if start is None or start not in graph:
        start = min(graph)
    return start, traverse(graph, start, limit)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 1
    out = Path(argv[1])
    patch = argv[argv.index("--patch") + 1] if "--patch" in argv else None
    rooms = int(argv[argv.index("--rooms") + 1]) if "--rooms" in argv else 9
    scale = argv[argv.index("--scale") + 1] if "--scale" in argv else "2"
    only = [int(argv[i + 1]) for i in range(len(argv) - 1) if argv[i] == "--scenario"]
    registry = reg.load()
    lines = []
    for s in registry["scenario"]:
        number = s["number"]
        if only and number not in only:
            continue
        start, hops = plan(s["source"], number, rooms)
        plan_rooms = {start} | {h[0] for h in hops}
        folder = out / f"{number:03d}"
        command = [sys.executable, str(HERE / "file3_probe.py"), "file3", "--out", str(folder), "--scenario", str(number), "--scale", scale, "--wait", "9",
                   "--walk", "1", "--hop-wait", "5"]
        if patch:
            command += ["--patch", patch]
        for _, (x, z, y), _ in hops:
            command += ["--hop", f"{x:.0f},{z:.0f},{y:.0f}"]
        print(f"{s['name']}: start room {start}, {len(hops)} doors", flush=True)
        done = subprocess.run(command, capture_output=True, text=True)
        text = done.stdout
        rooms_seen = [start] + [int(m, 16) & 0xFF for m in re.findall(r"hop \d+ \([^)]*\): room_word=0x([0-9a-f]+)", text)]
        first = re.search(r"start: room_word=0x([0-9a-f]+)", text)
        if first:
            rooms_seen[0] = int(first.group(1), 16) & 0xFF
        shots = folder / "shots"
        pictures = [shots / "01_start.png"] + [shots / f"1{k}_hop.png" for k in range(1, len(hops) + 1)]
        seen = set()
        for room, picture in zip(rooms_seen, pictures):
            if room in seen or not picture.exists():          # (a picture of each room once, as the game says the room was)
                continue
            seen.add(room)
            lines.append(f"{picture}\t{s['name']}\troom {room}   ({'File 1' if s['source'] == 'file1' else 'File 2'}, scenario {number}, {len(seen)} of {len(plan_rooms)} rooms tried)")
        if done.returncode != 0:
            print(f"  stopped: {text.strip().splitlines()[-1] if text.strip() else done.stderr[-200:]}", flush=True)
    (out / "list.tsv").write_text("\n".join(lines) + "\n")
    print(f"{len(lines)} pictures listed in {out / 'list.tsv'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
