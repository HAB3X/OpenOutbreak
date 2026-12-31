"""Holds the launcher to its approved words (launcher/COPY.md): the source's, and what the running program tells a screen reader."""
import re

from gamecode import ROOT

APPROVED = ROOT / "launcher/COPY.md"
MOST_WORDS = 12                    # of a sentence
# Text in the source that no player sees: names for the system and for tests, QML's own, and what only a terminal shows
UNSEEN_FILES = ("main.cpp", "events.cpp", "start_options.cpp")
UNSEEN = re.compile(r"Archivo|Barlow|Sony PS2|Desktop Entry|<\?xml|<key>|</dict|#!/bin|Key_|^qrc|MMM|h:mm|controllers cannot|the system's window|driver with vulkan|SystemRoot|System32|^--play|QDir::|no backup|no list of|"
                    r"window for files|BOOT2|SYSTEM\.CNF|FILE\\s|NETBIO|CD001|BIS[LPM]|SL[PUE][MS]|QT_|Screen\.qml$|^Check$|^GameFiles$|^/Contents|^\.app|AFS|yyyy|"
                    r"no back-up|dddd|cannot be used|Info\.plist|^/Games$|^Steam(Deck|Tenfoot)$|^mods/beingAdded$|^\\\\A|^wait \{\}$|\.zip$|\.tar\.gz$|^OpenOutbreak-|^https://|HTTP/1\.1|User-Agent|^disc images$|^DiscImages$")
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
SPOKEN = re.compile(r"^    (.*?), (?:button|statictext|heading|checkbox|radiobutton|window)(?:, (?:on|off))?(?:, (.*))?$")
PLAYERS_NAMES = ("Made Pack", "Small Pack", "Second Pack", "Third Pack", "friend")          # what the lists call their mods
CONTROLLER_BUTTONS = re.compile(r"^(A|B|X|Y|Cross|Circle|Square|Triangle|(Lower|Right|Upper) button|Enter|Esc|O)$")


def plain(text):
    """One form for signs that look alike, and {} for every place that is filled in."""
    text = re.sub(r"\\u([0-9a-f]{4})", lambda m: chr(int(m[1], 16)), text)
    text = text.replace("\u2019", "'").replace("\u00a0", " ").replace("\u2011", "-")
    return re.sub(r"%\d|\{n\}", "{}", text)


def approved():
    return [plain(line[2:]) for line in APPROVED.read_text().splitlines() if line.startswith("- ")]


def literals():
    for file in sorted([*(ROOT / "launcher/qml").glob("*.qml"), *(ROOT / "launcher/src").glob("*.cpp")]):
        if file.name in UNSEEN_FILES:
            continue
        for number, line in enumerate(file.read_text().splitlines(), 1):
            code = re.sub(r'(?<![:"])//.*', "", line)
            if code.startswith("#include") or code.startswith("import "):
                continue
            for text in LITERAL.findall(code):
                yield f"{file.name}:{number}", plain(text)


def is_wording(text):
    if re.fullmatch(r"[a-z]+([A-Z][a-z]*)+", text):          # the name of a property
        return False
    return bool(re.search(r"[A-Z][a-z]|[a-z]{2} [a-z{]|…", text)) and not UNSEEN.search(text) and not CONTROLLER_BUTTONS.match(text)


def in_source():
    """Words in the source that are no part of an approved line."""
    lines = approved()
    def fits(text):          # a literal may be a part of a line, and have {} where a line has a word
        piece = re.compile(re.escape(text.strip(" :,/")).replace(r"\{\}", ".+"))
        return any(piece.search(line) for line in lines)
    return [f"{place}: {text}" for place, text in literals() if is_wording(text) and not fits(text)]


def too_long():
    return [line for line in approved() for sentence in re.split(r"(?<=[.?]) ", line) if len(sentence.split()) > MOST_WORDS]


def spoken(output):
    """Names in the output of `tell all` that are not an approved line. File names and the report's own text are the player's."""
    patterns = [re.compile(re.escape(line).replace(r"\{\}", ".+")) for line in approved()]
    wrong, in_report = [], False
    for line in output.splitlines():
        found = SPOKEN.match(line)
        if not found:
            in_report = in_report and line.startswith(" ")
            continue
        for text in filter(None, (plain(found[1]), plain(found[2] or ""))):
            in_report |= text == "Report Details"
            parts = [text] if any(p.fullmatch(text) for p in patterns) else re.split(r": |, (?=File \d$)", text, maxsplit=1)
            if not in_report and not all(any(p.fullmatch(part) for p in patterns) or part.endswith((".iso", ".cue", ".bin")) or part in PLAYERS_NAMES or not re.search("[A-Z]", part) for part in parts):
                wrong.append(text)
    return wrong
