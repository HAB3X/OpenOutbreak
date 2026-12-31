"""The English tables (english/, docs/ENGLISH.md): turns them into C for the port, and checks every line.

    python3 -I tools/english.py             checks the tables, by themselves and beside the player's disc
    python3 -I tools/english.py words TEXT  prints every line of the tables with this text, and where the disc has it

`--game 2` does the same for File 2.
"""
import re
import sys
from collections import Counter, namedtuple
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from gamecode import GAME, ROOT, write_if_changed  # noqa: E402

OWN = ROOT / f"english/file{GAME.number}"            # the tables of the game
FOLDERS = [OWN] if GAME.number == 1 else [OWN, ROOT / "english/file1"]      # File 2 also uses File 1's: a line of both games stands there, once
MESSAGES, LEFT = ("messages", "messages_online"), "left_as_is"      # lists of lines by one key; lines that stay as they are, with the reason
INSTEAD = "instead"                                 # lines of File 1 that File 2 needs in other words
VOICES = "voices"                                   # lines that have other words with a certain sound file: "key:C0_0935", or of a scene "key:s011801a"
VOICE = re.compile(r"([0-9a-f]{10}):(?:C([0-7])_(\d{4})|s(\d{6})([a-h]))")
JAPANESE = ROOT / "english/japanese_words.tsv"       # what changes in the disc's own text on a PC
Entry = namedtuple("Entry", "key english table number file")        # file: file1/menus.tsv

PROMPT = re.compile(r"\{((play|title|pages|status|map|pause):)?(circle|cross|triangle|square|l1|r1|l2|r2|start|select|up|down|left|right)!?\}|\{(attack|scroll|zoom|turn|pause_row[123])!?\}|\{or\}|\{save_(?:problem|folder)\}|\{who\}")
WITHOUT = re.compile(r"\{without ([^{}]+)\}")      # a code of the disc's line that is left out on purpose
LONGEST_ROOM_NAME = 36                               # the window for it on the map
FROM_DISC = "{disc}"                               # the disc has this name in English itself: platform/disc_names.c
NOTHING = "{nothing}"                              # the whole English of a line that is not wanted on a PC
CODE = re.compile(rb"</?[A-Za-z][0-9A-Za-z-]*(?:=[^<>\s\x80-\xff]*|\s[^<>\x80-\xff]*=[^<>\x80-\xff]*)?>|%[-0-9.]*[A-Za-z]|%[0-9]")
LINE_BREAK = re.compile(rb"<br>", re.I)
# What a player on a PC has not got. The makers' names are not here.
CONSOLE = re.compile(r"play\s*station|\bps ?2\b|memory card|dual ?shock|analog|\bhdd\b|hard ?dis[ck]|\bslots?\b(?! machine)|\bformat|"
                     r"\bconsole\b(?! room)|disc tray|\btray\b|power button|turn off the (power|system)|"
                     r"\b(circle|cross|triangle|square|x|l[123]|r[123]|start|select)[ -]button", re.I)
# The same in the disc's Japanese: memory card, slot, format, power, disc tray, the console itself
JAPANESE_CONSOLE = re.compile("\u30E1\u30E2\u30EA\u30FC\u30AB\u30FC\u30C9|\u30E1\u30E2\u30EA\u30AB\u30FC\u30C9|CARD|\uFF23\uFF21\uFF32\uFF24|\u5DEE\u8FBC\u53E3|PlayStation|\u30D7\u30EC\u30A4\u30B9\u30C6\u30FC\u30B7\u30E7\u30F3|\u30D5\u30A9\u30FC\u30DE\u30C3\u30C8|\u96FB\u6E90|\u30C7\u30A3\u30B9\u30AF\u30C8\u30EC\u30A4|\u672C\u4F53|\u30EA\u30BB\u30C3\u30C8\u30DC\u30BF\u30F3")
# The longest name a prompt has with the first keys and with a controller (docs/KEYS.md)
LONGEST_PROMPT, LONGEST_SHORT = "[Left Shift]", "[LShift]"
# Places on a line (a Japanese letter takes two) and lines, by table. Measured on the screens: docs/ENGLISH.md.
ROOM = {"rooms": (52, 1), "subtitles": (52, 1), "speech": (62, 1), "voices": (62, 1), "files": (37, 8), "items": (35, 4), "messages": (49, 7), "messages_online": (52, 14),
        "goals": (41, 1)}
IS_OWN = f"{OWN.name}/"
# The people of File 1 are Americans, so its English is spelt their way.
BRITISH = re.compile(r"\b\w*(?:[bdfilmnpv]our(?:s|ed|ing|ite|ites|able|ful|hood|er|ers)?|(?:al|er|og|tim|in|un|on|an|or|es)is(?:e|ed|es|ing|ation)|lys(?:e|ed|ing)|"
                     r"(?:cent|theat|met|lit|fib)re[sd]?|(?:cancel|travel|marshal|model|signal|label|fuel)l(?:ed|ing|er|ers)|(?:de|of)fence|licence|grey|"
                     r"catalogue|dialogue|programmes?|tyres?|jewellery|mould\w*|sceptic\w*|plough\w*|pyjamas|kerb|whilst|storeys?)\b", re.I)
SAME_IN_BOTH = {"four", "flour", "pour", "pours", "poured", "pouring", "your", "yours", "hour", "hours", "sour", "devour", "devours", "devoured", "devouring",
                "raise", "promise", "promises", "promised", "noise", "disguise", "exercise", "rise", "arise", "surprise", "otherwise", "advise",
                "revise", "supervise", "improvise", "paradise", "expertise", "precise", "premise", "franchise", "enterprise", "merchandise", "poise",
                "raised", "raising", "promising", "rises", "rising", "arising", "surprised", "surprising", "advised", "advertising", "noises"}


def entries(table):
    other = {line.partition("\t")[0] for line in (OWN / f"{INSTEAD}.tsv").read_text().splitlines()} if len(FOLDERS) > 1 else set()
    for folder in FOLDERS if table != VOICES else [OWN]:              # both games number their sound files alike
        file = folder / f"{table}.tsv"
        for number, line in enumerate(file.read_text().splitlines() if file.exists() else (), 1):
            if line.strip() and not line.startswith("#"):
                key, _, english = line.partition("\t")
                if folder == OWN or key not in other:
                    yield Entry(key, english.split("\t")[0].replace("\\n", "\n"), table, number, f"{folder.name}/{file.name}")


def japanese_words():
    """[(the disc's phrase, ours)] in Shift-JIS."""
    rows = [line.split("\t") for line in JAPANESE.read_text().splitlines() if line and not line.startswith("#")]
    return [(bytes.fromhex(disc), bytes.fromhex(ours)) for disc, ours, _ in rows]


def japanese_for_a_pc(raw):
    """What platform/japanese.c makes of a line."""
    words, out, at = japanese_words(), b"", 0
    while at < len(raw):
        found = next(((disc, ours) for disc, ours in words if raw.startswith(disc, at)), None)
        size = len(found[0]) if found else 1 if raw[at] < 0x80 or 0xA1 <= raw[at] <= 0xDF else 2
        out += found[1] if found else raw[at:at + size]
        at += size
    return out


def tables():
    return sorted({file.stem for folder in FOLDERS for file in folder.glob("*.tsv")} - {LEFT})


def shown(english):
    """The line without the notes for the check."""
    return WITHOUT.sub("", english).replace(NOTHING, "")


def as_c(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("?", "\\?") + '"'


SCENES = 100000                                      # the numbers of scenes begin above those of the voices


def number(key):
    """The key as the program looks for it: with a sound file, that stands above the 40 bits of the line's own (platform/english.c)."""
    voice = VOICE.fullmatch(key)
    if not voice:
        return int(key, 16)
    file = SCENES + int(voice[4]) * 8 + "abcdefgh".index(voice[5]) if voice[4] else int(voice[2]) * 10000 + int(voice[3]) + 1
    return int(voice[1], 16) | file << 40


def write_c(folder):
    """english_lines.c: the lines and the lists, each sorted by key."""
    lines = sorted((number(e.key), shown(e.english)) for table in tables() if table not in MESSAGES for e in entries(table))
    lists = sorted((number(e.key), shown(e.english)) for table in MESSAGES for e in entries(table))
    text = ["// Written by tools/english.py from the tables in english/", '#include "english.h"']
    for name, count, rows in (("english_lines", "english_line_count", lines), ("english_lists", "english_list_count", lists)):
        text += [f"const EnglishLine {name}[] = {{", *(f"    {{0x{key:X}, {as_c(english)}}}," for key, english in rows), "};",
                 f"const uint32_t {count} = {len(rows)};"]
    hexed = [('"' + "".join(f"\\x{byte:02X}" for byte in part) + '"') for pair in japanese_words() for part in pair]
    text += ['#include "japanese.h"', "const JapaneseWords japanese_words[] = {", *(f"    {{{disc}, {ours}}}," for disc, ours in zip(hexed[::2], hexed[1::2])), "};",
             f"const uint32_t japanese_word_count = {len(hexed) // 2};"]
    return write_if_changed(folder / "english_lines.c", "\n".join(text) + "\n")


# ---- The checks -------------------------------------------------------------------------------------------------------------------------

def codes(raw):
    """The codes of a line that the game acts on: colours, the centre mark, numbers to fill in."""
    return Counter(code for code in CODE.findall(raw.replace(b"%%", b"").replace(b"%.0s", b"%s")) if not LINE_BREAK.fullmatch(code))


SPACE_FOR_ANSWERS = "\u3000".encode("cp932") * 7
BESIDE_ANSWERS = 14                                   # letters of a question, which stands in the middle, before they reach YES


def longest(prompt):
    return "x" * 46 if prompt[0].startswith("{save_") else LONGEST_SHORT if prompt[0][-2] == "!" else LONGEST_PROMPT


def places(line):
    """How many places a line of text takes on the screen."""
    parts = [PROMPT.sub(longest, part) for part in line.split("{or}")]
    return max(len(re.sub(r"<[a-zA-Z]\d>", "", part)) for part in parts)


def british(plain):
    return [f"British spelling: {word[0]}" for word in BRITISH.finditer(plain) if word[0].lower() not in SAME_IN_BOTH]


def faults_of_line(entry):
    """What is wrong with a line by itself."""
    if entry.english == FROM_DISC:
        return
    text = shown(entry.english)
    plain = PROMPT.sub("", text)
    if not text and NOTHING not in entry.english:
        yield "is empty"
    if re.search(r"[^\n -~]|[\\~`^]", plain):
        yield "has a letter the game's fonts do not have"
    if re.search(r"[{}]", plain):
        yield "has a mark in { } that is not known"
    if found := CONSOLE.search(plain):
        yield f"speaks of the console: {found[0]}"
    yield from british(plain)
    if entry.table in ROOM:
        most, lines = ROOM[entry.table]
        rows = text.strip("\n").split("\n")
        if len(rows) > lines:
            yield f"has {len(rows)} lines, its place has {lines}"
        for row in rows:
            if places(row) > most:
                yield f"takes {places(row)} places, its line has {most}: {row}"


def faults_beside_original(entry, raw):
    """What is wrong with a line beside the disc's own: `raw` is that, or a message's lines together."""
    left_out = Counter(code.encode() for code in WITHOUT.findall(entry.english))
    ours, theirs = codes(shown(entry.english).encode("ascii", "replace")) + left_out, codes(raw)
    # On a file's page a colour only stresses a word, and our page may stress others, a key's name above all. Each must end where the page's own colour goes on.
    if entry.table == "files" and re.fullmatch(rb"[^<]*(<c[1-9]>[^<]*<c0>[^<]*)*", shown(entry.english).encode("ascii", "replace")):
        ours, theirs = (Counter({code: n for code, n in found.items() if not re.fullmatch(rb"<c\d>", code)}) for found in (ours, theirs))
    # The spaces at the end of a question in a room are the place of its answers.
    if entry.table == "rooms" and raw.endswith(SPACE_FOR_ANSWERS) and places(shown(entry.english)) > BESIDE_ANSWERS:
        yield f"runs into the answers: {shown(entry.english)}"
    if ours != theirs:
        yield f"has the codes {sorted(ours.elements())}, the disc's line {sorted(theirs.elements())}"


def check_tables():
    """Faults that need no disc: a list of texts."""
    faults, seen = [], {}
    for table in [*tables(), LEFT]:
        for entry in entries(table):
            place = f"{entry.file}, line {entry.number}"
            if not (VOICE if table == VOICES else re.compile(r"[0-9a-f]{10}")).fullmatch(entry.key):
                faults.append(f"{place}: {entry.key} is no key")
            kind = "message" if table in MESSAGES else "line"
            if (entry.key, kind) in seen:
                faults.append(f"{place}: the same key as {seen[entry.key, kind]}")
            seen[entry.key, kind] = place
            if table != LEFT:
                faults += [f"{place}: {fault}" for fault in faults_of_line(entry)]
    return faults


def check_against_disc():
    """(faults, how many lines the disc has, how many have English, how many stay as they are)"""
    import texts
    messages, all_lines = texts.message_lists(), {line.key: line for line in texts.on_disc(latin=True)}
    on_disc = {key: line for key, line in all_lines.items() if texts.is_japanese(line.raw)}
    english = {entry.key: entry for table in tables() if table not in (*MESSAGES, VOICES) for entry in entries(table)}
    english_messages = {entry.key: entry for table in MESSAGES for entry in entries(table)}
    left = {entry.key for entry in entries(LEFT)}
    names = texts.room_names()
    faults = [f"{entry.file}, line {entry.number}: the disc has no English for it, or a longer one than fits" for entry in english.values()
              if entry.english == FROM_DISC and entry.key in all_lines and not 0 < len(names.get(entry.key, "")) <= LONGEST_ROOM_NAME]
    for ours, theirs in ((english, {key: line.raw for key, line in all_lines.items()}),
                         (english_messages, {key: b"\n".join(lines) for key, lines in messages.items()})):
        for key, entry in ours.items():
            place = f"{entry.file}, line {entry.number}"
            if key not in theirs:
                if entry.file.startswith(IS_OWN):
                    faults.append(f"{place}: the disc has no line with the key {key}")
            elif entry.english != FROM_DISC:
                faults += [f"{place}: {fault}" for fault in faults_beside_original(entry, theirs[key])]
    for entry in entries(VOICES):
        line, place = entry.key.partition(":")[0], f"{entry.file}, line {entry.number}"
        if line in all_lines:
            faults += [f"{place}: {fault}" for fault in faults_beside_original(entry, all_lines[line].raw)]
        elif entry.file.startswith(IS_OWN):
            faults.append(f"{place}: the disc has no line with the key {line}")
    # A line of a message that has its English as a whole needs none of its own.
    in_messages = {texts.line_key(line) for key, lines in messages.items() if key in english_messages for line in lines}
    missing = [line for key, line in on_disc.items() if key not in english and key not in left | in_messages]
    faults += [f"{line.kind}: no English for {line.key} ({line.place})" for line in missing]
    faults += [f"{line.place}: no English for {line.key}, which speaks of the console" for key, line in all_lines.items()
               if key not in english and key not in left and not texts.is_japanese(line.raw) and CONSOLE.search(line.raw.decode("ascii"))]
    whole = [(line.place, line.raw) for line in all_lines.values() if line.kind in ("menus", "online")] + \
            [(f"message {key}", b"\n".join(lines)) for key, lines in messages.items()]
    faults += [f"{place}: in Japanese it still speaks of the console: {found[0]}" for place, raw in whole
               if (found := JAPANESE_CONSOLE.search(japanese_for_a_pc(raw).decode("cp932", "replace")))]
    return faults, len(on_disc), len(on_disc) - len(missing) - len(left & on_disc.keys()), len(left & on_disc.keys())


def print_lines_with(words):
    import texts
    places_on_disc = {line.key: line.place for line in texts.on_disc()}
    for table in tables():
        for entry in entries(table):
            if words.lower() in entry.english.lower():
                print(f"{entry.file}:{entry.number} {entry.key} {places_on_disc.get(entry.key, '')}: {entry.english!r}")


def main():
    if sys.argv[1:2] == ["words"]:
        print_lines_with(" ".join(sys.argv[2:]))
        return
    faults = check_tables()
    more, total, done, left = check_against_disc()
    print(*(faults + more), sep="\n")
    print(f"{total} lines on the disc: {done} have English, {left} stay as they are; {len(faults + more)} faults")
    sys.exit(bool(faults or more))


if __name__ == "__main__":
    main()
