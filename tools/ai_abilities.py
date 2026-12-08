#!/usr/bin/env python3
"""Checks the Improved partner AI's abilities in play, headless, one game and one ability at a time, from the AI log
(BH_AI_LOG) and the games' memory (src/partner_ai.cpp's Layouts), and prints what it saw.

    ai_abilities.py GAME CHECK [--set "Tab: Name = Label" ...] [--out DIR] [--seconds N]

GAME   file1 (Outbreak: J's Bar, Kevin) or file2 (Wild Things: the zoo gate)
CHECK  dump     the characters' hit points, items in hand and carried, and the items' classes
       heal     a partner at 35% hit points that carries a recovery item: does it use one (Use healing)
       share    the player at 25%: does a partner give a recovery item (Share items); and with the player's gun emptied,
                ammunition
       keys     a key item put in a partner's slots: is it handed to the player (Key items = Hand to you)
       follow   the player walks away and stands: the partners' distance from them (Follow distance)
       commands "This way!" from afar: how long the partners take to come (Obey commands)
       doors    the player goes through a door: do the partners follow into the next room (Open doors)
       fight    zombies come to a standing player: when each partner first shoots (Aggression, Use weapons)
--set  option rows set in the options file, each "Tab: Name = Label" (the game's own: Gameplay: Partner AI = Improved)"""
import argparse
import json
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402

LAYOUTS = {
    "file1": dict(chars=0x476DD0, size=0x10E0, hp=0x544, hand=0xC7C, pack=0xC84, items=0x3967D0, classes=0x716980,
                  room=0x1E2, pos=0x38),
    "file2": dict(chars=0x47BD30, size=0x1100, hp=0x540, hand=0xC8C, pack=0xC94, items=0x397B40, classes=0x75D100,
                  room=0x1E2, pos=0x38),
}


class Game:
    def __init__(self, name, run):
        self.name, self.run, self.L = name, run, LAYOUTS[name]

    def u8(self, address):
        return S.byte(self.run, address)

    def u16(self, address):
        return self.u8(address) | self.u8(address + 1) << 8

    def s16(self, address):
        v = self.u16(address)
        return v - 0x10000 if v >= 0x8000 else v

    def u32(self, address):
        return self.run.peek(address)[0]

    def record(self, n):
        return self.L["chars"] + self.L["size"] * n

    def poke(self, address, value, size):
        self.run.send(f"poke {address:x} {value:x} {size}")
        time.sleep(0.3)

    def hp(self, n):
        a = self.record(n) + self.L["hp"]
        return self.s16(a), self.s16(a + 2)

    def pack(self, n):
        return [self.u8(self.record(n) + self.L["pack"] + k) for k in range(9)]

    def hand(self, n):
        return self.u8(self.record(n) + self.L["hand"])

    def item_class_flags(self, item):
        at = self.L["items"] + 0x3C * item
        if item == 0 or self.u8(at) == 0 or self.u8(at + 0x2B) == 0xFF:
            return 0
        return self.u32(self.L["classes"] + 0x18 * self.u8(at + 0x2B))

    def rounds(self, item):
        return self.s16(self.L["items"] + 0x3C * item + 0x24)

    def describe(self, n):
        hp, most = self.hp(n)
        pack = [(i, hex(self.item_class_flags(i)), self.rounds(i)) for i in self.pack(n) if i]
        return f"c{n} hp {hp}/{most} hand {self.hand(n)} pack {pack}"


def start(name, settings, folder):
    folder = Path(folder)
    import shutil
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + "".join(f"{s}\n" for s in settings))
    log = folder / "ai.log"
    run = S.Run(name, folder, {"BH_AI_LOG": str(log)})
    (S.to_bar if name == "file1" else S.to_zoo)(run)
    return run, log


def events(log, since=0.0):
    out = []
    for line in log.read_text(errors="replace").splitlines():
        if line.startswith("E t="):
            t = float(line.split()[1][2:])
            if t >= since:
                out.append(line)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("check")
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--out", default="/private/tmp/claude-501/partner-ai/run")
    ap.add_argument("--seconds", type=float, default=30)
    a = ap.parse_args()
    run, log = start(a.game, a.set, a.out)
    g = Game(a.game, run)
    try:
        CHECKS[a.check](g, log, a)
    finally:
        run.quit()


def dump(g, log, a):
    S.wait_game(log, 3)
    for n in range(4):
        print(g.describe(n))
    base = g.L["items"]
    words = g.run.peek(base, 0x3C // 4 * 64)
    for i in range(64):
        w = words[i * 15:(i + 1) * 15]
        if w[0] & 0xFF:
            number = (w[1] >> 16) & 0xFFFF
            owner = w[10] & 0xFFFF
            cls = (w[10] >> 24) & 0xFF
            flags = g.item_class_flags(i)
            print(f"item {i}: number {number} owner {owner} class {cls} flags {flags:#x} rounds {w[9] & 0xFFFF}")


def watch(g, log, seconds, wanted, every=1.0):
    """Waits up to `seconds` of game time for an event line containing `wanted`; returns the lines seen from now."""
    start = S.log_time(log)
    while S.log_time(log) < start + seconds:
        lines = events(log, start)
        if any(wanted in line for line in lines):
            break
        time.sleep(every)
    return events(log, start)


def hp_set(g, n, share):
    now, most = g.hp(n)
    g.poke(g.record(n) + g.L["hp"], int(most * share), 2)


def share(g, log, a):
    """The player at 25% hit points with a partner carrying a recovery item beside them."""
    S.wait_game(log, 5)
    before = [g.describe(n) for n in range(3)]
    hp_set(g, 0, 0.25)
    seen = watch(g, log, min(a.seconds, 30), "give recovery item")
    after = [g.describe(n) for n in range(3)]
    print("before:", *before, sep="\n  ")
    print("after:", *after, sep="\n  ")
    print("events:", *[l for l in seen if "give" in l or "heal" in l], sep="\n  ")


def sharefull(g, log, a):
    """The share check with the player's first two slots filled (items put there): a partner can give them an item only if their
    slots (Your item slots) leave room"""
    S.wait_game(log, 3)
    base = g.record(0) + g.L["pack"]
    g.poke(base, 81 if g.name == "file1" else 126, 1)
    g.poke(base + 1, 82 if g.name == "file1" else 127, 1)
    print("player's slots now", g.pack(0))
    share(g, log, a)


def doors(g, log, a):
    """A partner made to be in another room than the player's (its room field set, again and again for a few seconds): the
    director's decision about it (Partner uses doors): coming after the player, or leaving it to the game"""
    S.wait_game(log, 5)
    who = 1
    room = g.s16(g.record(0) + g.L["room"])
    start = S.log_time(log)
    print(f"player in room {room}; partner {who}'s room set to {room + 1} for 4 s")
    for _ in range(40):
        g.run.send(f"poke {g.record(who) + g.L['room']:x} {room + 1:x} 2")
        time.sleep(0.1)
    S.wait_game(log, 3)
    for line in events(log, start):
        if f"c={who} decide" in line:
            print(" ", line[:150])


def ammo(g, log, a):
    """The player's gun in hand emptied, a partner carrying ammunition for it."""
    S.wait_game(log, 5)
    gun = next((i for i in g.pack(0) if i and g.item_class_flags(i) & 0xE000), 0)
    print("player's gun", gun, "partners:", [g.describe(n) for n in (1, 2)])
    g.poke(g.record(0) + g.L["hand"], gun, 1)
    g.poke(g.L["items"] + 0x3C * gun + 0x24, 0, 2)
    # the player's own spare magazine emptied; a partner's magazine made one that loads the player's gun (the same item number and
    # class as the player's magazine: the game's combining then calls them a pair), as if the partner had found one
    own = next(i for i in g.pack(0) if i and i != gun and g.item_class_flags(i) & 0x400)
    donor = next(i for n in (1, 2) for i in g.pack(n) if i and g.item_class_flags(i) & 0x400)
    g.poke(g.L["items"] + 0x3C * own + 0x24, 0, 2)
    g.poke(g.L["items"] + 0x3C * donor + 6, g.u16(g.L["items"] + 0x3C * own + 6), 2)
    g.poke(g.L["items"] + 0x3C * donor + 0x2B, g.u8(g.L["items"] + 0x3C * own + 0x2B), 1)
    print("magazines: the player's", own, "emptied; a partner's", donor, "now the same kind")
    seen = watch(g, log, a.seconds, "give ammunition")
    print("after:", *[g.describe(n) for n in range(3)], sep="\n  ")
    print("gun rounds", g.rounds(gun))
    print("events:", *[l for l in seen if "give" in l], sep="\n  ")


def heal(g, log, a):
    """A partner at 35% hit points that carries a recovery item."""
    S.wait_game(log, 5)
    who = next((n for n in (1, 2) if any(g.item_class_flags(i) & 4 and not g.item_class_flags(i) & 1 for i in g.pack(n) if i)), None)
    if who is None:
        print("no partner carries a recovery item now")
        return
    print("before:", g.describe(who))
    hp_set(g, who, 0.35)
    seen = watch(g, log, min(a.seconds, 30), f"c={who} did use recovery")
    print("after:", g.describe(who))
    print("events:", *[l for l in seen if "heal" in l or "item plan" in l], sep="\n  ")


def keys(g, log, a):
    """The key items partners carry or find: handed over (Key items = Hand to you), kept, or left."""
    S.wait_game(log, 5)
    print("before:", *[g.describe(n) for n in range(3)], sep="\n  ")
    seen = watch(g, log, a.seconds, "hand over key item")
    print("after:", *[g.describe(n) for n in range(3)], sep="\n  ")
    print("events:", *[l for l in seen if "give" in l or "hand over" in l or "pick up" in l], sep="\n  ")


def player_position(g):
    import struct
    x, y, z = struct.unpack("<3f", b"".join(w.to_bytes(4, "little") for w in g.run.peek(g.record(0) + g.L["pos"], 3)))
    return x, z


def run_off(g, seconds):
    """The player runs in the first direction (W, S, A, D) that takes them 600 or more from where they were; returns the key"""
    x0, z0 = player_position(g)
    for key in ("W", "S", "A", "D"):
        g.run.key(f"Left_Shift+{key}", seconds)
        x, z = player_position(g)
        if ((x - x0) ** 2 + (z - z0) ** 2) ** 0.5 >= 600:
            return key
    return None


def distances(log, start, end):
    """Each partner's distance from the player in the AI log's samples between two game times: {partner: [distances]}"""
    out = {}
    for line in log.read_text(errors="replace").splitlines():
        if line.startswith("S t="):
            f = dict(w.split("=", 1) for w in line.split()[1:] if "=" in w)
            t = float(f["t"])
            if start <= t <= end and f["room"] == f["proom"]:
                out.setdefault(int(f["c"]), []).append(float(f["d"]))
    return out


def summary(values):
    values = sorted(values)
    return f"median {values[len(values) // 2]:.0f}, max {values[-1]:.0f} ({len(values)} samples)" if values else "no samples"


def follow(g, log, a):
    """The player runs away for a few seconds and stands: how far the partners stay (Partner follow range)."""
    S.wait_game(log, 5)
    run = g.run
    print("the player ran off with", run_off(g, 2.0))
    ran = S.log_time(log)
    S.wait_game(log, a.seconds)
    for who, values in sorted(distances(log, ran + a.seconds - 10, ran + a.seconds).items()):
        print(f"partner {who} from the player while they stand, in the last 10 s: {summary(values)}")


def commands(g, log, a):
    """The player runs away, then calls "This way!": the time each partner takes to come within 300 (Partner obeys calls)."""
    S.wait_game(log, 5)
    run = g.run
    print("the player ran off with", run_off(g, 2.5))
    called = S.log_time(log)
    run.key("2")  # "This way!"
    S.wait_game(log, a.seconds)
    rows = {}
    for line in log.read_text(errors="replace").splitlines():
        if line.startswith("S t="):
            f = dict(w.split("=", 1) for w in line.split()[1:] if "=" in w)
            if float(f["t"]) >= called and f["room"] == f["proom"]:
                rows.setdefault(int(f["c"]), []).append((float(f["t"]) - called, float(f["d"])))
    for who, values in sorted(rows.items()):
        came = next((t for t, d in values if d < 300), None)
        print(f"partner {who}: distance when called {values[0][1]:.0f}; within 300 after {came if came is None else round(came, 1)} s; "
              f"distance 10 s on {next((d for t, d in values if t >= 10), values[-1][1]):.0f}")


def tour(g, log, a):
    """Several checks in one game, before the enemies come in: the player running off and standing (Partner follow range), "This
    way!" from afar (Partner obeys calls); then the player hurt (Partner gives items) and a partner hurt (Partners heal
    themselves)"""
    import copy
    short = copy.copy(a)
    short.seconds = 16
    S.wait_game(log, 3)
    follow(g, log, short)
    print("--")
    commands(g, log, short)
    print("--")
    if any(g.item_class_flags(i) & 4 and not g.item_class_flags(i) & 1 for n in (1, 2) for i in g.pack(n) if i):
        share(g, log, a)
        hp_set(g, 0, 1.0)
        print("--")
        heal(g, log, a)


CHECKS = {"doors": doors, "sharefull": sharefull, "tour": tour, "follow": follow, "commands": commands, "dump": dump, "share": share, "ammo": ammo, "heal": heal, "keys": keys}

if __name__ == "__main__":
    main()
