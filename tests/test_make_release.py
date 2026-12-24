#!/usr/bin/env python3
"""Checks of tools/make_release.py that build nothing: what may not be in a download, the notes made from commits, the checks file, the
plan a dry run prints, and that the script has no way to publish.

    python3 tests/test_make_release.py
"""
import contextlib
import io
import re
import sys
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import make_release as R  # noqa: E402


class Contents(unittest.TestCase):
    def test_what_a_release_holds_is_let_through(self):
        ok = [("OpenOutbreak.app/Contents/MacOS/biohazard-file1", 71 << 20), ("OpenOutbreak-Windows/biohazard-file2.exe", 36 << 20),
              ("OpenOutbreak-Windows/libstdc++-6.dll", 28 << 20), ("OpenOutbreak.app/Contents/Frameworks/QtGui.framework/Versions/A/QtGui", 17 << 20),
              ("x/python/site-packages/numpy/.dylibs/libscipy_openblas64_.dylib", 65 << 20), ("OpenOutbreak-Linux-arm64/lib/libSDL3.so.0", 3 << 20),
              ("OpenOutbreak-Linux-arm64/english-patch/translations/file1/menu.tsv", 4000), ("OpenOutbreak-Linux-arm64/README.txt", 900)]
        self.assertEqual(R.forbidden_members(ok), [])

    def test_disc_data_cards_and_patches_are_caught(self):
        for name in ("a/Bio Hazard Outbreak - File 1.iso", "a/NETBIO00.DAT", "a/data/r001.afs", "a/movie/op.pss", "a/english-file1.patch",
                     "a/cards/Mcd001.ps2", "a/SLPM_654.28", "a/local.json", "a/voice/x.adx", "a/bar.gsrec"):
            self.assertEqual(len(R.forbidden_members([(name, 100)])), 1, name)

    def test_a_large_file_that_is_no_program_is_asked_about(self):
        found = R.forbidden_members([("a/assets/pack.bin", 40 << 20), ("a/assets/small.bin", 1 << 20)])
        self.assertEqual([name for name, _ in found], ["a/assets/pack.bin"])
        self.assertIn("40 MB", found[0][1])

    def test_reads_zip_and_tar_and_sums_them(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            (folder / "f.txt").write_text("hello")
            with zipfile.ZipFile(folder / "a.zip", "w") as z:
                z.write(folder / "f.txt", "top/f.txt")
            with tarfile.open(folder / "b.tar.gz", "w:gz") as t:
                t.add(folder / "f.txt", "top/f.txt")
            self.assertEqual(R.members_of(folder / "a.zip"), [("top/f.txt", 5)])
            self.assertEqual(R.members_of(folder / "b.tar.gz"), [("top/f.txt", 5)])
            lines = R.sha256_lines([folder / "f.txt"])
            self.assertEqual(lines, ["2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824  f.txt"])


LOG = ("\x01The room list shows who is in each room\n\nsrc/online_room.cpp\nsrc/online_room.h\ntests/online_room_test.cpp\n"
       "\x01Verify mode counts the ported source's calls\n\ntools/replay_run.py\n"
       "\x01Five volume rows\n\nsrc/sound_mix.cpp\n"
       "\x01The playthrough test\n\ntools/playtest.py\ntests/test_playtest.py\n")


class Notes(unittest.TestCase):
    def test_a_commit_goes_under_the_area_most_of_its_files_are_in(self):
        self.assertEqual(R.area_of(["src/online_room.cpp", "src/online_room.h", "tests/online_room_test.cpp"]), "Online")
        self.assertEqual(R.area_of(["src/sound_mix.cpp"]), "Sound")
        self.assertEqual(R.area_of(["src/original.cpp", "src/rules.cpp", "src/mods.cpp"]), "Rules and difficulty")
        self.assertEqual(R.area_of(["tools/playtest.py", "docs/x.md"]), "Behind the scenes (tools, tests, documents)")
        self.assertEqual(R.area_of(["src/leon.cpp"]), "The games themselves")
        self.assertEqual(R.area_of([]), "Behind the scenes (tools, tests, documents)")

    def test_notes_group_the_commits_and_leave_private_work_out(self):
        commits = R.read_commits(LOG)
        self.assertEqual(len(commits), 4)
        notes, left_out = R.release_notes("0.3.0-test3", "v0.2.0", commits, [("OpenOutbreak-0.3.0-test3-macOS.zip", "111 MB")],
                                          [("linux", "the Linux machine is not set up")])
        self.assertEqual(left_out, ["Verify mode counts the ported source's calls"])
        self.assertNotIn("ported source", notes)
        self.assertTrue(notes.startswith("# OpenOutbreak 0.3.0 test build 3\n"))
        self.assertIn("## What is new since v0.2.0", notes)
        self.assertLess(notes.index("**Online**"), notes.index("**Sound**"))
        self.assertIn("- The room list shows who is in each room", notes)
        self.assertIn("- OpenOutbreak-0.3.0-test3-macOS.zip: 111 MB", notes)
        self.assertIn("- linux: not in this build (the Linux machine is not set up)", notes)
        self.assertIn("No game data, no discs", notes)
        self.assertIn("DRAFT", notes)

    def test_notes_never_name_an_ai_or_a_co_author(self):
        notes, _ = R.release_notes("0.3.0", "v0.2.0", R.read_commits(LOG), [], [])
        self.assertIsNone(re.search(r"claude|anthropic|co-authored|\bAI\b", notes, re.I))

    def test_checks_file_lists_every_step_and_what_is_left_by_hand(self):
        text = R.checks_text("0.3.0-test3", "abc1234", [("mac arm64: build", "done", "300 s"), ("linux", "skipped", "not set up"),
                                                         ("ctest in build", "FAILED", "status 8; see log\n      error: x")], ["a private subject"])
        self.assertIn("| mac arm64: build | done | 300 s |", text)
        self.assertIn("| linux | skipped | not set up |", text)
        self.assertIn("| ctest in build | FAILED | status 8; see log |", text)
        self.assertIn("Nothing was published, tagged or pushed.", text)
        self.assertIn("- a private subject", text)
        self.assertIn("playtest.py", text)


class ReleaseLine(unittest.TestCase):
    def test_a_commit_off_the_release_branch_is_refused(self):
        kept = R.git
        R.git = lambda *args: "" if args[0] == "status" else ("aaaa" if RELEASE in args else "bbbb")
        try:
            with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaises(SystemExit) as stop:
                    R.main(["--dry-run", "--only", "mac", "--since", "x", "--out", str(Path(folder) / "o")])
        finally:
            R.git = kept
        text = str(stop.exception.code)
        self.assertTrue("openoutbreak-launcher" in text or "disc image" in text, text)          # (no discs: stopped even earlier)


RELEASE = R.RELEASE_BRANCH


class NeverPublishes(unittest.TestCase):
    def test_the_script_has_no_command_that_publishes(self):
        source = (ROOT / "tools" / "make_release.py").read_text()
        code = "\n".join(line.split("#")[0] for line in source.split('"""', 2)[2].splitlines())
        for word in ('"push"', '"tag"', '"gh"', "git push", "gh release", "upload", "curl", "requests", "urllib"):
            self.assertFalse(word in code, word)
        self.assertEqual(set(re.findall(r'git\("([a-z-]+)"', code)), {"rev-parse", "describe", "status", "log"})

    def test_a_dry_run_prints_the_plan_and_makes_nothing(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder) / "release"
            text = io.StringIO()
            with contextlib.redirect_stdout(text):
                try:
                    status = R.main(["--dry-run", "--allow-dirty", "--any-branch", "--only", "mac", "--since", "HEAD", "--no-game-starts", "--out", str(out)])
                except SystemExit as stop:          # (a computer without the discs or the Mac tools: the script says so and makes nothing either)
                    status = stop.code
            self.assertFalse(out.exists())
            if status == 0:
                plan = text.getvalue()
                self.assertIn("-DDECOMP_PORT_DIR=", plan)
                self.assertIn("make_app.py qt-launcher --release --arch universal", plan)
                self.assertIn("-E 'controls_check|ui_text_check'", plan)
                self.assertIn("release_check.py --tree", plan)
                self.assertLess(plan.index("test_playtest.py"), plan.index("mac arm64: configure") if "mac arm64: configure" in plan else plan.index("cmake -S . -B build "))


if __name__ == "__main__":
    unittest.main()
