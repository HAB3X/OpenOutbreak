"""The RE4 weapons' icons in Outbreak File 1's itemicon.img (docs/research/re4-weapons.md, "Icons", has the evidence).

itemicon.img (romdata.afs) is 117 icons of 48 x 48 bytes (a palette index each, rows of 48), then two palettes of 256
RGBA colours kept in the GS's CSM1 order. An item message's entry (itmsg.dat) names its icon: byte 0 the palette (0 for
the weapons, 1 from the herbs on), byte 1 the icon. The game's setup (0x6A5CB0) has the count, 117, as an immediate and
finds the palettes after 117 icons, so the game's own layout stays and more icons follow the palettes: a 0x40 byte head
("RE4I", their count) and the icons, numbered on from 117. src/guest_weapons.cpp's IconSetup finds them (and moves the file
loaded next past them) and IconAddress serves them where the game asks for an icon's bytes (0x6A71B0, its only way).
"""
from PIL import Image

SIDE = 48
ICON = SIDE * SIDE
PALETTES, PALETTE = 2, 256 * 4
BACKGROUND = (30, 30, 36)                    # tools/guest/preview.render's background
FILL = 44                                    # the picture's longest side in the icon (Outbreak's guns fill 40-46)


def split(img):
    """([48 x 48 bytes per icon], the palettes' bytes)"""
    count, rest = divmod(len(img) - PALETTES * PALETTE, ICON)
    if rest or count <= 0:
        raise ValueError(f"itemicon.img is {len(img)} bytes: not icons of {ICON} and {PALETTES} palettes")
    return [img[ICON * k:ICON * (k + 1)] for k in range(count)], img[ICON * count:]


def _stored(index):
    """where colour `index` is kept: the GS's CSM1 order, which swaps the third and second eighths of every 32 (measured:
    the game's icons are smoother read so, 112,883 against 131,984 summed neighbour differences an icon in palette 0)"""
    return index ^ 0x18 if index & 0x18 in (0x08, 0x10) else index


def colours(palettes, palette):
    """the 256 colours (RGB) of palette `palette`, by the index an icon's pixel holds"""
    data = palettes[PALETTE * palette:PALETTE * (palette + 1)]
    return [tuple(data[4 * _stored(i):4 * _stored(i) + 3]) for i in range(256)]


def icon_from(picture, backdrop, palette):
    """48 x 48 palette indexes of `picture` (an RGB render on BACKGROUND): the weapon cut out, scaled to FILL on its longest
    side, centred, each pixel the palette's nearest colour, over `backdrop` (an icon of the game whose background it keeps)"""
    picture = picture.convert("RGB")
    pixels = picture.load()
    w, h = picture.size
    cut = Image.new("L", (w, h), 0)
    cp = cut.load()
    for y in range(h):
        for x in range(w):
            if pixels[x, y] != BACKGROUND:
                cp[x, y] = 255
    box = cut.getbbox()
    if box is None:
        raise ValueError("the render is empty")
    picture, cut = picture.crop(box), cut.crop(box)
    scale = FILL / max(picture.size)
    size = (max(1, round(picture.size[0] * scale)), max(1, round(picture.size[1] * scale)))
    picture, cut = picture.resize(size, Image.LANCZOS), cut.resize(size, Image.LANCZOS)
    out = bytearray(backdrop)
    ox, oy = (SIDE - size[0]) // 2, (SIDE - size[1]) // 2
    cache = {}
    pp, cpp = picture.load(), cut.load()
    for y in range(size[1]):
        for x in range(size[0]):
            if cpp[x, y] < 128:
                continue
            rgb = pp[x, y]
            if rgb not in cache:
                cache[rgb] = min(range(256), key=lambda i: sum((a - b) ** 2 for a, b in zip(rgb, palette[i])))
            out[(oy + y) * SIDE + ox + x] = cache[rgb]
    return bytes(out)


MAGIC, HEAD = b"RE4I", 0x40


def with_more(img, more):
    """itemicon.img with `more` icons (48 x 48 bytes each) after its palettes: (the bytes, the first one's number)"""
    icons, palettes = split(img)
    head = MAGIC + len(more).to_bytes(4, "little")
    return b"".join(icons) + palettes + head.ljust(HEAD, b"\0") + b"".join(more), len(icons)
