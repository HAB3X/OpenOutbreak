#!/usr/bin/env python3
"""The sounds on the player's disc, and the tests of our decoders with them.

    python3 -I tools/sounds.py list          every stream and bank of File 1, with its size and place

tools/port.py test runs the tests. What they make goes to build/sounds.
"""
import array
import shutil
import struct
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import disc_image  # noqa: E402
from gamecode import BUILD, DISC  # noqa: E402

FOLDER = BUILD / "sounds"
IMAGE = DISC / "disc.iso"
ADX, BANK, HEADER = b"\x80\0", b"MOMO", b"IECSsreV"
NOT_A_BANK = "test.snd"            # a leftover on the disc: another kind of file, which the game never names
# Music that loops and music that does not, both kinds of speech, and the sound track of a movie
WITH_FFMPEG = ("bgm00.adx", "C0_0000.adx", "pl00_c00.adx", "s01kaze1.adx", "s015000A.adx")
DAMAGED = ("C0_0000.adx", "bgm00.adx", "start.snd", "common.snd")
ROUNDS = 300


def banks_inside(image, file):
    """The banks in a room's file (footsteps and the room's own sounds) or in an enemy's (.snp). Where a bank ends is in its own header."""
    data = disc_image.read(image, file)
    at = data.find(BANK)
    while at >= 0:
        parts = struct.unpack_from("<8I", data, at + 8) if at + 40 <= len(data) else (0,)
        if data[at + parts[0]:at + parts[0] + 8] == HEADER:
            yield disc_image.File(f"{file.name}/bank at {at:X}", file.start + at, max(a + b for a, b in zip(parts[::2], parts[1::2])))
        at = data.find(BANK, at + 4)


def find(path=IMAGE):
    """Every stream and bank."""
    found = []
    with open(path, "rb") as image:
        for file in disc_image.files(image):
            name, head = file.name.split("/")[-1], disc_image.read(image, file, 0x14)
            if (head[:2] == ADX and head[4:7] == b"\3\x12\4") or (head[:4] == BANK and name.endswith(".snd") and name != NOT_A_BANK):
                found.append(file)
            elif name.endswith((".rdt", ".snp")):
                found += banks_inside(image, file)
    return found


def write_list(name, sounds):
    """A list as tests/sounds_test.c reads it: file, place in it, size."""
    FOLDER.mkdir(parents=True, exist_ok=True)
    path = FOLDER / f"{name}.txt"
    path.write_text("".join(f"{IMAGE.resolve()}\t{s.start}\t{s.size}\n" for s in sounds))
    return path


def named(sounds, names):
    first = {}
    for sound in sounds:
        first.setdefault(sound.name.split("/")[-1], sound)
    return [first[name] for name in names]


def run_test(program, *arguments):
    """tests/sounds_test.c: (whether all was well, what it says)."""
    result = subprocess.run([str(a) for a in [*program, *arguments]], capture_output=True, text=True, errors="replace")
    return result.returncode == 0, (result.stdout[-1500:] + result.stderr[-1500:]).strip()


def scales_one_higher(sound):
    """The file for ffmpeg, which takes a block's scale as it stands. CRI's own decoder adds 1 to it, and so do we."""
    data, at = bytearray(sound), int.from_bytes(sound[2:4], "big") + 4
    for block in range(at, len(data) - 17, 18):
        scale = int.from_bytes(data[block:block + 2], "big")
        if scale < 0x2000:
            data[block:block + 2] = (scale + 1).to_bytes(2, "big")
    return data


def against_ffmpeg(program, sounds):
    """Our samples beside ffmpeg's, an outside program that need not be there. Answers a line for each: (whether they are the same, text)."""
    if not shutil.which("ffmpeg"):
        print("ffmpeg is not on this computer: our samples were not compared with its")
        return
    for name, sound in zip(WITH_FFMPEG, named(sounds, WITH_FFMPEG)):
        ours, whole = FOLDER / "ours.raw", FOLDER / name
        with open(IMAGE, "rb") as image:
            whole.write_bytes(scales_one_higher(disc_image.read(image, sound)))
        run_test(program, "--samples", write_list("one", [sound]), ours)
        theirs = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", str(whole), "-f", "s16le", "-"], capture_output=True).stdout
        a, b = array.array("h", ours.read_bytes()), array.array("h", theirs[:len(theirs) // 2 * 2])
        yield 0 < len(a) <= len(b) and a == b[:len(a)], f"{name} is ffmpeg's to the last bit, {len(a)} samples"


def main():
    if sys.argv[1:] != ["list"]:
        sys.exit(__doc__)
    for sound in find():
        print(f"{sound.name}\t{sound.size}\t{sound.start}")


if __name__ == "__main__":
    main()
