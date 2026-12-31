"""Every line of text on the player's disc, for the tests of the English tables. Nothing here goes into the repository.

A line is kept as it is on the disc: Shift-JIS, the game's codes in it. Its key, which the tables use, is the start of its SHA-1.
"""
import hashlib
import re
import struct
from collections import namedtuple

import disc_image
import gamecode
from gamecode import DISC, GAME

Line = namedtuple("Line", "key raw kind place")       # kind: the table it belongs to; place: file and number, for messages
TEXT = re.compile(rb"(?:[\x81-\x9f\xe0-\xea][\x40-\x7e\x80-\xfc]|[\x20-\x7e\n])+")
MAIN = GAME.boot_file
MAIN_BASE = 0xFFE00                                   # an address of the main program less its place in the file
# Where each program keeps the text it shows: places in its file, found by listing the strings of its data. The table is the one for
# the text there.
PROGRAM_TEXT = {
    1: [(MAIN, "menus", [(0x131E48, 0x131E70), (0x132440, 0x134C88), (0x13B7B8, 0x13B808)]),
        ("DEMO.BIN", "menus", [(0x20158, 0x23E98)]),
        ("GAME.BIN", "play", [(0x1CA920, 0x1CAC40), (0x1CD910, 0x1CD970), (0x1CDBB8, 0x1CE000)]),
        ("SINGLE.BIN", "play", [(0x1B6D0, 0x1B780)]),
        ("NETAQ.BIN", "online", [(0x4BE0, 0x5340)]),
        ("NETWK.BIN", "online", [(0x9F2D0, 0x9F44C), (0xA1A80, 0xA2FA0), (0xAD638, 0xAD6F0), (0xAD960, 0xB2D80), (0xB4118, 0xB4150),
                                 (0xB4D28, 0xB4D38), (0xB5240, 0xBE0E8), (0xBE7B0, 0xBEAB0)])],
    2: [(MAIN, "menus", [(0x13E260, 0x143108), (0x143700, 0x1437C0), (0x14A9F8, 0x14AA50)]),
        ("1.DAT", "menus", [(0x289E0, 0x28C00), (0x291B0, 0x292E0), (0x29710, 0x29740), (0x298D8, 0x298E8)]),
        ("2.DAT", "play", [(0x20F5B0, 0x20F5B8), (0x20F640, 0x20F650), (0x212058, 0x212070), (0x2121F0, 0x2121F8), (0x212220, 0x212254)]),
        ("8.DAT", "play", [(0x206E0, 0x206E8), (0x20728, 0x20734), (0x20788, 0x20794)]),
        ("3.DAT", "online", [(0x99FB8, 0x99FD8), (0x9B1C0, 0x9B340), (0x9DB30, 0x9E9F8), (0xA9138, 0xAE658), (0xAEEF0, 0xAF4E0), (0xB0038, 0xB0070),
                             (0xB0B08, 0xB0B38), (0xB1060, 0xB5948), (0xB5D40, 0xB6258), (0xB6D00, 0xB99A8), (0xB9FC0, 0xBA110)])],
}[GAME.number]
MENU_PROGRAM = {1: "demo.bin", 2: "1.dat"}[GAME.number]
# The lists of messages that the game's functions hand out whole: the table's name and how many it has.
MESSAGE_TABLES = {1: {"gCardMessages": 58, "gHddStatusMessages": 7, "gHddInstallMessages": 16, "scenario descriptions": 5},
                  2: {"save screens": 147, "disk status": 7, "disk install": 17, "scenario descriptions": 12}}[GAME.number]
# Their addresses, where the decompilation's lists have no name
UNNAMED_TABLES = {1: {"scenario descriptions": "217900"},
                  2: {"save screens": "21D9B0", "disk status": "21DC00", "disk install": "21DC80", "scenario descriptions": "21D340"}}[GAME.number]
ONLINE_BASE, ONLINE_LISTS = 0x540000, (0xA50F0, 0xA5C10)
MESSAGE_KINDS = ((r"spm\d{6}\.bin", "speech"), (r"dm\d{3}\.bin", "subtitles"), (r"r\d{3}\.bin", "rooms"))


def line_key(raw):
    return hashlib.sha1(raw).hexdigest()[:10]


def is_japanese(raw):
    return any(byte >= 0x80 for byte in raw)


def inverted(raw):
    return bytes(byte ^ 0xFF for byte in raw)


UNITS = {word.encode("cp932") for word in ("\u56DE", "\u5206", "\u79D2")}       # "times", minutes, seconds: words of one letter behind a number


def program_strings(data, start, end, digits):
    """The strings between two places of a program. Its numbers and addresses there are no text. `digits`: single wide ones count."""
    at = start
    while at < end:
        stop = data.index(b"\0", at)
        raw = data[at:stop]
        short = raw in UNITS or digits and len(raw) == 2 and raw[0] == 0x82
        if raw and TEXT.fullmatch(raw) and (at % 4 or len(raw) > 3 or short) and decodes(raw):
            yield raw
        at = stop + 1


def decodes(raw):
    try:
        return not any(0xFF61 <= ord(letter) <= 0xFF9F for letter in raw.decode("cp932"))
    except UnicodeDecodeError:
        return False


def message_strings(data):
    """A stage's messages: the end of the texts, the start of the lists; then pairs of a number of lines and the place of their list.
    Each message is given as its lines."""
    end, lists = struct.unpack_from("<2I", data)
    pairs = [struct.unpack_from("<2I", data, at) for at in range(4, lists - 4, 8)]
    for number, (place, count) in enumerate(pairs):
        lines = []
        for at in range(place, place + 4 * count, 4):
            text = struct.unpack_from("<I", data, at)[0]
            if place < text < end:
                lines.append(data[text:data.index(b"\0", text)].removesuffix(b"\r\n"))
        yield number, lines


def fields(data, places):
    """Inverted texts at (place, room)."""
    for place, room in places:
        raw = inverted(data[place:place + room]).split(b"\xff")[0]
        if raw and TEXT.fullmatch(raw):
            yield raw


def file_pages(data):
    """The files a player finds: how many, then for each the place of the next, its number of pages, the places of its title and pages."""
    at = 4
    for _ in range(struct.unpack_from("<I", data)[0]):
        following, pages = struct.unpack_from("<IH", data, at)
        places = [*struct.unpack_from(f"<{pages + 1}I", data, at + 8), following]
        for start, end in zip(places, places[1:]):
            yield inverted(data[start:end]).rstrip(b"\xff")
        at = following


def caption_places(data):
    count = struct.unpack_from("<I", data, 4)[0]
    return [(8 + 0x42 * count + 0x80 * i, 0x80) for i in range(count)]


def map_places(data):
    _, rooms, room_list, _, floors, _, _, end = struct.unpack_from("<8I", data)
    return [(room_list + 0x58 * i + 8, 0x20) for i in range(rooms)] + \
           [(at + part, 0x20) for at in range(floors, end - 0x3F, 0x5C) for part in (0, 0x20)]


def room_names():
    """The English names of rooms that the disc has itself, by the key of the Japanese one."""
    names = {}
    with open(DISC / "disc.iso", "rb") as image:
        for file in disc_image.files(image):
            if not is_wanted(file.name):
                continue
            for name, data in unpacked(file.name, disc_image.read(image, file)):
                if not re.fullmatch(r"map\d{3}\.dat", name.rsplit("/", 1)[-1].lower()):
                    continue
                _, rooms, room_list = struct.unpack_from("<3I", data)
                for at in range(room_list, room_list + 0x58 * rooms, 0x58):
                    japanese, english = (inverted(data[start:end]).split(b"\xff")[0].split(b"\0")[0] for start, end in ((at + 8, at + 0x28), (at + 0x28, at + 0x58)))
                    if japanese and english:
                        names.setdefault(line_key(japanese), english.decode("ascii"))
    return names


def every(step, *parts):
    return lambda data: [(at + part, room) for at in range(0, len(data) - step + 1, step) for part, room in parts]


def gallery_places(data):
    """File 2's list of the collection: costumes, pictures, films, sounds, extras. Each part is a place and a number of records."""
    parts = struct.unpack_from("<10I", data)
    for (start, count), (step, places) in zip(zip(parts[::2], parts[1::2]), ((0x160, ((0x20, 0x40), (0x60, 0x100))), (0x98, ((0x18, 0x40), (0x58, 0x40))),
                                                                             (0x88, ((8, 0x40), (0x48, 0x40))), (0x88, ((8, 0x40), (0x48, 0x40))),
                                                                             (0x88, ((8, 0x80),)))):
        yield from ((start + step * i + at, room) for i in range(count) for at, room in places)


FIELD_FILES = (
    (r"itmsg(\d{3})?\.dat", "items", every(0x40, (4, 0x44))),       # two texts of File 2 run a little into the next one's record
    (r"spitem\.dat", "special_items", every(0x108, (4, 0x14), (0x18, 0xEC))),
    (r"evelist\.dat", "goals", every(0x40, (0, 0x40))),
    (r"newfact\.dat", "notices", every(0x100, (0, 0x100))),
    (r"dlmsg\d{3}\.dat", "loading", caption_places),
    (r"map\d{3}\.dat", "places", map_places),
    (r"gallery\.dat", "collection", gallery_places),
)
# File 2 keeps these in packs. What each part of a pack is, by the name that File 1 has for such a file; None: no text.
PACKS = ((r"pit_comn\.dat", ("spitem.dat", None, None, None, "itmsg.dat")), (r"pit_s(\d{3})\.dat", ("itmsg{}.dat", "file{}.dat", None, "map{}.dat", "dlmsg{}.dat")))


def unpacked(name, data):
    """(name, data) of the files in one file of the disc: itself, or the parts of a pack that have text."""
    short = name.rsplit("/", 1)[-1].lower()
    for pattern, names in PACKS:
        if pack := re.fullmatch(pattern, short):
            for i, part in enumerate(names):
                place, size = struct.unpack_from("<2I", data, 8 + 8 * i)
                if part and size:
                    yield part.format(*pack.groups()), data[place:place + size]
            return
    if data:                                         # some of File 2's are empty
        yield name, data


def page_strings(data):
    """The text between two tags of an online page. A line break belongs to the text."""
    at = 0
    for tag in [*re.finditer(rb"<!--.*?-->|<(?!br>)[^<>]*>", data, re.S | re.I), None]:
        raw = data[at:tag.start() if tag else len(data)].strip()
        if is_japanese(raw):
            yield raw
        at = tag.end() if tag else len(data)


def from_file(name, data):
    """(line, kind, place) of one file of the disc."""
    short = name.rsplit("/", 1)[-1].lower()
    for program, kind, regions in PROGRAM_TEXT:
        if short == program.lower():
            for start, end in regions:
                yield from ((raw, kind, short) for raw in program_strings(data, start, end, short == MENU_PROGRAM))
    for pattern, kind in MESSAGE_KINDS:
        if re.fullmatch(pattern, short):
            for number, lines in message_strings(data):
                yield from ((raw, kind, f"{short} {number}") for raw in lines)
    for pattern, kind, places in FIELD_FILES:
        if re.fullmatch(pattern, short):
            yield from ((raw, kind, short) for raw in fields(data, places(data)))
    if re.fullmatch(r"file\d{3}\.dat", short):
        yield from ((raw, "files", short) for raw in file_pages(data))
    if short.endswith(".htm"):
        yield from ((raw, "online_pages", short) for raw in page_strings(data))


def is_wanted(name):
    short = name.rsplit("/", 1)[-1].lower()
    patterns = [p for p, _ in MESSAGE_KINDS] + [p for p, *_ in FIELD_FILES] + [p for p, _ in PACKS] + [r"file\d{3}\.dat", r".*\.htm"]
    return short in [p.lower() for p, *_ in PROGRAM_TEXT] or any(re.fullmatch(p, short) for p in patterns)


def on_disc(latin=False):
    """Every Japanese line of the disc, once for each kind of place it is in; with `latin`, the programs' other strings too."""
    found = {}
    with open(DISC / "disc.iso", "rb") as image:
        for file in disc_image.files(image):
            if is_wanted(file.name):
                for name, data in unpacked(file.name, disc_image.read(image, file)):
                    for raw, kind, place in from_file(name, data):
                        if latin or is_japanese(raw):
                            found.setdefault((line_key(raw), kind), Line(line_key(raw), raw, kind, place))
    return list(found.values())


def online_lists(data):
    """The online program keeps its messages one after another, each a list of addresses that ends with 0."""
    lines = []
    for at in range(*ONLINE_LISTS, 4):
        address = struct.unpack_from("<I", data, at)[0]
        if address:
            lines.append(data[address - ONLINE_BASE:data.index(b"\0", address - ONLINE_BASE)])
        elif lines:
            yield lines
            lines = []


def message_lists():
    """{key: lines} of the messages that the game hands out whole."""
    with open(DISC / "disc.iso", "rb") as image:
        programs = {file.name: disc_image.read(image, file) for file in disc_image.files(image) if file.name in (MAIN, "NETWK.BIN")}      # File 2's online part: not yet
    data = programs[MAIN]
    number = lambda address: struct.unpack_from("<I", data, address - MAIN_BASE)[0]
    text = lambda address: data[address - MAIN_BASE:data.index(b"\0", address - MAIN_BASE)]
    is_address = lambda value: 0x100000 < value < MAIN_BASE + len(data)
    symbols, found = {**gamecode.symbols_of("main"), **UNNAMED_TABLES}, {line_key(b"\n".join(lines)): lines for name in programs if name != MAIN for lines in online_lists(programs[name])}
    for table, count in MESSAGE_TABLES.items():
        for i in range(count):
            at, lines = number(int(symbols[table], 16) + 4 * i), []
            while is_address(at) and is_address(number(at)):
                lines.append(text(number(at)))
                at += 4
            if any(map(is_japanese, lines)):
                found[line_key(b"\n".join(lines))] = lines
    return found
