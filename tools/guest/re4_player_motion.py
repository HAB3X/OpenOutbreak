#!/usr/bin/env python3
"""Leon's motions and Ada's (Resident Evil 4) on Outbreak's eight player characters, put in each one's motion banks: the men
(Kevin, Mark, Jim, George, David) get Leon's, the women (Alyssa, Yoko, Cindy) Ada's.

    re4_player_motion.py RE4_ISO OUT_DIR      each motion baked for each body (BODY_ID_lower.bin, BODY_ID_upper.bin)

The bodies (BODIES): Leon's pack is pl00.dat, Ada's pl02.dat (the decomp's player modules: pl02's REL is Ada's, its adaHair2P
and adaHolsterAt, and pl0b and pl0c are copies of it, her costumes). A player pack's entries are the decomp's PL_ARC_PTR numbers
less 4 in Leon's, as in the enemies' packs, and less 3 in Ada's, which has one more model first: her door motion (0x1E) is her
entry 27 (50 frames, as Leon's 26), her wide jump over (0x53) her 80 with its sequence (0x54) at 81, her push (0x20, 0x21, 0x22,
0x31) her 29, 30, 31 and 46, the rack's motion (0x59) her 86, travelling 400 mm as her push does. Each skeleton's first 26
bones are laid out alike (Ada's parents and bind places read so: her pelvis at 1127 mm, Leon's at 1140), which are the ones
outbreak_enemy's layout uses, so either body's motion is baked onto a character node for node: world matrices from
re4_motion.posed on that body's skeleton, each node's turn relative to its parent's, Rz * Ry * Rx, whole-number keys, the upper
body cut to the 12 tracks a player's upper body motion has. The hips' place is scaled from the body's pelvis to the
character's hips (all eight costumes' AHI: 110 cm, the same 36 or 43 node layout, no rest turns; the women's arms and legs a
little shorter). Node 1's travel is left out: RE4 moves the player by a motion's null joint (motion.cpp's MotionAddSpeed), never
by the feet, and the runtime does that.

Where RE4 has no motion of Ada's for an action, Leon's is played on her skeleton: the Ganado's grabs (em10.cpp plays em10.dat's
0x297-0x29B for whoever it holds: every Ganado pack has the same five), the chainsaw's (0x101-0x103 the same way) and the crank
(r202.cpp's, a room of Leon's). The chainsaw's failed mash is each body's own (its pack's 0x4C).

Each character's motion banks are romdata.afs's plNN_tbl.bin and plNN_pc_NNN.bin (22 of them), NN the character (0 Kevin, 1
Mark, 2 Jim, 3 George, 4 David, 5 Alyssa, 6 Yoko, 7 Cindy: the record's +3; the bar's partners read 1 and 2). A player bank
keeps five entries per motion id (lower body, upper body, face, two hands; the loaded bank's byte +1 is 5 (0x4A8180 in the bar)
and its id-to-index halfwords step by 5), id = table * 100 + group, and the game's bank loader (GAME.BIN 0x1D4880) makes a
handle for every entry that isn't -1, whatever an action table names: pl00_pc_000.bin's ids are exactly the 100-107, 300-302
and 370-379 Kevin has in the bar. So each motion goes in as a new id (MOTIONS), the same in every character's banks: its lower
and upper body motions added at the end of each bank (word aligned, as the banks' motions are), the id's group naming them and
its face and hands left -1, as groups 100-102 are on the disc. The ids (table 6's, DOOR_MOTION on) are free in all 176 banks
and named by no action table; where a bank's table 6 holds fewer than their groups, it's laid out again at the bank's end with
the rest -1 and its head's place moved to it. Nothing else in a bank moves.
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_archive as archive  # noqa: E402
import bh_motion  # noqa: E402
import outbreak_enemy  # noqa: E402
import re4_bin  # noqa: E402
import re4_motion  # noqa: E402
import re4_objects  # noqa: E402

# The bodies: each one's pack and how much less than the decomp's PL_ARC_PTR numbers its entries are
BODIES = {"leon": {"pack": "pl00.dat", "less": 4}, "ada": {"pack": "pl02.dat", "less": 3}}
# Outbreak's characters (the record's +3) and whose motions each plays
CHARACTERS = {0: ("Kevin", "leon"), 1: ("Mark", "leon"), 2: ("Jim", "leon"), 3: ("George", "leon"), 4: ("David", "leon"),
              5: ("Alyssa", "ada"), 6: ("Yoko", "ada"), 7: ("Cindy", "ada")}
# emdoor.cpp plemDoorOpen: the player plays the player archive's motion 0x1E while the door plays 0x1F
DOOR_OPEN = 0x1E
# The Ganado's grabs as the player plays them (em10.cpp, from the Ganado's own pack, em10.dat, whose entries are the decomp's
# numbers less 4): strangled (plem10_NeckHang case 0, 0x297), the mash failed and thrown (0x298, hurt at frame 37), the mash won
# and the kick-off (0x299), held from behind (plem10_Backhold, 0x29A) and breaking free from behind (0x29B)
GANADO_PACK = "em10.dat"
GRAB_ORDER = ("strangled", "thrown", "kick_off", "held_behind", "free_behind")
GRABS = {name: 0x297 + i - 4 for i, name in enumerate(GRAB_ORDER)}
# A chainsaw Ganado's kills as the player plays them (em10.cpp): struggling with the saw at the neck (plem10_C_SawHit case 0,
# em10's 0x101), breaking free (case 2, 0x102), the overhead critical's decapitation (plem10_C_SawCriHit, 0x103), and the death
# when the mash fails (case 4: the player's own pack's 0x4C with its sequence 0x4D, a frame a game frame: Leon's pl00 and Ada's
# pl02 each have one)
CHAINSAW_ORDER = ("struggling", "free", "decapitated", "died")
CHAINSAW_GANADO = {"struggling": 0x101 - 4, "free": 0x102 - 4, "decapitated": 0x103 - 4}
CHAINSAW_DEATH = 0x4C
# A Colmillo's attacks as the player plays them (em22.cpp, from its own pack, em22.dat, the decomp's numbers less 4): knocked down
# under it (plem22_JumpAtkHit case 0, 0x35), struggling with its bite (case 2, 0x36), throwing it off and getting up (case 4, 0x37),
# the bite that kills (case 6, 0x38), and its parasites' lash (plem22_ParaAtkHit, 0x4D)
DOG_PACK = "em22.dat"
DOG_ORDER = ("pinned", "bitten", "kick_off", "died", "lashed")
DOG_ATTACKS = {"pinned": 0x35 - 4, "bitten": 0x36 - 4, "kick_off": 0x37 - 4, "died": 0x38 - 4, "lashed": 0x4D - 4}
# A Novistador's attacks as the player plays them (em2d.cpp, from its own pack, em2d.dat, the decomp's numbers less 4): grabbed by
# the face (plem2d_JumpAtkHit case 0, 0x5F), tearing it off (case 2, 0x63), bitten when the tearing fails (case 6, 0x61), tearing
# it off after the bite (case 8, 0x62), the bite that kills (case 10, 0x64), and knocked down by its leap (plem2d_JumpKickHit,
# 0x66)
# The Armadura's kick and its parasite's bite as the player plays them (em3c.cpp's plemDmMStar and obj16.cpp's, from em3c.dat:
# the knock-down, 0x61)
ARMADURA_PACK = "em3c.dat"
ARMADURA_KNOCKED = 0x61 - 4
NOVISTADOR_PACK = "em2d.dat"
NOVISTADOR_ORDER = ("grabbed", "thrown_off", "bitten", "bitten_off", "died", "knocked")
NOVISTADOR_ATTACKS = {"grabbed": 0x5F - 4, "thrown_off": 0x63 - 4, "bitten": 0x61 - 4, "bitten_off": 0x62 - 4, "died": 0x64 - 4,
                      "knocked": 0x66 - 4}
# The motion ids, table * 100 + group: table 6, which no action table names and no bank holds but for 688 (the bar's memory:
# the 12 action tables at 0x6F4B70's pointers, 541 entries, picked by the record's +3, the slot; the partners' name table 1's
# 110-123, 130-136 and 140-147, so ids there would be played by a partner's action that finds nothing on the disc: partners
# were seen asking for 133 and 134, which no bank holds). Every bank has tables 0-7; table 6 is laid out again where it's short
DOOR_MOTION = 600
JUMP_OVER_MOTION = 601
# pushing a rack: taking hold, pushing, letting go and blocked, from this id on in PUSH_ORDER
PUSH_MOTIONS = 602
PUSH_ORDER = ("hold", "push", "release", "stuck")
# a Ganado's grabs, from this id on in GRAB_ORDER
GRAB_MOTIONS = 606
# turning a crank (re4_objects.CRANK: r202.dat's own motion)
CRANK_MOTION = 611
# a chainsaw Ganado's kills, from this id on in CHAINSAW_ORDER
CHAINSAW_MOTIONS = 612
# a Colmillo's attacks, from this id on in DOG_ORDER
DOG_MOTIONS = 616
# a Novistador's attacks, from this id on in NOVISTADOR_ORDER
NOVISTADOR_MOTIONS = 621
# the Armadura's knock-down
ARMADURA_MOTION = 627
GROUP = 5                   # a player bank's entries per motion id: lower body, upper body, face, two hands
# Outbreak plays a player's motion 2 of its frames a game frame (measured in the bar: Kevin's standing motion went from frame 16 to
# 40 in 12 game frames, the counter at 0x23BA98; the record's +484 is the frame, +488 the motion's length); RE4 plays its motions
# a frame a game frame, so RE4's are stretched to twice their frames, to take as long as RE4's
FRAMES_A_GAME_FRAME = 2
HIPS = 110.0                # every character's costume's node 2's height (cm)
UPPER_TRACKS = 12           # a player's upper body motion: nodes 10-21 (the characters' banks)


def motions(body):
    """{motion id: (pack, entry)} of the body's motions (each played on that body's skeleton)"""
    own = lambda decomp: (BODIES[body]["pack"], decomp - BODIES[body]["less"])
    return {DOOR_MOTION: own(DOOR_OPEN), JUMP_OVER_MOTION: own(re4_objects.JUMP_OVER["motion"][body]),
            **{PUSH_MOTIONS + i: own(re4_objects.PUSH["motions"][name]) for i, name in enumerate(PUSH_ORDER)},
            **{GRAB_MOTIONS + i: (GANADO_PACK, GRABS[name]) for i, name in enumerate(GRAB_ORDER)},
            CRANK_MOTION: (re4_objects.CRANK["room"], re4_objects.CRANK["player_motion"]),
            **{CHAINSAW_MOTIONS + i: (GANADO_PACK, CHAINSAW_GANADO[name]) for i, name in enumerate(CHAINSAW_ORDER[:3])},
            CHAINSAW_MOTIONS + 3: own(CHAINSAW_DEATH),
            **{DOG_MOTIONS + i: (DOG_PACK, DOG_ATTACKS[name]) for i, name in enumerate(DOG_ORDER)},
            **{NOVISTADOR_MOTIONS + i: (NOVISTADOR_PACK, NOVISTADOR_ATTACKS[name]) for i, name in enumerate(NOVISTADOR_ORDER)},
            ARMADURA_MOTION: (ARMADURA_PACK, ARMADURA_KNOCKED)}


_entries = {}


def pack_entries(packs, pack):
    """the entries of the pack `pack` (read once a disc)"""
    key = (id(packs), pack)
    if key not in _entries:
        _entries[key] = re4_objects.pack_entries(next(node for n, node in packs.members if n == pack and node.size).read())
    return _entries[key]


def bones(packs, body):
    """the body's bones (re4_bin.read's: its pack's first entry)"""
    return re4_bin.read(pack_entries(packs, BODIES[body]["pack"])[0][1])[0]


def pack_motion(packs, entry, pack):
    """the FCV of a pack's entry `entry`"""
    tag, data = pack_entries(packs, pack)[entry]
    if tag != "FCV":
        raise ValueError(f"{pack} entry {entry} is a {tag}, not a motion")
    return data


def body_motion(packs, body, decomp):
    """the FCV of the body's own pack's PL_ARC_PTR number `decomp`"""
    return pack_motion(packs, decomp - BODIES[body]["less"], BODIES[body]["pack"])


def for_character(packs, body, data, step=2):
    """(lower, upper) bh_motion.Motion of the motion `data` (an FCV) posed on the body's skeleton, on a character's (every one's
    hips at HIPS), a key every `step` of RE4's frames"""
    skeleton = bones(packs, body)
    layout = outbreak_enemy.nodes(skeleton)
    motion = re4_motion.Motion(data)
    lower, upper = outbreak_enemy.motions(layout, skeleton, motion, step=step * FRAMES_A_GAME_FRAME, length=motion.last * FRAMES_A_GAME_FRAME,
                                          whole=True, upper_tracks=UPPER_TRACKS)
    pelvis = re4_bin.joint(skeleton, 0)[1] / 10
    return _lower_for_character(lower, HIPS / pelvis), upper


def _lower_for_character(motion, ratio):
    """the lower body motion with node 1's travel left out and node 2's place (the hips') scaled by `ratio`"""
    tracks = [list(t) for t in motion.tracks]
    tracks[1] = []
    scaled = []
    for c in tracks[2]:
        if c.kind[0] != "place":
            scaled.append(c)
            continue
        values = [(k[0] * c.unit * ratio, k[1]) for k in c.keys]
        scaled.append(bh_motion.Channel.made11(c.bit, values) if c.layout == 0x11 else bh_motion.Channel.made21(c.bit, values))
    tracks[2] = scaled
    return bh_motion.Motion.made(tracks)


def body_motions(packs, body):
    """{motion id: (lower, upper) bh_motion.Motion} of the body's motions (motions())"""
    return {motion_id: for_character(packs, body, pack_motion(packs, entry, pack)) for motion_id, (pack, entry) in motions(body).items()}


def _room_for(data, table, entries):
    """the bank `data` (a bytearray) with its table `table` holding at least `entries`: laid out again at its end when it's shorter,
    the rest -1, the head's count and place moved to it"""
    at, count = bh_motion.tables(data)[table]
    if count >= entries:
        return
    data += bytes(-len(data) % 4)
    old = struct.unpack_from(f"<{count}i", data, at)
    where = len(data)
    data += struct.pack(f"<{entries}i", *old, *([-1] * (entries - count)))
    struct.pack_into("<2I", data, 16 + 8 * (table - 1), entries, where)


def character_banks(game, packs):
    """{("romdata.afs", member): bytes} of every character's motion banks with their body's motions added"""
    baked = {body: {i: tuple(m.encode() for m in pair) for i, pair in body_motions(packs, body).items()} for body in BODIES}
    out = {}
    for name, node in archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members():
        low = name.lower()
        if not (len(low) > 5 and low[:3] == "pl0" and low[3].isdigit() and (low[4:] == "_tbl.bin" or low[4:].startswith("_pc_"))):
            continue
        character = int(low[3])
        if character not in CHARACTERS:
            continue
        out[("romdata.afs", name)] = with_motions(node.read(), baked[CHARACTERS[character][1]], name)
    return out


def with_motions(bank, motions, name="the bank"):
    """the bank file `bank` with `motions` {motion id: (lower, upper) encoded} added, each id's lower and upper body entries
    pointing at them (at the bank's end, word aligned) and its face and hands left -1; an id the bank already has is an error"""
    data = bytearray(bank)
    for motion_id, (lower, upper) in motions.items():
        table, group = divmod(motion_id, 100)
        _room_for(data, table, GROUP * (group + 1))
        at, count = bh_motion.tables(data)[table]
        first = at + 4 * GROUP * group
        if any(o != -1 for o in struct.unpack_from(f"<{GROUP}i", data, first)):
            raise ValueError(f"{name}: motion {motion_id} is taken")
        data += bytes(-len(data) % 4)
        struct.pack_into("<2i", data, first, len(data), len(data) + len(lower))
        data += lower + upper
    return bytes(data)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    from re4_enemies import Packs

    packs = Packs(argv[1])
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for body in BODIES:
        for motion_id, (lower, upper) in body_motions(packs, body).items():
            print(f"{body} {motion_id} ({motions(body)[motion_id]}): {lower.size} + {upper.size} bytes, {max(lower.last, upper.last)} frames")
            (out / f"{body}_{motion_id}_lower.bin").write_bytes(lower.encode())
            (out / f"{body}_{motion_id}_upper.bin").write_bytes(upper.encode())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
