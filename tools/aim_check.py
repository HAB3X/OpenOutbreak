#!/usr/bin/env python3
"""Checks first-person free aiming in a running game, headless and muted, and takes the review pictures.

    aim_check.py GAME FOLDER

GAME is file1 (J's Bar, Kevin) or file2 (the zoo). The game is started with the first-person view and free aim on, played to the
scenario's start, then for the nearest enemies: the weapon raised, her heading and the pitch set so the crosshair is on each of
the enemy's hit spheres in turn, a picture, a shot, a picture, and what the enemy's record did. FOLDER gets the pictures
(FOLDER/shots), the game's log (game.log, with the BH_AIM_LOG lines) and report.txt. Runs the build's programs, so build first."""
import math
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as ai  # noqa: E402

LAYOUT = {
    "file1": dict(player=0x476DD0, enemies=0x3FFCA0, size=0xD90, count=140, eye=0x306338, elevation=0xBC8, hp=0x544, weapon=0xC7C, items=0x3967D0),
    "file2": dict(player=0x47BD30, enemies=0x403DB0, size=0xDB0, count=140, eye=0x313548, elevation=0xBE0, hp=0x540, weapon=0xC8C, items=0x397B40),
}
HEADING, ELEVATION, STANCE, WEAPON = 0x92, 0xBC8, 0x08, None


def start(game, folder, options):
    import shutil
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{k} = {v}\n" for k, v in options.items()))
    return ai.Run(game, folder, {"BH_AIM_LOG": "1"}, args=("--mute",))


def to_play(run):
    (ai.to_bar if run.game == "file1" else ai.to_zoo)(run)


def snap(run, name, wait=0.5):
    time.sleep(wait)
    run.send(f"snap {name}")
    time.sleep(0.8)


def peeks(run, requests, timeout=20):
    """Many peeks at once: {address: [words]}"""
    start_line = run.log.read_text(errors="replace").count("\n")
    for address, words in requests:
        run.send(f"peek {address:x} {words}")
    wanted = {f"peek {a:08x}:": a for a, _ in requests}
    got = {}
    end = time.time() + timeout
    while len(got) < len(wanted) and time.time() < end:
        time.sleep(0.1)
        for line in run.log.read_text(errors="replace").split("\n")[start_line:]:
            for tag, address in wanted.items():
                if tag in line and address not in got:
                    got[address] = [int(w, 16) for w in line.split(tag)[1].split()]
    return got


def fl(word):
    return struct.unpack("<f", struct.pack("<I", word))[0]


def s16(word):
    v = word & 0xFFFF
    return v - 0x10000 if v >= 0x8000 else v


class Probe:
    def __init__(self, run):
        self.run, self.L = run, LAYOUT[run.game]

    def words(self, address, n):
        return peeks(self.run, [(address, n)])[address]

    def player(self):
        w = self.words(self.L["player"] + 0x38, 3)
        return [fl(x) for x in w]

    def eye(self):
        return [fl(x) for x in self.words(self.L["eye"], 3)]

    def elevation_degrees(self):
        return s16(self.words(self.L["player"] + self.L["elevation"], 1)[0]) * 360.0 / 65536.0

    def enemies(self):
        """The live enemies: (index, record address, position)"""
        reqs = [(self.L["enemies"] + i * self.L["size"], 1) for i in range(self.L["count"])]
        first = peeks(self.run, reqs)
        live = [i for i in range(self.L["count"]) if first[self.L["enemies"] + i * self.L["size"]][0] & 0xFF]
        out = []
        pos = peeks(self.run, [(self.L["enemies"] + i * self.L["size"] + 0x38, 3) for i in live]) if live else {}
        for i in live:
            a = self.L["enemies"] + i * self.L["size"]
            out.append((i, a, [fl(x) for x in pos[a + 0x38]]))
        return out

    def spheres(self, record):
        """An enemy's hit spheres now: (centre, radius) each"""
        head = self.words(record + 0x1D8, 4)  # +0x1D8 table, +0x1DC centres, +0x1E0 count
        table, centres, n = head[0], head[1], head[2] & 0xFF
        if not table or not centres or not n or n > 16:
            return []
        got = peeks(self.run, [(centres, 3 * n), (table, 5 * n)])
        c, t = got[centres], got[table]
        return [([fl(c[3 * k + j]) for j in range(3)], fl(t[5 * k + 3])) for k in range(n)]

    def rounds(self):
        """The rounds in the weapon in her hand"""
        item = self.words(self.L["player"] + self.L["weapon"], 1)[0] & 0xFF
        return item, s16(self.words(self.L["items"] + item * 0x3C + 0x24, 1)[0])

    def record_words(self, record, n=0x180):
        return self.words(record, n)


def log_lines(run, since, prefix="[ps2] aim:"):
    lines = run.log.read_text(errors="replace").split("\n")
    return [line for line in lines[since:] if "aim:" in line], len(lines)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    game, folder = sys.argv[1], Path(sys.argv[2])
    options = {"Camera: View": "First person", "Camera: Free aim": "On", "Camera: Aim crosshair": "Cross"}
    run = start(game, folder, options)
    report = open(folder / "report.txt", "w")

    def say(text):
        print(text, flush=True)
        report.write(text + "\n")
        report.flush()

    try:
        to_play(run)
        time.sleep(25)  # the scenario's opening
        p = Probe(run)
        L = LAYOUT[game]
        snap(run, "00-start")
        say(f"in hand at the start: {p.rounds()} (item, rounds); words round it: "
            f"{[hex(w) for w in p.words(L['player'] + L['weapon'] - 4, 8)]}")
        # The pistol sits in the status screen's weapon slot but is not in her hand: START opens the screen, the cursor goes down to
        # the weapon slot and circle takes it (pictures of every step for the review)
        run.send("key Tab 0.3")
        time.sleep(2.0)
        snap(run, "00-status-0", wait=0.2)
        for step, keys in enumerate(["Down", "Down", "Down", "E", "E"], start=1):
            if p.rounds()[0]:
                break
            run.send(f"key {keys} 0.25")
            time.sleep(1.0)
            snap(run, f"00-status-{step}-{keys}", wait=0.2)
        for _ in range(6):
            if ai.in_play(run):
                break
            run.send("key Tab 0.3")
            time.sleep(2.0)
        say(f"in hand after the status screen: {p.rounds()} (item, rounds)")
        player = p.player()
        enemies = p.enemies()
        say(f"player {player}; enemies live: {[(i, [round(v) for v in pos]) for i, _, pos in enemies]}")
        if not enemies:
            say("no live enemy: waiting 40 s more")
            time.sleep(40)
            enemies = p.enemies()
            say(f"enemies live: {[(i, [round(v) for v in pos]) for i, _, pos in enemies]}")
        enemies.sort(key=lambda e: (e[2][0] - player[0]) ** 2 + (e[2][2] - player[2]) ** 2)
        run.send("key Q 150")  # the weapon readied forward (R2), held for the whole check
        time.sleep(2.0)
        snap(run, "01-raised")
        # calibrate the mouse: counts a degree of pitch
        run.send("move 0 -4000")
        time.sleep(0.8)
        top = p.elevation_degrees()
        run.send("move 0 100")
        time.sleep(0.8)
        after = p.elevation_degrees()
        per_count = (top - after) / 100.0 or 0.1
        say(f"stance {p.words(L['player'] + 8, 1)[0] & 0xFF} eye {[round(v) for v in p.eye()]}")
        say(f"elevation at the top {top:.1f} degrees; 100 counts down {top - after:.1f} degrees")
        snap(run, "02-looking-up")
        run.send("move 0 4000")
        time.sleep(0.8)
        say(f"elevation at the bottom {p.elevation_degrees():.1f}")
        snap(run, "03-looking-down")
        # the keyboard's look (the controls "First person: look up" I and down K): held for half a second each
        before = p.elevation_degrees()
        run.send("key I 0.5")
        time.sleep(1.2)
        up = p.elevation_degrees()
        run.send("key K 0.3")
        time.sleep(1.2)
        say(f"keyboard look: elevation {before:.1f} -> I held {up:.1f} -> K held {p.elevation_degrees():.1f}")
        shot = 4
        for index, record, pos in enemies[:1]:
            for sphere_name, pick in (("body", None), ("highest", max), ("lowest", min)):
                # the enemy is put 700 units in front of her (its record's place, and the place before), then its spheres follow
                heading = (p.words(L["player"] + HEADING - 2, 1)[0] >> 16) & 0xFFFF
                here = p.player()
                ex = here[0] + math.sin(heading * 2 * math.pi / 65536) * 700
                ez = here[2] + math.cos(heading * 2 * math.pi / 65536) * 700
                for offset, value in ((0x38, ex), (0x40, ez), (0x44, ex), (0x4C, ez), (0x80, ex), (0x88, ez)):
                    run.send(f"pokef {record + offset:x} {value}")
                time.sleep(0.9)
                spheres = p.spheres(record)
                if not spheres:
                    say(f"enemy {index}: no hit spheres")
                    break
                eye = p.eye()
                if pick is None:
                    centre, radius = spheres[len(spheres) // 2]
                else:
                    centre, radius = pick(spheres, key=lambda s: s[0][1])
                dx, dy, dz = centre[0] - eye[0], centre[1] - eye[1], centre[2] - eye[2]
                yaw = math.atan2(dx, dz) * 65536 / (2 * math.pi)
                pitch = math.degrees(math.atan2(dy, math.hypot(dx, dz)))
                run.send(f"poke {L['player'] + HEADING:x} {int(round(yaw)) & 0xFFFF:x} 2")
                time.sleep(0.5)
                now = p.elevation_degrees()
                counts = (now - pitch) / per_count if per_count else 0
                run.send(f"move 0 {counts:.0f}")
                time.sleep(0.8)
                before_rec = p.record_words(record)
                line0 = run.log.read_text(errors="replace").count("\n")
                snap(run, f"{shot:02d}-enemy{index}-{sphere_name}-aimed")
                ammo_before = p.rounds()
                hp_before = s16(p.words(record + L["hp"], 1)[0])
                run.send("key E 0.25")
                time.sleep(0.6)
                say(f"   weapon and rounds {ammo_before} -> {p.rounds()}; enemy hit points {hp_before} -> "
                    f"{s16(p.words(record + L['hp'], 1)[0])} (shot a moment later)")
                snap(run, f"{shot:02d}-enemy{index}-{sphere_name}-shot", wait=0.1)
                time.sleep(1.2)
                say(f"   enemy hit points a moment later {s16(p.words(record + L['hp'], 1)[0])}")
                after_rec = p.record_words(record)
                changed = [(k * 4, before_rec[k], after_rec[k]) for k in range(len(before_rec)) if before_rec[k] != after_rec[k]]
                lines, _ = log_lines(run, line0)
                say(f"-- enemy {index} {sphere_name} sphere at {[round(v) for v in centre]} r {radius:.0f}; wanted yaw {yaw:.0f} "
                    f"pitch {pitch:.1f} (elevation now {p.elevation_degrees():.1f})")
                for line in lines[-6:]:
                    say("   " + line.strip())
                say("   record words changed: " + ", ".join(f"+{o:x}:{a:08x}->{b:08x}" for o, a, b in changed[:24]))
                shot += 1
        # shots at different heights at a wall or the open room: the crosshair over nothing
        run.send("poke %x 0 2" % (L["player"] + HEADING))
        for name, move in (("up", -1000), ("middle", 4000), ("down", 5000)):
            run.send(f"move 0 {move}")
            time.sleep(0.8)
            if name == "middle":
                run.send(f"move 0 {-int(40 / per_count)}")
                time.sleep(0.8)
            snap(run, f"{shot:02d}-wall-{name}-aimed")
            run.send("key E 0.25")
            time.sleep(0.4)
            snap(run, f"{shot:02d}-wall-{name}-shot", wait=0.1)
            time.sleep(1.2)
            shot += 1
        snap(run, "99-end")
        # the pause's settings screen on the Camera tab, scrolled to the First person: aiming rows (30 rows below View)
        run.send("key Escape 0.3")
        time.sleep(2.5)
        snap(run, "pause-0", wait=0.4)
        run.send("key Right 0.2")
        time.sleep(0.6)
        for _ in range(30):
            run.send("key Down 0.1")
            time.sleep(0.25)
        snap(run, "pause-aim-rows", wait=0.5)
        for _ in range(4):
            run.send("key Down 0.1")
            time.sleep(0.25)
        snap(run, "pause-aim-rows-end", wait=0.5)
    finally:
        run.quit()
        report.close()


if __name__ == "__main__":
    main()
