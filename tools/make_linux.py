#!/usr/bin/env python3
"""Makes the Linux folder and tarball of both games with the Qt launcher (docs/building-linux.md). Run it on Linux, on the
machine that built them (it reads ELF files with readelf and rewrites their library paths with patchelf).

    PS2_RUNTIME_DIR=$PWD/ps2-native-runtime python3 tools/make_linux.py --arch x86_64|arm64 --build DIR \
        --launcher-build DIR --sdl DIR [--out DIR]

The folder, OpenOutbreak-Linux-<arch> in --out (default BUILD/dist), packed beside it as
OpenOutbreak-<version>-Linux-<arch>.tar.gz:

    biohazard-launcher    what the player opens: the install wizard and launcher (launcher-qt/), on the system's Qt 6
    biohazard-file1, -2   the games, debug information stripped, finding SDL in lib/ ($ORIGIN/lib)
    lib/libSDL3.so.0      SDL 3 (it loads X11, Wayland, PipeWire, PulseAudio and ALSA itself when they are there)
    english-patch/        the English patch builder's files (the same set as the Mac app's: tools/make_app.py builder_files)
    licenses/             the licences of what the folder carries besides its own code
    recomplauncher.json   how RecompLauncher sets the games up and starts them (docs/launcher.md)
    README.txt

The English patch is built on the player's computer from their own disc with the system's Python 3, Pillow and NumPy (the
launcher runs python3 when the folder has no python/: launcher-qt/src/layout.cpp). Every ELF file in the folder is checked to
load only the folder's libraries and those the README names as the system's.
"""
import argparse
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import make_app  # noqa: E402

GAMES = ("biohazard-file1", "biohazard-file2")
LAUNCHER = "biohazard-launcher"
SDL = "libSDL3.so.0"
# The libraries a Linux system has: the C and C++ runtimes (glibc, libstdc++, libgcc) and, for the launcher only, Qt 6 and
# OpenGL (README.txt's packages). Anything else an ELF file loads must be in the folder
SYSTEM_LIBRARIES = re.compile(r"(libc|libm|libdl|libpthread|librt|libresolv|libstdc\+\+|libgcc_s)\.so\.\d+$|ld-linux-.*\.so\.\d+$")
LAUNCHER_LIBRARIES = re.compile(r"libQt6(Core|Gui|Widgets)\.so\.6$|lib(GL|GLX|OpenGL|EGL)\.so\.\d+$")


def run(*cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def needed(binary):
    """The libraries an ELF file loads (readelf -d's NEEDED entries)."""
    return re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", run("readelf", "-d", str(binary)))


def glibc_needed(binaries):
    """The newest glibc symbol version the files use: the oldest glibc they run on."""
    versions = set()
    for binary in binaries:
        versions.update(re.findall(r"GLIBC_(\d+(?:\.\d+)+)", run("readelf", "--dyn-syms", "-W", str(binary))))
    return max(versions, key=lambda v: tuple(map(int, v.split("."))))


def check_libraries(folder):
    """Stops when an ELF file loads a library that is neither the system's (SYSTEM_LIBRARIES; Qt and OpenGL for the
    launcher) nor in lib/."""
    bundled = {p.name for p in (folder / "lib").iterdir()}
    foreign = []
    for binary in [folder / LAUNCHER, *(folder / g for g in GAMES if (folder / g).exists()), *(folder / "lib").iterdir()]:
        for library in needed(binary):
            allowed = (SYSTEM_LIBRARIES.fullmatch(library) or library in bundled or
                       (binary.name == LAUNCHER and LAUNCHER_LIBRARIES.fullmatch(library)))
            if not allowed:
                foreign.append(f"{binary.name}: {library}")
    if foreign:
        sys.exit("loaded but neither the system's nor in lib/:\n" + "\n".join(foreign))


def licences(folder, sdl_prefix):
    found = make_app.font_licences() + [
        (sdl_prefix / "share/licenses/SDL3/LICENSE.txt", "sdl3/LICENSE.txt"),
        (make_app.runtime_dir() / "runtime/third_party/stb/LICENSE.txt", "stb/LICENSE.txt"),
        (ROOT / "LICENSE", "biohazard-outbreak/LICENSE")]
    for source, name in found:
        if not source.exists():
            sys.exit(f"{source}: missing licence")
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, folder / name)
    (folder / "README.txt").write_text(
        "The licences of what this folder carries besides its own code (biohazard-outbreak/: MIT):\n"
        "  sdl3/   SDL 3 (zlib): lib/libSDL3.so.0\n"
        "  fonts/  Luckiest Guy (Apache 2.0) and Fredoka (SIL Open Font License 1.1): the menus' and the patch's pictures';\n"
        "          Arimo, Archivo Narrow, Barlow, Nunito Sans and Inter (SIL Open Font License 1.1): the patch's pictures'\n"
        "  stb/    stb_truetype (public domain or MIT)\n"
        "Qt 6 (LGPL 3) is not in this folder: the launcher loads your system's Qt libraries, so any compatible Qt 6 build you\n"
        "install replaces it. Qt's source: https://download.qt.io/official_releases/qt/\n"
        "Python, Pillow and NumPy are your system's too.\n")


def readme(arch, glibc):
    return (f"OpenOutbreak {make_app.VERSION} for Linux ({arch}): Biohazard Outbreak File 1 and File 2\n\n"
            "You need your own disc image of the Japanese release (an .iso, or a .cue/.bin).\n\n"
            f"The programs need glibc {glibc} or later (Ubuntu 26.04 has it). The launcher and the English patch need\n"
            "these from your distribution (Debian and Ubuntu package names):\n\n"
            "    sudo apt install libqt6widgets6 qt6-qpa-plugins python3 python3-pil python3-numpy\n\n"
            "Open biohazard-launcher. The first time, its install wizard asks for your disc image and the language; in\n"
            "English the English patch is made from your disc (about a minute). Then the launcher opens: choose File 1\n"
            "or File 2, change the settings, and press Play. Your settings, keys and saves are kept in\n"
            "~/.local/share (or $XDG_DATA_HOME), not in this folder.\n\n"
            "Not affiliated with Capcom or Sony. No game data is included. The licences of what this folder carries are\n"
            "in licenses/.\n")


def make(arch, build, launcher_build, sdl_prefix, out):
    """The folder and its tarball beside it; returns the tarball."""
    launcher = launcher_build / LAUNCHER
    games = [g for g in GAMES if (build / g).exists()]
    sdl = (sdl_prefix / "lib" / SDL).resolve()
    for path in (launcher, sdl):
        if not path.exists():
            sys.exit(f"{path}: not built (docs/building-linux.md)")
    if not games:
        sys.exit(f"{build}: neither game is built")
    folder = out / f"OpenOutbreak-Linux-{arch}"
    if folder.exists():
        shutil.rmtree(folder)
    (folder / "lib").mkdir(parents=True)
    shutil.copy2(sdl, folder / "lib" / SDL)
    for program in [*games, LAUNCHER]:
        shutil.copy2((launcher_build if program == LAUNCHER else build) / program, folder / program)
    for binary in [folder / g for g in games] + [folder / LAUNCHER, folder / "lib" / SDL]:
        run("llvm-strip", "--strip-debug", str(binary))
        # The build's own library paths taken out: the games find SDL beside them, the launcher Qt in the system
        run("patchelf", "--remove-rpath", str(binary))
    for game in games:
        run("patchelf", "--set-rpath", "$ORIGIN/lib", str(folder / game))
    check_libraries(folder)
    files = {}
    for game in games:
        files.update(make_app.builder_files(game.removeprefix("biohazard-")))
    make_app.copy_builder(folder / "english-patch", files)
    licences(folder / "licenses", sdl_prefix)
    glibc = glibc_needed([folder / g for g in games] + [folder / LAUNCHER, folder / "lib" / SDL])
    (folder / "README.txt").write_text(readme(arch, glibc))
    shutil.copy2(ROOT / "recomplauncher.json", folder / "recomplauncher.json")
    archive = out / f"OpenOutbreak-{make_app.VERSION}-Linux-{arch}.tar.gz"
    archive.unlink(missing_ok=True)
    with tarfile.open(archive, "w:gz", compresslevel=9) as tar:
        tar.add(folder, arcname=folder.name, filter=_owned_by_nobody)
    size = sum(p.stat().st_size for p in folder.rglob("*") if p.is_file())
    print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB (the folder {size / 1e6:.0f} MB, glibc {glibc} or later)")
    return archive


def _owned_by_nobody(info):
    """A tar entry without the build machine's user and group (the player's own user owns what they unpack)."""
    info.uid = info.gid = 0
    info.uname = info.gname = ""
    return info


def main():
    p = argparse.ArgumentParser(description="The Linux folder and tarball of both games with the Qt launcher")
    p.add_argument("--arch", required=True, choices=["x86_64", "arm64"])
    p.add_argument("--build", required=True, help="the games' build folder")
    p.add_argument("--launcher-build", required=True, help="the launcher's build folder (launcher-qt/)")
    p.add_argument("--sdl", required=True, help="the folder SDL 3 was installed in (its lib/ and share/licenses/)")
    p.add_argument("--out", help="where the folder and tarball go (BUILD/dist)")
    a = p.parse_args()
    build = Path(a.build).resolve()
    out = Path(a.out).resolve() if a.out else build / "dist"
    out.mkdir(parents=True, exist_ok=True)
    make(a.arch, build, Path(a.launcher_build).resolve(), Path(a.sdl).resolve(), out)


if __name__ == "__main__":
    main()
