"""The English words in pictures (english/file1/pictures.toml and file2's, docs/ENGLISH.md): turns the list into C for the port, and checks it."""
import re
import sys
import tomllib
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import english  # noqa: E402
from gamecode import GAME, ROOT, write_if_changed  # noqa: E402

LIST, FILE_1 = (ROOT / f"english/file{number}/pictures.toml" for number in (GAME.number, 1))
FULL_ALPHA = 0x80                                  # as the game counts it
LETTERS = {"text": "LETTERS_TEXT", "wide": "LETTERS_WIDE", "small": "LETTERS_SMALL"}
SIDES = {"left": "WORDS_LEFT", "centre": "WORDS_CENTRE", "right": "WORDS_RIGHT"}
GROUNDS = {"clear": "GROUND_CLEAR", "kept": "GROUND_KEPT"}
WORDS = {"text", "pieces", "style", "side"}
EDIT, SIGN = WORDS | {"box", "ground"}, WORDS | {"box", "at", "place", "room", "row", "line", "keys_only", "down", "words", "also", "japanese", "when", "english_only", "own_japanese"}
ANYWHERE, NO_LIMIT, LEAST_BETWEEN = -1, 600, 18
LINE_HEIGHT, SCREEN_HEIGHT = 20, 448


def in_shift_jis(text):
    """As C text, every byte in hexadecimal digits."""
    return "NULL" if text is None else '"' + "".join(f"\\x{byte:02X}" for byte in text.encode("cp932")) + '"'


def read():
    """The game's list. File 2 has File 1's styles, and names in `same` those of File 1's pictures that its disc has too."""
    listed = tomllib.loads(LIST.read_text())
    if same := set(listed.get("same", [])):
        first = tomllib.loads(FILE_1.read_text())
        shared = [picture for picture in first["picture"] if f"{picture['file']} {picture['number']}" in same]
        if len(shared) != len(same):
            sys.exit(f"english_pictures: {LIST} names a picture in `same` that File 1's list has not")
        listed["picture"] += shared
        listed["style"] = first["style"] | listed["style"]
    return listed


def colour(text):
    """#RRGGBB, or #RRGGBBAA with the alpha as the game counts it."""
    values = [int(text[i:i + 2], 16) for i in range(1, len(text), 2)]
    return "{" + ", ".join(map(str, values + [FULL_ALPHA] * (4 - len(values)))) + "}"


def box(numbers):
    return "{" + ", ".join(map(str, numbers)) + "}"


class Writer:
    def __init__(self, styles):
        self.styles, self.text = styles, []

    def words(self, item, name):
        """The C for what is written; pieces become a list of their own before it."""
        parts = []
        if pieces := item.get("pieces"):
            self.text += [f"static const PicturePiece {name}[] = {{",
                          *(f"    {{{english.as_c(file)}, {number}, {box(part)}}}," for file, number, *part in pieces), "};"]
            parts += [f".pieces = {name}", f".piece_count = {len(pieces)}"]
        if "text" in item:
            parts.append(f".text = {english.as_c(item['text'])}")
        if "text" in item:
            style = self.styles[item["style"]]
            shown = [f".letters = {LETTERS[style.get('letters', 'text')]}", f".colour = {colour(style['colour'])}"]
            if "edge" in style:
                shown.append(f".edge = {colour(style['edge'])}")
            parts.append(f".style = {{{', '.join(shown)}}}")
        parts.append(f".side = {SIDES[item.get('side', 'left')]}")
        return f".words = {{{', '.join(parts)}}}"

    def edit(self, item, name):
        parts, ground = [f".box = {box(item['box'])}"], item.get("ground", "clear")
        if isinstance(ground, list):
            parts += [".ground = GROUND_SAME", f".same_left = {ground[0]}", f".same_top = {ground[1]}"]
        else:
            parts += [".ground = GROUND_PLAIN", f".plain = {colour(ground)}"] if ground.startswith("#") else [f".ground = {GROUNDS[ground]}"]
        return f"    {{{', '.join([*parts, self.words(item, name)])}}},"

    def sign(self, item, name, rows):
        parts = [f".box = {box(item['box'])}", f".at = {item.get('at', ANYWHERE)}", f".place = {item.get('place', ANYWHERE)}",
                 f".japanese = {box(item.get('japanese', [ANYWHERE, ANYWHERE]))}", f".room = {item.get('room', NO_LIMIT)}", f".row = {rows.index(item['row']) if 'row' in item else ANYWHERE}",
                 f".line = {item.get('line', ANYWHERE)}", f".down = {item.get('down', 0)}", f".keys_only = {str(item.get('keys_only', False)).lower()}", f".english_only = {str(item.get('english_only', False)).lower()}", f".when = {({'floors': 'ROW_FLOORS', 'levels': 'ROW_LEVELS', 'pages': 'ROW_PAGES'}[item['when']] if 'when' in item else 0)}", f".own_japanese = {in_shift_jis(item.get('own_japanese'))}", f".also = {english.as_c(item['also']) if 'also' in item else 'NULL'}", f".disc_words = {box(item.get('words', [ANYWHERE, ANYWHERE]))}"]
        return f"    {{{', '.join([*parts, self.words(item, name)])}}},"


def write_c(folder):
    """english_pictures_list.c"""
    listed = read()
    writer, rows = Writer(listed["style"]), []
    for number, picture in enumerate(listed["picture"]):
        edits = [writer.edit(item, f"edit_{number}_{i}") for i, item in enumerate(picture.get("edit", []))]
        rows_here = picture.get("row", {})
        signs = [writer.sign(item, f"sign_{number}_{i}", list(rows_here)) for i, item in enumerate(picture.get("sign", []))]
        for kind, name, items in (("PictureEdit", "edits", edits), ("PictureSign", "signs", signs)):
            if items:
                writer.text += [f"static const {kind} {name}_{number}[] = {{", *items, "};"]
        if rows_here:
            writer.text.append(f"static const PictureRow rows_{number}[] = {{{', '.join(box([*row.get("room", [ANYWHERE, ANYWHERE]), row.get("least", LEAST_BETWEEN)]) for row in rows_here.values())}}};")
        width, height = picture["size"]
        rows.append(f"    {{0x{picture['key']}, {width}, {height}, {english.as_c(picture['file'].removeprefix('romdata.afs/').removeprefix('rfff.afs/'))}, {picture['number']}, {f'edits_{number}' if edits else 'NULL'}, {f'signs_{number}' if signs else 'NULL'}, "
                    f"{f'rows_{number}' if rows_here else 'NULL'}, {len(edits)}, {len(signs)}}},")
    text = [f"// Written by tools/english_pictures.py from {LIST.relative_to(ROOT)}", "#include <stddef.h>",
            '#include "../drawing/english_pictures.h"', *writer.text, "const EnglishPicture english_picture_list[] = {", *rows, "};",
            f"const int32_t english_picture_count = {len(rows)};"]
    return write_if_changed(folder / "english_pictures_list.c", "\n".join(text) + "\n")


def faults():
    """What is wrong with the list, without a disc."""
    listed, found = read(), []
    for picture in listed["picture"]:
        place, (width, height) = f"pictures.toml, {picture['file']} {picture['number']}", picture["size"]
        for item, known in [(e, EDIT) for e in picture.get("edit", [])] + [(s, SIGN) for s in picture.get("sign", [])]:
            left, top, right, bottom = item["box"]
            words = item.get("text", "")
            plain = english.PROMPT.sub("", words)
            if item.keys() - known:
                found.append(f"{place}: {', '.join(item.keys() - known)} is not known")
            if not (0 <= left < right <= width and 0 <= top < bottom <= height):
                found.append(f"{place}: the box {item['box']} is not inside the picture")
            if "line" in item and item["line"] + words.count("\n") * LINE_HEIGHT + LINE_HEIGHT // 2 > SCREEN_HEIGHT:
                found.append(f"{place}: its lines go below the screen: {words[:40]!r}")
            if "line" not in item and "\n" in words:
                found.append(f"{place}: only a sign that is added to its part has several lines: {words[:40]!r}")
            if re.search(r"[^\n -~]|[{}\\~]", plain):
                found.append(f"{place}: letters that the disc has not: {words!r}")
            found += [f"{place}: {fault}" for fault in english.british(plain)]
            if console := english.CONSOLE.search(plain):
                found.append(f"{place}: speaks of the console: {console[0]}")
    return found


def ground_faults(edit, dots, width):
    """Nothing is made up: a clear or plain ground is that all round the box, and one taken from elsewhere has the same dots round it."""
    ground, (left, top, right, bottom) = edit.get("ground", "clear"), edit["box"]
    ring = [(x, y) for x in range(left, right) for y in (top, bottom - 1)] + [(x, y) for y in range(top, bottom) for x in (left, right - 1)]
    at = lambda x, y: tuple(dots[(y * width + x) * 4:(y * width + x) * 4 + 4])
    if ground == "kept":
        return 0
    if isinstance(ground, list):
        return sum(at(x, y) != at(x - left + ground[0], y - top + ground[1]) for x, y in ring)
    if ground == "clear":
        return sum(at(x, y)[3] != 0 for x, y in ring)
    plain = (*(int(ground[i:i + 2], 16) for i in (1, 3, 5)), 255)
    return sum(at(x, y) != plain for x, y in ring)


def check_against_disc():
    """The pictures' keys and sizes are the disc's, and every ground under the words is known, not guessed."""
    import disc_pictures
    listed, found, files = read(), [], {}
    for picture in [*listed["picture"], *listed["kept"]]:
        name = picture["file"]
        files.setdefault(name, disc_pictures.read(name))
        on_disc = files[name][picture["number"]]
        if (on_disc.key, [on_disc.width, on_disc.height]) != (picture["key"], picture["size"]):
            found.append(f"pictures.toml, {name} {picture['number']}: the disc's has the key {on_disc.key}")
            continue
        dots = disc_pictures.colours(on_disc).tobytes()
        for edit in picture.get("edit", []):
            if wrong := ground_faults(edit, dots, on_disc.width):
                found.append(f"pictures.toml, {name} {picture['number']}: the ground of {edit['box']} is not certain, {wrong} dots differ")
    return found
