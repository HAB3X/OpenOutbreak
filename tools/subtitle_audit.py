#!/usr/bin/env python3
"""Lists the spoken lines and cutscene lines of a game's disc that have no words to show as a subtitle.

    subtitle_audit.py GAME [--list]          GAME: file1 or file2 (the disc named in local.json)

The games keep the text of every spoken line and every cutscene subtitle in the stage message files (docs/translation.md):
dmNNN.bin (a cutscene's subtitles) and spmSSAACC.bin (the characters' speech). The game shows a message by its number. This tool
reads every message of those files and sorts it into one of three kinds:

  words    it has text: the game shows it as a subtitle already
  marks    its text is only marks (an ellipsis, "!", "?"): a breath, a gasp or a pause; the game shows the marks
  empty    it has no text at all: if a voice plays with it (a grunt, a scream), nothing is shown, and there is nothing in the
           game's data that could be shown

It prints one line of totals per kind of file, and with --list every empty or marks-only message (its file and number), which
is the list of lines no subtitle can be made for from the game's own text. It reads the disc only: no game is run.
Whether a voice plays with a given message is not checked here (that link is in the speech tables, sp*.bin, not read yet).
"""
import re
import struct
import sys
from collections import Counter

import bh_archive as archive
import bh_sources as sources

# A control tag in a message ("<p1>", "<c0>"), and the characters that are marks and spaces, not words
TAG = re.compile(r"<[^>]*>")
MARKS = set("…‥・･。、！？!?.,ー―-～~「」『』（）() 　\r\n")


def messages(data):
    """The text of each message of a stage message file, by its number: its lines joined with line feeds.

    The file (tools/bh_text.py's MsgBin): u32 end of the strings, u32 start of the line pointers; from offset 8 one record a
    message (u32 line count, u32 offset of its line pointers); each line pointer is the offset of a string ending CR LF NUL."""
    end, arrays = struct.unpack_from("<II", data, 0)
    out = []
    for number in range((arrays - 8) // 8):
        count, pointers = struct.unpack_from("<II", data, 8 + 8 * number)
        lines = []
        for line in range(count):
            start = struct.unpack_from("<I", data, pointers + 4 * line)[0]
            if not 0 < start < end:
                continue  # (the last record is a stop whose slot is not a string)
            stop = data.find(b"\r\n\0", start)
            lines.append(data[start:stop if stop >= 0 else end].decode("cp932", "replace"))
        out.append("\n".join(lines))
    return out


def kind_of(text):
    """words, marks or empty: what a message's text has once its control tags are taken out"""
    plain = TAG.sub("", text)
    if not plain.strip():
        return "empty"
    return "marks" if all(ch in MARKS for ch in plain) else "words"


def main(argv):
    if len(argv) < 2 or argv[1] not in ("file1", "file2"):
        print(__doc__)
        return 1
    game, listing = argv[1], "--list" in argv[2:]
    arc = archive.Archive(game)
    totals = {"cutscene subtitles (dm)": Counter(), "speech (spm)": Counter()}
    listed = []
    for path, node in sources.message_files(arc, game):
        stage, member = re.findall(r"\(([^)]*)\)", path)
        if member.startswith("dm"):
            group = "cutscene subtitles (dm)"
        elif member.startswith("spm"):
            group = "speech (spm)"
        else:
            continue  # (room messages are text on screen, not speech)
        texts = messages(node.read())
        # (the last record of a file is its stop, not a message)
        for number, text in enumerate(texts[:-1]):
            kind = kind_of(text)
            totals[group][kind] += 1
            if kind != "words":
                listed.append((stage, member, number, kind, TAG.sub("", text).replace("\n", " / ")))
    for group, count in totals.items():
        print(f"{game} {group}: {sum(count.values())} messages: {count['words']} with words, "
              f"{count['marks']} marks only, {count['empty']} empty")
    if listing:
        for stage, member, number, kind, text in listed:
            print(f"{stage}\t{member}\t{number}\t{kind}\t{text}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
