"""The flat pictures of the player's disc: files of TIM2 pictures, some of them packed. For finding what the English pictures replace.

    python3 -I tools/disc_pictures.py FILE [NUMBER]      writes the pictures of FILE (romdata.afs/select.tex) to build/disc-pictures/, three
                                                         times as large, with a line every 16 dots, and prints key and size of each
"""
import hashlib
import struct
import sys
from array import array
from collections import namedtuple
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import disc_image  # noqa: E402
from gamecode import BUILD, DISC  # noqa: E402

Picture = namedtuple("Picture", "key width height format dots palette")      # format: how many bits a dot has
MARK, LIST_MARK = b"TIM2", b"MOMO"
BITS = {1: 16, 2: 24, 3: 32, 4: 4, 5: 8}


def unpacked(data):
    """The game's packing, in words of 16 bits: a word whose bits say which of the next 16 are plain. The others copy (5 bits: how many,
    11 bits: from how far back; 0 back: zeros). A count of 0 stands before a longer one, and 0 and 0 end it."""
    words, out, at = array("H", data[:len(data) & ~1]), array("H"), 0
    while True:
        plain, at = words[at], at + 1
        for bit in range(15, -1, -1):
            word, at = words[at], at + 1
            if not plain >> bit & 1:
                out.append(word)
                continue
            count, back = word >> 11, word & 0x7FF
            if not count:
                count, at = words[at], at + 1
                if not count and not back:
                    return out.tobytes()
            for _ in range(count):
                out.append(out[-back] if back else 0)


def pictures(data):
    """Every picture of a file's TIM2 parts, which stand one after another."""
    at = 0
    while (at := data.find(MARK, at)) >= 0:
        count = struct.unpack_from("<H", data, at + 6)[0]
        at += 128 if data[at + 5] else 16
        for _ in range(count):
            size, palette_size, dots_size, head = struct.unpack_from("<3IH", data, at)
            kind, width, height = struct.unpack_from("<B2H", data, at + 19)
            dots = data[at + head:at + head + dots_size]
            yield Picture(hashlib.sha1(dots).hexdigest()[:10], width, height, BITS[kind], dots,
                          data[at + head + dots_size:at + head + dots_size + palette_size])
            at += size


def read(name):
    with open(DISC / "disc.iso", "rb") as image:
        data = next(disc_image.read(image, file) for file in disc_image.files(image) if file.name.lower().endswith(name.lower()))
    if data[:4] == LIST_MARK:                                     # File 2's: how many, then each one's place and size
        places = struct.iter_unpack("<2I", data[8:8 + 8 * struct.unpack_from("<I", data, 4)[0]])
        return [picture for place, size in places for picture in pictures(unpacked(data[place:place + size]))]
    return list(pictures(data if data[:4] == MARK else unpacked(data)))


def colours(picture):
    """The picture as red, green, blue, alpha, as drawing/decode.c reads it."""
    from PIL import Image
    if picture.format > 8:
        mode = {32: "RGBA", 24: "RGB"}[picture.format]
        return Image.frombytes(mode, (picture.width, picture.height), picture.dots).convert("RGBA")
    entries = [picture.palette[i:i + 4] for i in range(0, 4 << picture.format, 4)]
    if picture.format == 8:
        entries = [entries[(i & 0xE7) | (i & 8) << 1 | (i & 16) >> 1] for i in range(256)]
        numbers = picture.dots
    else:
        numbers = bytes(part for byte in picture.dots for part in (byte & 15, byte >> 4))
    return Image.frombytes("RGBA", (picture.width, picture.height), b"".join(entries[n] for n in numbers))


def write_views(name, only=None):
    from PIL import Image, ImageDraw
    folder = BUILD / "disc-pictures" / Path(name).name
    folder.mkdir(parents=True, exist_ok=True)
    for number, picture in enumerate(read(name)):
        if only not in (None, number):
            continue
        print(f"{number}: {picture.key} {picture.width} by {picture.height}, {picture.format} bits")
        seen = colours(picture)
        back = Image.new("RGBA", seen.size, (60, 90, 60, 255))
        opaque = seen.copy()
        opaque.putalpha(seen.getchannel("A").point(lambda a: min(255, a * 2)))
        view = Image.alpha_composite(back, opaque).resize((seen.width * 3, seen.height * 3), Image.NEAREST)
        draw = ImageDraw.Draw(view)
        for at in range(0, max(seen.size), 16):
            draw.line([(at * 3, 0), (at * 3, view.height)], fill=(255, 255, 0) if at % 64 == 0 else (90, 90, 90))
            draw.line([(0, at * 3), (view.width, at * 3)], fill=(255, 255, 0) if at % 64 == 0 else (90, 90, 90))
        view.save(folder / f"{number}.png")


if __name__ == "__main__":
    write_views(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else None)
