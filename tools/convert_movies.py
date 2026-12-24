#!/usr/bin/env python3
"""Converts a Biohazard Outbreak disc's movies to a modern, patent-free format, on the player's own machine from their own disc.

    convert_movies.py GAME OUTDIR                 convert every movie of the disc
    convert_movies.py GAME OUTDIR --list          only list the movies the disc holds
    convert_movies.py GAME OUTDIR --only NAME...  convert only the movies with these names (PS2opening.sfd ...)

GAME is file1 or file2 (the disc is FILE1_DISC / FILE2_DISC, or local.json's). OUTDIR is the folder the game is pointed at
(its "Movie files" setting): it gets one .ivf file a movie (AV1 video) and movies.txt, the list the game finds them by.

What it does for each movie:
  1. finds it on the disc: the movies are CRI Sofdec files (.sfd: MPEG video) inside the disc's AFS archives;
  2. checks it is something the game's converted-movie player can replace: video only, whole 16 x 16 blocks, not 480 lines;
  3. re-encodes the video with ffmpeg (the SVT-AV1 encoder) at the same size and picture rate, changing no picture's timing;
  4. counts the pictures before and after: a converted file with a different count is thrown away, never listed;
  5. adds its line to movies.txt.
A movie that fails a check stays as it is on the disc, and the game goes on playing it from there. Run again to pick up
where a stopped run left off: movies already listed are skipped.

Needs ffmpeg and ffprobe (with libsvtav1) on the PATH. Nothing made here may be given to anyone else: it is the game's data.
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# The first line of movies.txt (ps2/movie.h's ListHeader): the game refuses a list that starts otherwise
LIST_HEADER = "openoutbreak-movies 1"
LIST_COMMENT = "# disc sector, sectors, pictures, rate (two numbers), width, height, file"
SECTOR = 2048
# How deep archives sit inside archives on these discs (NETBIO01.DAT > adxsnd.afs > the movie), with one to spare
MOST_NESTING = 3
# An MPEG program stream starts with a pack header: these four bytes
PACK_START = b"\x00\x00\x01\xba"
# Encoder settings. CRF is the quality (lower is better and bigger; 63 is the worst): 30 keeps the PS2 movies' look, which
# are soft 512-wide MPEG to begin with. Preset is the effort (lower is slower and a little smaller)
DEFAULT_CRF = 30
DEFAULT_PRESET = 6


class Unusable(Exception):
    """A movie the converter leaves on the disc, with the reason."""


class Movie:
    """One movie on the disc: where it is and what it is called."""

    def __init__(self, path, name, offset, size, node):
        self.path, self.name, self.offset, self.size, self.node = path, name, offset, size, node

    @property
    def lsn(self):
        return self.offset // SECTOR

    @property
    def sectors(self):
        return (self.size + SECTOR - 1) // SECTOR

    @property
    def file_name(self):
        """The converted file's name: the disc sector first (no two movies share one), then the disc's own name for it."""
        stem = "".join(c if c.isalnum() or c in "-_" else "_" for c in Path(self.name).stem)
        return f"{self.lsn:07d}_{stem}.ivf"


def find_movies(node, path, depth=0):
    """Every Sofdec movie inside an AFS archive (and the archives inside it), in disc order."""
    movies = []
    if depth > MOST_NESTING or not node.is_afs():
        return movies
    for index, (name, member) in enumerate(node.members()):
        if member.size < 4:
            continue
        head = member.read(0, 4)
        if head == PACK_START:
            # The game reads movies by whole sectors: one that does not start on a sector could not be found by its sector
            if member.offset % SECTOR == 0:
                movies.append(Movie(f"{path}/@{index}", name, member.offset, member.size, member))
        elif head == b"AFS\0":
            movies += find_movies(member, f"{path}/{name}", depth + 1)
    return movies


def disc_movies(game):
    """Every movie of the game's disc."""
    # bh_archive needs the runtime's disc reader, which is in this repository: imported only when a disc is read
    os.environ.setdefault("PS2_RUNTIME_DIR", str(Path(__file__).resolve().parent.parent / "ps2-native-runtime"))
    from bh_archive import Archive, Node

    archive = Archive(game)
    movies = []
    for path, child in archive.disc.walk():
        if not child["dir"]:
            movies += find_movies(Node(archive.disc, child["lba"] * SECTOR, child["size"], child["name"]), path)
    return sorted(movies, key=lambda m: m.offset)


def stream_ids(data):
    """The kinds of stream in an MPEG program stream: the byte after each 00 00 01 start code that begins a packet."""
    ids = set()
    at = data.find(b"\x00\x00\x01")
    while at >= 0 and at + 6 <= len(data):
        code = data[at + 3]
        if code == 0xBA:
            # A pack header: 12 bytes in MPEG-1; in MPEG-2 14 and then the stuffing its last byte counts
            at += 12 if data[at + 4] >> 6 != 1 else 14 + (data[at + 13] & 7 if at + 14 <= len(data) else 0)
        elif code >= 0xBB:
            # A packet: its length follows, so its payload (which may hold 00 00 01 by chance in private data) is stepped over
            ids.add(code)
            at += 6 + struct.unpack_from(">H", data, at + 4)[0]
        else:
            at += 3
        at = data.find(b"\x00\x00\x01", at)
    return ids


def has_sound(data):
    """Whether the movie carries sound of its own: an MPEG audio stream (0xC0-0xDF) or a private one (0xBD: CRI's ADX)."""
    return any(code == 0xBD or 0xC0 <= code <= 0xDF for code in stream_ids(data))


def count_mpeg_pictures(video):
    """Pictures in MPEG video: each begins with the start code 00 00 01 00, which the format lets nothing else spell."""
    return video.count(b"\x00\x00\x01\x00")


def read_ivf(path):
    """(width, height, frame count) of an IVF file, the frames counted one by one (the header's own count is not trusted)."""
    with open(path, "rb") as f:
        header = f.read(32)
        if len(header) != 32 or header[:4] != b"DKIF" or header[8:12] != b"AV01":
            raise Unusable(f"{path} is not an AV1 IVF file")
        width, height = struct.unpack_from("<HH", header, 12)
        frames = 0
        while True:
            frame_header = f.read(12)
            if not frame_header:
                return width, height, frames
            if len(frame_header) != 12:
                raise Unusable(f"{path} is cut short")
            f.seek(struct.unpack_from("<I", frame_header)[0], os.SEEK_CUR)
            frames += 1


def run(command):
    """Runs a tool quietly; its error output is the exception's text when it fails."""
    done = subprocess.run(command, capture_output=True)
    if done.returncode != 0:
        raise Unusable(f"{command[0]} failed: {done.stderr.decode(errors='replace').strip()[-400:]}")
    return done.stdout


def probe(sfd):
    """(width, height, rate numerator, rate denominator) of the movie's video."""
    out = run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,r_frame_rate",
               "-of", "json", str(sfd)])
    streams = json.loads(out).get("streams", [])
    if not streams:
        raise Unusable("no video stream found")
    num, den = (int(n) for n in streams[0]["r_frame_rate"].split("/"))
    return streams[0]["width"], streams[0]["height"], num, den


def encode_command(sfd, out, crf, preset):
    """ffmpeg's arguments: the first video stream to AV1, every picture kept at its own time, no sound."""
    return ["ffmpeg", "-v", "error", "-y", "-i", str(sfd), "-map", "0:v:0", "-an",
            # Passthrough: no picture is dropped or repeated to even out time stamps. The game counts pictures
            "-fps_mode", "passthrough",
            "-c:v", "libsvtav1", "-crf", str(crf), "-preset", str(preset),
            # 8 bit 4:2:0, the PS2 movie's own kind and the only one the game's player takes
            "-pix_fmt", "yuv420p",
            # A whole picture at least every 300 (10 seconds): a damaged spot heals, and a loop restarts clean
            "-g", "300",
            "-f", "ivf", str(out)]


def convert(movie, out_dir, work, crf, preset):
    """Converts one movie; returns its line for movies.txt. Raises Unusable (and leaves nothing behind) when it can't."""
    data = movie.node.read()
    if has_sound(data):
        raise Unusable("it carries its own sound, which the converted-movie player does not play")
    sfd = work / f"{movie.lsn}.sfd"
    sfd.write_bytes(data)
    partial = work / movie.file_name
    try:
        width, height, num, den = probe(sfd)
        if width % 16 or height % 16 or height == 480:
            raise Unusable(f"{width} x {height} is not a size the game's movie drawing takes")
        # The pictures in the original, counted in its own video stream (copied out untouched)
        pictures = count_mpeg_pictures(run(["ffmpeg", "-v", "error", "-i", str(sfd), "-map", "0:v:0", "-c", "copy",
                                            "-f", "mpeg2video", "-"]))
        run(encode_command(sfd, partial, crf, preset))
        made_width, made_height, made = read_ivf(partial)
        if (made_width, made_height) != (width, height):
            raise Unusable(f"the converted picture is {made_width} x {made_height}, not {width} x {height}")
        if made != pictures or pictures == 0:
            raise Unusable(f"the original has {pictures} pictures and the converted file {made}")
        shutil.move(partial, out_dir / movie.file_name)
    finally:
        sfd.unlink(missing_ok=True)
        partial.unlink(missing_ok=True)
    return f"{movie.lsn} {movie.sectors} {pictures} {num} {den} {width} {height} {movie.file_name}"


def read_list(out_dir):
    """The lines of an earlier run's movies.txt by disc sector, kept only where the converted file is still there."""
    path = out_dir / "movies.txt"
    if not path.exists():
        return {}
    lines = path.read_text().splitlines()
    if not lines or lines[0] != LIST_HEADER:
        raise SystemExit(f"{path} is not a movie list this tool wrote: move it away first")
    kept = {}
    for line in lines[1:]:
        fields = line.split()
        if line.startswith("#") or len(fields) != 8:
            continue
        if (out_dir / fields[7]).exists():
            kept[int(fields[0])] = line
    return kept


def write_list(out_dir, lines):
    """movies.txt written whole to a new file and then swapped in, so a stopped run never leaves half a list."""
    text = "\n".join([LIST_HEADER, LIST_COMMENT] + [lines[lsn] for lsn in sorted(lines)]) + "\n"
    partial = out_dir / "movies.txt.new"
    partial.write_text(text)
    os.replace(partial, out_dir / "movies.txt")


def main(argv):
    parser = argparse.ArgumentParser(description="Convert a Biohazard Outbreak disc's movies to AV1 for OpenOutbreak.")
    parser.add_argument("game", choices=["file1", "file2"])
    parser.add_argument("out_dir", type=Path)
    parser.add_argument("--list", action="store_true", help="list the disc's movies and stop")
    parser.add_argument("--only", nargs="+", metavar="NAME", help="convert only the movies with these names")
    parser.add_argument("--crf", type=int, default=DEFAULT_CRF, help=f"quality, 0 best to 63 worst (default {DEFAULT_CRF})")
    parser.add_argument("--preset", type=int, default=DEFAULT_PRESET, help=f"effort, 0 slowest to 13 (default {DEFAULT_PRESET})")
    parser.add_argument("--jobs", type=int, default=2, help="movies converted at once (default 2)")
    parser.add_argument("--force", action="store_true", help="convert again movies an earlier run already listed")
    parser.add_argument("--verbose", action="store_true", help="a line for every movie, not only the failures")
    args = parser.parse_args(argv)

    for tool in ("ffmpeg", "ffprobe"):
        if shutil.which(tool) is None:
            raise SystemExit(f"{tool} is not installed (or not on the PATH): it does the converting")
    movies = disc_movies(args.game)
    if args.list:
        for movie in movies:
            print(f"{movie.lsn:8d} {movie.size:10d} {movie.name}  ({movie.path})")
        print(f"{len(movies)} movies, {sum(m.size for m in movies) / 1e6:.0f} MB")
        return 0
    if args.only:
        wanted = set(args.only)
        movies = [m for m in movies if m.name in wanted]
        missing = wanted - {m.name for m in movies}
        if missing:
            raise SystemExit(f"not on the disc: {', '.join(sorted(missing))}")

    args.out_dir.mkdir(parents=True, exist_ok=True)
    lines = {} if args.force else read_list(args.out_dir)
    todo = [m for m in movies if m.lsn not in lines]
    failures = []
    with tempfile.TemporaryDirectory(dir=args.out_dir, prefix="converting-") as work:

        def one(movie):
            try:
                return movie, convert(movie, args.out_dir, Path(work), args.crf, args.preset), None
            except Unusable as reason:
                return movie, None, str(reason)

        with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            for movie, line, reason in pool.map(one, todo):
                if line is None:
                    failures.append(movie)
                    print(f"left on the disc: {movie.name} ({reason})", file=sys.stderr)
                    continue
                lines[movie.lsn] = line
                # The list is rewritten after every movie: a run stopped here loses only the movie being made
                write_list(args.out_dir, lines)
                if args.verbose:
                    made = (args.out_dir / movie.file_name).stat().st_size
                    print(f"{movie.name}: {movie.size / 1e6:.1f} MB -> {made / 1e6:.2f} MB ({100 * made / movie.size:.0f}%)")
    write_list(args.out_dir, lines)

    listed = [m for m in movies if m.lsn in lines]
    before = sum(m.size for m in listed)
    after = sum((args.out_dir / m.file_name).stat().st_size for m in listed)
    share = f" ({100 * after / before:.0f}% of the size)" if before else ""
    print(f"{len(listed)} of {len(movies)} movies converted: {before / 1e6:.0f} MB -> {after / 1e6:.0f} MB{share}; "
          f"{len(failures)} left on the disc")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.exit(main(sys.argv[1:]))
