#!/usr/bin/env python3
"""Resident Evil 4's sound banks (PS2): BIO4DAT.AFS's .snd files (core.snd, pl00.snd, rNNN.snd, emNN.snd ...), read and a sound
effect rendered.

    re4_sound.py RE4_ISO BANK.snd BLOCK NUMBER OUT.wav     the sound effect NUMBER of the bank's block BLOCK, as RE4 plays it

Read from the files (r202.snd, pl00.snd, core.snd), named after the decomp's sound code (snd.cpp's SndCall, snd_drv.h):
- the head: eight words 0x20BEB6CA, then from 0x20 records of 0x20 bytes, ended by 0xFFFFFFFF: u32 kind (1, 2 the samples),
  u32 size, u32 what (0xFFF4 the block's SIT table, 0xFFF2 its HD, 0xFFF3 its samples, the BD), u32 where, u32 the block (the
  number SndCall takes: r202.snd has blocks 5 and 6, pl00.snd 1, core.snd 0), u32 0x202 or 0 or -1;
- the SIT table: 28 byte records, one a sound effect number (SndCall's `no`): u16 note (the HD's program << 8 | the key), s8
  voice start and count, s8 priority, s8 pan (< 0: the program's), s8 volume (< 0: the program's), ... (the GameCube's SND_SIT
  with four more bytes; only the note, the volume and the pan are read here); a note of 0 and a volume of 0x7F at +17 is none;
- the HD (a Sony HD without SCEI's tags): 'Head' (u32 0x20, 1, the HD's size, the BD's size, then where 'Prog', 'Smpl' and
  'Vagi' are), 'Prog' (u32 size, the highest program, -1, then each program's offset from the chunk: a program is 8 bytes, its
  tone count first, then 14 byte tones: u8 0, 0xFF, the lowest and highest key, u16 0xC8 twice, u8 volume, pan, u16 0, u16
  its sample), 'Smpl' (u32 size, the highest sample, -1, then 12 byte samples: u16 ADSR1, ADSR2, u8 0xFF, its root key, its
  volume and pan, u16 0, u16 its VAG; all 0xFF none), 'Vagi' (u32 size, the highest VAG, -1, then 16 bytes each: u32 where in
  the BD, its size, 0, its sample rate);
- the BD: PS-ADPCM (a VAG each), 16 byte frames: the shift and the filter, the flags (1 the end), 14 bytes of nibbles.
"""
import math
import struct
import sys
import wave
from pathlib import Path

MAGIC = 0x20BEB6CA
SIT, HD, BD = 0xFFF4, 0xFFF2, 0xFFF3
SIT_SIZE = 28
# PS-ADPCM's filters (Sony's SPU)
FILTERS = [(0, 0), (60, 0), (115, -52), (98, -55), (122, -60)]


def blocks(data):
    """{block: {"sit": bytes, "hd": bytes, "bd": bytes}} of a .snd file"""
    if any(w != MAGIC for w in struct.unpack_from("<8I", data, 0)):
        raise ValueError("not an RE4 sound bank (no 0x20BEB6CA head)")
    out, at = {}, 0x20
    while struct.unpack_from("<I", data, at)[0] != 0xFFFFFFFF:
        _, size, what, where, block = struct.unpack_from("<5I", data, at)
        name = {SIT: "sit", HD: "hd", BD: "bd"}.get(what & 0xFFFF)
        if name is None:
            raise ValueError(f"a record at {at:#x} of kind {what:#x}, which isn't read here")
        out.setdefault(block, {})[name] = data[where:where + size]
        at += 0x20
    return out


def sit(block, number):
    """(program, key, volume, pan) of the block's sound effect `number`; None when it's none"""
    table = block["sit"]
    if (number + 1) * SIT_SIZE > len(table):
        return None
    note, _, _, _, pan, volume = struct.unpack_from("<HbbbbB", table, number * SIT_SIZE)
    if note == 0 and table[number * SIT_SIZE + 17] == 0x7F:
        return None
    return note >> 8, note & 0xFF, volume, pan


def _chunk(hd, tag):
    head = struct.unpack_from("<8I", hd, 0)
    if hd[:4] != b"Head":
        raise ValueError("an HD without its 'Head'")
    where = {b"Prog": head[5], b"Smpl": head[6], b"Vagi": head[7]}[tag]
    if hd[where:where + 4] != tag:
        raise ValueError(f"the HD's {tag!r} isn't where its head says")
    return where


def tone(hd, program, key):
    """(sample's ADSR1, ADSR2, root key, VAG's place, size and rate, the tone's volume and pan) the program plays `key` with"""
    prog = _chunk(hd, b"Prog")
    highest = struct.unpack_from("<I", hd, prog + 8)[0]
    if program > highest:
        raise ValueError(f"no program {program} (the highest is {highest})")
    offset = struct.unpack_from("<I", hd, prog + 16 + 4 * program)[0]
    if offset == 0xFFFFFFFF:
        raise ValueError(f"program {program} is none")
    at = prog + offset
    count = hd[at]
    for t in range(count):
        low, high, volume, pan, sample = struct.unpack_from("<2x2B4x2B2xH", hd, at + 8 + 14 * t)
        if low <= key <= high:
            break
    else:
        raise ValueError(f"program {program} has no tone for key {key}")
    smpl = _chunk(hd, b"Smpl")
    s = smpl + 16 + 12 * sample
    adsr1, adsr2, _, root, _, _, _, vag = struct.unpack_from("<HHBBBBHH", hd, s)
    vagi = _chunk(hd, b"Vagi")
    where, size, _, rate = struct.unpack_from("<4I", hd, vagi + 16 + 16 * vag)
    return adsr1, adsr2, root, where, size, rate, volume, pan


def decode(bd, where, size):
    """[16 bit samples] of the PS-ADPCM at `where` (up to `size` bytes, or its end flag)"""
    out, s1, s2 = [], 0, 0
    for frame in range(where, where + size, 16):
        shift, f = bd[frame] & 0x0F, bd[frame] >> 4
        flags = bd[frame + 1]
        k1, k2 = FILTERS[min(f, 4)]
        for byte in bd[frame + 2:frame + 16]:
            for nibble in (byte & 0x0F, byte >> 4):
                v = (nibble - 16 if nibble >= 8 else nibble) << 12 >> shift
                v += (s1 * k1 + s2 * k2 + 32) >> 6
                v = max(-32768, min(32767, v))
                s2, s1 = s1, v
                out.append(v)
        if flags & 1:
            break
    return out


def render(data, block_number, number):
    """(rate, [16 bit samples]) of the sound effect as its sample plays at its key (the root key at the VAG's own rate)"""
    block = blocks(data)[block_number]
    entry = sit(block, number)
    if entry is None:
        raise ValueError(f"block {block_number} has no sound effect {number}")
    program, key, _, _ = entry
    _, _, root, where, size, rate, _, _ = tone(block["hd"], program, key)
    return rate * math.pow(2.0, (key - root) / 12.0), decode(block["bd"], where, size)


# A sound as the runtime's trigger areas name it (src/re4_objects_parts.h, PlaySound): a word of its bank's code (the block << 12,
# and 0xFFF for pl00.snd, Leon's own, or a room's number for its rNNN.snd), its number << 16 and the frame it plays at << 24
PLAYER_BANK = "pl00.snd"


def bank_code(file, block):
    """the runtime's code of a block of a .snd file (pl00.snd or rNNN.snd)"""
    if file == PLAYER_BANK:
        return block << 12 | 0xFFF
    if len(file) != 8 or not file.startswith("r") or not file.endswith(".snd"):
        raise ValueError(f"{file}: not a bank the runtime names (pl00.snd or rNNN.snd)")
    return block << 12 | int(file[1:4], 16)


def sound_word(file, block, number, frame=0):
    """the runtime's word of a sound (a signed 32 bit field)"""
    if number > 0xFF or frame > 0xFF:
        raise ValueError(f"sound {number} at frame {frame}: past a byte")
    word = bank_code(file, block) | number << 16 | frame << 24
    return word - (1 << 32) if word >= 1 << 31 else word


def write_pack(packs, folder, files):
    """the .snd `files` of the disc written into the RE4 pack's sound folder (folder/sound/NAME), as they are on the disc, and
    for a room's bank (rNNN.snd) that room's sound table, its pack's STB entry (snd.h's SND_INFO: the distance curves the
    runtime hears its sounds by), as rNNN.stb"""
    import re4_objects

    out = Path(folder) / "sound"
    out.mkdir(parents=True, exist_ok=True)
    nodes = {n: node for n, node in packs.members if node.size}
    for name in sorted(set(files)):
        data = nodes[name].read()
        blocks(data)          # (an RE4 bank: read before it's written)
        (out / name).write_bytes(data)
        if name != PLAYER_BANK:
            room = name.replace(".snd", ".dat")
            table = next((b for tag, b in re4_objects.pack_entries(nodes[room].read()) if tag == "STB"), None)
            if table is not None:
                (out / name.replace(".snd", ".stb")).write_bytes(table)


def main(argv):
    if len(argv) != 6:
        print(__doc__)
        return 1
    from re4_enemies import Packs

    packs = Packs(argv[1])
    data = next(node for n, node in packs.members if n == argv[2] and node.size).read()
    rate, samples = render(data, int(argv[3], 0), int(argv[4], 0))
    with wave.open(argv[5], "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(round(rate))
        w.writeframes(struct.pack(f"<{len(samples)}h", *samples))
    print(f"{argv[2]} block {argv[3]} number {argv[4]}: {len(samples)} samples at {rate:.0f} Hz ({len(samples) / rate:.2f} s)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
