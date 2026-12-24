#!/usr/bin/env python3
"""Checks of tools/convert_movies.py. No disc is read: the movies here are made from test patterns.

    python3 tests/test_convert_movies.py

The last group converts real (test pattern) MPEG files, so it needs ffmpeg with the SVT-AV1 encoder; without it those checks
are skipped and say so.
"""
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import convert_movies as cm  # noqa: E402

FIXTURE = ROOT / "tests" / "fixtures" / "movies" / "blocks.ivf"


class FakeNode:
    """Stands in for bh_archive's Node: a named run of bytes at a disc offset, which may be an AFS archive of more."""

    def __init__(self, data=b"", offset=0, members=None):
        self.data, self.offset, self._members = data, offset, members
        self.size = len(data)

    def is_afs(self):
        return self._members is not None

    def members(self):
        return self._members

    def read(self, start=0, count=None):
        return self.data[start:] if count is None else self.data[start:start + count]


def pack():
    """An MPEG-1 pack header (12 bytes)."""
    return b"\x00\x00\x01\xba\x21\x00\x01\x00\x01\x80\x00\x01"


def packet(stream, payload):
    return b"\x00\x00\x01" + bytes([stream]) + struct.pack(">H", len(payload)) + payload


def have_encoder():
    if shutil.which("ffmpeg") is None or shutil.which("ffprobe") is None:
        return False
    return b"libsvtav1" in subprocess.run(["ffmpeg", "-hide_banner", "-encoders"], capture_output=True).stdout


def make_sfd(path, size="64x64", frames=12, sound=False):
    """A stand-in .sfd: MPEG-2 video in an MPEG program stream, as the discs' movies are, from ffmpeg's test pattern."""
    command = ["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", f"testsrc2=s={size}:r=30000/1001"]
    if sound:
        command += ["-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000"]
    command += ["-frames:v", str(frames), "-c:v", "mpeg2video", "-b:v", "400k"]
    if sound:
        command += ["-c:a", "mp2", "-shortest"]
    subprocess.run(command + ["-f", "vob", str(path)], check=True)


class StreamChecks(unittest.TestCase):
    def test_video_only_has_no_sound(self):
        # The video packet's payload spells an audio start code by chance: it is inside a packet, so it does not count
        data = pack() + packet(0xBB, b"\x80" * 6) + packet(0xE0, b"\x00\x00\x01\xc0" + b"\x11" * 20) + pack() + packet(0xBE, b"\xff" * 8)
        self.assertEqual(cm.stream_ids(data), {0xBB, 0xE0, 0xBE})
        self.assertFalse(cm.has_sound(data))

    def test_sound_streams_are_seen(self):
        self.assertTrue(cm.has_sound(pack() + packet(0xE0, b"\x22" * 10) + packet(0xC0, b"\x33" * 10)))
        self.assertTrue(cm.has_sound(pack() + packet(0xBD, b"\x80\x00\x00ADX")))   # CRI's ADX rides in the private stream

    def test_pictures_are_counted_by_their_start_code(self):
        picture, slice_ = b"\x00\x00\x01\x00" + b"\x12\x34", b"\x00\x00\x01\x01" + b"\x56" * 9
        self.assertEqual(cm.count_mpeg_pictures(b"\x00\x00\x01\xb3" + (picture + slice_ * 3) * 7), 7)
        self.assertEqual(cm.count_mpeg_pictures(b""), 0)


class IvfChecks(unittest.TestCase):
    def test_frames_are_counted_one_by_one(self):
        self.assertEqual(cm.read_ivf(FIXTURE), (64, 64, 10))

    def test_a_wrong_header_count_does_not_fool_it(self):
        with tempfile.TemporaryDirectory() as work:
            data = bytearray(FIXTURE.read_bytes())
            struct.pack_into("<I", data, 24, 999)          # the header's own frame count, which is not trusted
            path = Path(work) / "lying.ivf"
            path.write_bytes(data)
            self.assertEqual(cm.read_ivf(path)[2], 10)

    def test_damaged_files_are_refused(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "bad.ivf"
            path.write_bytes(b"MPEG" + bytes(60))
            with self.assertRaises(cm.Unusable):
                cm.read_ivf(path)
            data = FIXTURE.read_bytes()
            # Cut inside the last frame's 12 byte header
            last = len(data)
            at, frames = 32, []
            while at < len(data):
                frames.append(at)
                at += 12 + struct.unpack_from("<I", data, at)[0]
            path.write_bytes(data[:frames[-1] + 5])
            with self.assertRaises(cm.Unusable):
                cm.read_ivf(path)
            self.assertEqual(at, last)


class DiscChecks(unittest.TestCase):
    def movie(self, offset, name="m.sfd"):
        return name, FakeNode(cm.PACK_START + bytes(100), offset)

    def test_movies_are_found_inside_nested_archives(self):
        inner = FakeNode(b"AFS\0", 0x10000, [self.movie(0x10800, "deep.sfd"), ("readme.txt", FakeNode(b"hello", 0x11000))])
        outer = FakeNode(b"AFS\0", 0, [self.movie(0x800, "PS2 opening!.sfd"), ("inner.afs", inner), ("tiny", FakeNode(b"ab", 0x9000))])
        movies = cm.find_movies(outer, "/DISC.DAT")
        self.assertEqual([(m.name, m.path) for m in movies], [("PS2 opening!.sfd", "/DISC.DAT/@0"), ("deep.sfd", "/DISC.DAT/inner.afs/@0")])

    def test_a_movie_off_a_sector_boundary_is_left_out(self):
        outer = FakeNode(b"AFS\0", 0, [self.movie(0x801)])
        self.assertEqual(cm.find_movies(outer, "/D"), [])

    def test_a_movie_is_named_by_its_sector(self):
        movie = cm.Movie("/D/@0", "PS2 opening!.sfd", 5 * 2048, 2 * 2048 + 1, None)
        self.assertEqual((movie.lsn, movie.sectors), (5, 3))
        self.assertEqual(movie.file_name, "0000005_PS2_opening_.ivf")


class ListChecks(unittest.TestCase):
    def test_the_list_is_what_the_game_reads(self):
        with tempfile.TemporaryDirectory() as work:
            out = Path(work)
            (out / "b.ivf").write_bytes(b"x")
            (out / "a.ivf").write_bytes(b"x")
            cm.write_list(out, {200: "200 30 5 30000 1001 64 64 b.ivf", 100: "100 20 10 30000 1001 512 448 a.ivf"})
            # Exactly the text the game's Library::Parse takes (tests/converted_movies_test.cpp), in disc order
            self.assertEqual((out / "movies.txt").read_text(),
                             "openoutbreak-movies 1\n# disc sector, sectors, pictures, rate (two numbers), width, height, file\n"
                             "100 20 10 30000 1001 512 448 a.ivf\n200 30 5 30000 1001 64 64 b.ivf\n")
            self.assertFalse((out / "movies.txt.new").exists())
            # A later run keeps the lines whose files are still there, and only those
            (out / "b.ivf").unlink()
            self.assertEqual(cm.read_list(out), {100: "100 20 10 30000 1001 512 448 a.ivf"})

    def test_no_list_is_an_empty_start(self):
        with tempfile.TemporaryDirectory() as work:
            self.assertEqual(cm.read_list(Path(work)), {})

    def test_someone_elses_file_is_not_overwritten(self):
        with tempfile.TemporaryDirectory() as work:
            (Path(work) / "movies.txt").write_text("my holiday films\n")
            with self.assertRaises(SystemExit):
                cm.read_list(Path(work))

    def test_the_encoder_keeps_every_picture(self):
        command = cm.encode_command("in.sfd", "out.ivf", 30, 6)
        self.assertEqual(command[command.index("-fps_mode") + 1], "passthrough")
        self.assertEqual(command[command.index("-pix_fmt") + 1], "yuv420p")
        self.assertEqual(command[command.index("-c:v") + 1], "libsvtav1")
        self.assertIn("-an", command)


@unittest.skipUnless(have_encoder(), "ffmpeg with libsvtav1 is not installed: the converting itself was not checked")
class ConvertChecks(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.dir = Path(self.work.name)
        self.out = self.dir / "out"
        self.out.mkdir()
        self.scratch = self.dir / "scratch"
        self.scratch.mkdir()

    def tearDown(self):
        self.work.cleanup()

    def movie(self, name, **how):
        path = self.dir / name
        make_sfd(path, **how)
        data = path.read_bytes()
        return cm.Movie(f"/D/@0", name, 7 * 2048, len(data), FakeNode(data, 7 * 2048))

    def test_a_movie_converts_with_every_picture(self):
        movie = self.movie("pattern.sfd", frames=12)
        line = cm.convert(movie, self.out, self.scratch, crf=40, preset=10)
        self.assertEqual(line, f"7 {movie.sectors} 12 30000 1001 64 64 0000007_pattern.ivf")
        self.assertEqual(cm.read_ivf(self.out / "0000007_pattern.ivf"), (64, 64, 12))
        self.assertEqual(list(self.scratch.iterdir()), [])          # nothing left in the work folder

    def test_a_movie_with_sound_is_left_on_the_disc(self):
        movie = self.movie("talkie.sfd", sound=True)
        with self.assertRaisesRegex(cm.Unusable, "sound"):
            cm.convert(movie, self.out, self.scratch, crf=40, preset=10)
        self.assertEqual(list(self.out.iterdir()), [])
        self.assertEqual(list(self.scratch.iterdir()), [])

    def test_a_size_the_game_cannot_draw_is_left_on_the_disc(self):
        movie = self.movie("tall.sfd", size="64x480", frames=2)
        with self.assertRaisesRegex(cm.Unusable, "not a size"):
            cm.convert(movie, self.out, self.scratch, crf=40, preset=10)
        self.assertEqual(list(self.out.iterdir()), [])

    def test_a_wrong_picture_count_is_thrown_away(self):
        movie = self.movie("pattern.sfd", frames=12)
        real = cm.count_mpeg_pictures
        cm.count_mpeg_pictures = lambda video: real(video) + 1      # as if the encoder had dropped one
        try:
            with self.assertRaisesRegex(cm.Unusable, "13 pictures and the converted file 12"):
                cm.convert(movie, self.out, self.scratch, crf=40, preset=10)
        finally:
            cm.count_mpeg_pictures = real
        self.assertEqual(list(self.out.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
