"""The first scenario played by the port and by the original with the same presses, and the state of the game compared.

The scripts of tests/scenario/ write the game's state at set moments (`state NAME`, platform/script_state.c): the characters and enemies with their
places, health and actions, the virus gauge, the items, the room, the random numbers. Both programs write the same text when they are in the
same state, so what is compared is every digit.

One thing is lined up: how long a movie lasts. The original's run decodes too slowly, so tests/original/movie_clock.cpp answers in the
movie library's place there, with the lengths that the movies' own headers give.
"""
import os
import re
import struct
from pathlib import Path

import original
import pictures
from gamecode import BUILD, DISC, GAME, HOME, ROOT

FOLDER = BUILD / "scenario"
# The original needs up to 15 minutes for a script, so its answers are kept where every checkout of the repository finds them.
ANSWERS = Path(os.environ.get("OUTBREAK_ANSWERS", HOME / "Developer/outbreak-original-answers")) / GAME.tests
SCRIPTS = ROOT / "tests/scenario" / GAME.tests
MOST_REFRESHES = 200000             # for the original, which ends by itself with its script
SECTOR, PICTURE_COUNT = 2048, 2048 + 0xC0       # in CRI's header, a movie file's second sector
LONG = {"whole", "countdown", "dying", "below-freezing-point", "the-hive", "decisions-decisions", "hellfire", "flashback",
        "wild-things-whole", "end-of-the-road"}         # the original needs 6 to 45 minutes for each
SHOWN = 12                          # differing lines at most
BLOCK, HALF_BLOCK, GUARD = 1024, 512, 16        # of a memory card
SAVE_MARK, SUM_AND_TIME = b"\x56\x67", {4, 5, *range(8, 16)}         # a save's head: save_data.c in the decompilation


def scripts():
    return sorted(SCRIPTS.glob("*.txt"))


def states(log):
    return re.findall(r"\bstate (\S+ (?:game|character|enemy|item)\b.*)", log)


def movie_lengths(port_log):
    """'archive:member=pictures,...' for the movies that the port's run named, from their headers on the disc."""
    lengths = {}
    with open(DISC / "disc.iso", "rb") as disc:
        for member, archive, sector in re.findall(r"movie: member (\d+) of archive (\d+), at sector (\d+)", port_log):
            disc.seek(int(sector) * SECTOR + PICTURE_COUNT)
            lengths[archive, member] = struct.unpack("<I", disc.read(4))[0]
    return ",".join(f"{archive}:{member}={count}" for (archive, member), count in lengths.items())


def has_answers(script, movies):
    folder = ANSWERS / script.stem
    log, mark = folder / "log.txt", folder / "made-from.txt"
    return log.exists() and mark.exists() and mark.read_text() == made_from(script, movies)


def made_from(script, movies):
    return f"program {original.identity()}\nmovies {movies}\n{script.read_text()}"


def original_log(script, movies):
    """What the original's run of the script says; kept until the script, the movies or what the program is made from change."""
    folder = ANSWERS / script.stem
    log, mark = folder / "log.txt", folder / "made-from.txt"
    if not has_answers(script, movies):
        folder.mkdir(parents=True, exist_ok=True)
        pictures.empty(folder)          # a memory card of an earlier run would change the menus
        try:
            log.write_text(original.play(MOST_REFRESHES, ["--snapshots", folder], cards=folder / "cards", PS2_DUMP_BUFFER="1", ORIGINAL_SCRIPT=str(script),
                                         ORIGINAL_MOVIES=movies, ORIGINAL_MEMORY=str(folder),
                                         ORIGINAL_PAINTS="all" if re.search(r"(?m)^picture ", script.read_text()) else ""))
        except original.EndedBadly as end:
            log.write_text(end.said)    # compared as far as it goes; without its mark it is played anew the next time
            return end.said
        mark.write_text(made_from(script, movies))
    return log.read_text()


def card_blocks(image):
    """A memory card's blocks of 1,024 bytes, from the original's copy of a whole card: 512 bytes, 16 that guard them, and so on."""
    halves = [image[i:i + HALF_BLOCK] for i in range(0, len(image), HALF_BLOCK + GUARD)]
    return [a + b for a, b in zip(halves[::2], halves[1::2])]


def compare_cards(script, card):
    """The saved files block by block. The console's clock is not the same in the two runs: the head of a save says when it was made, and the
    head's sum changes with that."""
    blocks = card_blocks((ANSWERS / script.stem / "cards/port0.ps2").read_bytes())
    known = set(blocks) | {without_time(block) for block in blocks if block.startswith(SAVE_MARK)}
    files = [file for file in sorted(card.rglob("*")) if file.is_file()]
    apart = []
    for file in files:
        data = file.read_bytes()
        for i in range(0, len(data) // BLOCK * BLOCK, BLOCK):
            block = data[i:i + BLOCK]
            if (without_time(block) if i == 0 and block.startswith(SAVE_MARK) else block) not in known:
                apart.append(f"{file.name} at {i}")
    return not apart, f"scenario {script.stem}: the {len(files)} saved files are the original's but for the time{': NOT ' + ', '.join(apart[:SHOWN]) if apart else ''}"


def without_time(block):
    return bytes(0 if i in SUM_AND_TIME else byte for i, byte in enumerate(block))


def compare(script, port_log):
    """Answers (whether every state is the same, what to say)."""
    theirs, ours = states(original_log(script, movie_lengths(port_log))), states(port_log)
    apart = [(a, b) for a, b in zip(theirs, ours) if a != b]
    moments = len({line.split()[0] for line in ours})
    if ours and not apart and len(theirs) == len(ours):
        return True, f"scenario {script.stem}: the game's state is the original's at all {moments} moments, {len(ours)} lines"
    text = f"scenario {script.stem}: {len(apart)} of {len(ours)} lines of state differ from the original's ({len(theirs)} lines)"
    if len(theirs) < len(ours) and theirs:
        text += f"; the original stopped after `{theirs[-1].split()[0]}`"
    return False, text + "".join(f"\n  original {a}\n  ours     {b}" for a, b in apart[:SHOWN])
