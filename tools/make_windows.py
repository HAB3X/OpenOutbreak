#!/usr/bin/env python3
"""Makes the Windows folder (and zip) of a game built for Windows (docs/building-windows.md): Biohazard Outbreak (file1) or
File 2 (file2). Run it on the build machine, a Mac with MinGW-w64; nothing in it is run on Windows.

    python3 tools/make_windows.py file1|file2|both [--build DIR] [--out DIR] [--python DIR]

Each game's folder, Biohazard-Outbreak-File1-Windows (or -File2-) in --out (default BUILD/dist), zipped beside it:

    biohazard-fileN.exe   the game (the C and C++ runtimes linked in: the build's -static), its debug information stripped (about half the size)
    SDL3.dll              SDL 3, which the game loads from its own folder
    Play.cmd              what the player opens: tools/windows_play.py with the folder's Python
    english-patch/        the English patch builder's files (the same set as the Mac app's: tools/make_app.py)
    python/               Python 3.13's Windows embeddable build with Pillow and NumPy (from --python)
    licenses/             the licences of what the folder carries besides its own code
    README.txt

The English patch is built on the player's computer from their own disc (as on the Mac: docs/adr/0001), so the folder needs a
Python with Pillow and NumPy. --python DIR names a folder holding three downloads, none of which this tool fetches:

    python-3.13.*-embed-amd64.zip   https://www.python.org/downloads/windows/ ("Windows embeddable package (64-bit)")
    pillow-*-cp313-*win_amd64.whl   } python3 -m pip download --only-binary=:all: --platform win_amd64
    numpy-*-cp313-*win_amd64.whl    }   --python-version 3.13 --dest DIR pillow numpy

Without --python the folder is for a developer's Windows machine: Play.cmd uses the Python launcher (`py -3`), which must
have Pillow and NumPy installed.
"""
import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import make_app  # noqa: E402

GAMES = {"file1": {"name": "Biohazard Outbreak", "exe": "biohazard-file1.exe", "folder": "Biohazard-Outbreak-File1-Windows"},
         "file2": {"name": "Biohazard Outbreak File 2", "exe": "biohazard-file2.exe", "folder": "Biohazard-Outbreak-File2-Windows"}}
OBJDUMP = "x86_64-w64-mingw32-objdump"
STRIP = "x86_64-w64-mingw32-strip"
SDL_LICENCE = Path.home() / "Developer/sdl3-mingw64/share/licenses/SDL3/LICENSE.txt"
MINGW_LICENCE = Path("/opt/homebrew/opt/mingw-w64/COPYING")
# The DLLs Windows itself has (the game's imports other than SDL3.dll must all be among them)
SYSTEM_DLLS = {"advapi32.dll", "avrt.dll", "bcrypt.dll", "comdlg32.dll", "dnsapi.dll", "gdi32.dll", "imm32.dll", "iphlpapi.dll",
               "kernel32.dll", "msvcrt.dll", "ole32.dll", "oleaut32.dll", "opengl32.dll", "setupapi.dll", "shell32.dll",
               "shlwapi.dll", "user32.dll", "uuid.dll", "version.dll", "winmm.dll", "ws2_32.dll", "dwmapi.dll", "ntdll.dll"}
SYSTEM_DLL_PREFIXES = ("api-ms-win-",)


def imports(binary):
    """The DLLs a Windows program loads (objdump -p's 'DLL Name' lines), lower case."""
    out = subprocess.run([OBJDUMP, "-p", str(binary)], check=True, capture_output=True, text=True).stdout
    return sorted({m.group(1).lower() for m in re.finditer(r"DLL Name: (\S+)", out)})


def check_imports(program):
    """Stops when the program loads a DLL that is neither Windows's nor SDL3.dll (a MinGW runtime DLL means -static was lost)."""
    foreign = [d for d in imports(program) if d != "sdl3.dll" and d not in SYSTEM_DLLS and not d.startswith(SYSTEM_DLL_PREFIXES)]
    if foreign:
        sys.exit(f"{program.name} loads DLLs the folder doesn't carry: {', '.join(foreign)}")


def copy_python(source, python):
    """python/: the embeddable Python with Pillow and NumPy unpacked into Lib/site-packages (its ._pth file told where they
    are: the embeddable build reads only the paths that file names). Returns [(licence file, name in licenses/)]."""
    def one(pattern):
        found = sorted(source.glob(pattern))
        if len(found) != 1:
            sys.exit(f"{source}: wants exactly one {pattern} (found {len(found)}; see the top of tools/make_windows.py)")
        return found[0]
    embed = one("python-3.13.*-embed-amd64.zip")
    with zipfile.ZipFile(embed) as z:
        z.extractall(python)
    site = python / "Lib" / "site-packages"
    site.mkdir(parents=True)
    licences = [(python / "LICENSE.txt", "python/LICENSE.txt")]
    for package in ("pillow", "numpy"):
        wheel = one(f"{package}-*-cp313-*win_amd64.whl")
        with zipfile.ZipFile(wheel) as z:
            z.extractall(site)
        for info in site.glob(f"{package}-*.dist-info"):
            licences += [(p, f"{package}/{p.relative_to(info).as_posix()}") for p in info.rglob("*")
                         if p.is_file() and re.search(r"licen[cs]e|copying", p.name, re.I)]
    pths = list(python.glob("python3*._pth"))
    if len(pths) != 1:
        sys.exit(f"{embed.name}: wants exactly one python3*._pth file (found {len(pths)})")
    pth = pths[0]
    lines = pth.read_text().splitlines()
    if "." not in lines:
        sys.exit(f"{pth}: not in the expected form (a line '.'): Lib\\site-packages not added")
    lines.insert(lines.index(".") + 1, "Lib\\site-packages")
    pth.write_text("\r\n".join(lines) + "\r\n")
    return licences


def play_cmd(game, bundled_python):
    python = '"%~dp0python\\python.exe"' if bundled_python else "py -3"
    return ("@echo off\r\n"
            "rem Starts the game: the English patch made from your disc first when it's due (english-patch\\tools\\windows_play.py)\r\n"
            f'{python} -I "%~dp0english-patch\\tools\\windows_play.py" {game} %*\r\n'
            "if errorlevel 1 pause\r\n")


def readme(game, bundled_python):
    name = GAMES[game]["name"]
    python = ("" if bundled_python else
              "This folder has no Python of its own: Play.cmd uses yours (py -3), which needs Pillow and NumPy\r\n"
              "(py -3 -m pip install pillow numpy).\r\n\r\n")
    return (f"{name} for Windows {make_app.VERSION}\r\n\r\n"
            "You need your own disc image of the Japanese release (an .iso, or a .cue/.bin).\r\n\r\n"
            "Open Play.cmd. The first time, the game asks for your disc image; then the English patch is made from it\r\n"
            "(about a minute), and the game starts in English. Your settings, keys and saves are kept in the game's\r\n"
            "settings folder, not in this one.\r\n\r\n" + python +
            "Not affiliated with Capcom or Sony. No game data is included. The licences of what this folder carries\r\n"
            "are in licenses\\.\r\n")


def licences(folder, found):
    fonts = make_app.runtime_dir() / "runtime/fonts"
    found = list(found) + [(SDL_LICENCE, "sdl3/LICENSE.txt"), (MINGW_LICENCE, "mingw-w64/COPYING"),
                           (fonts / "OFL-Fredoka.txt", "fonts/OFL-Fredoka.txt"),
                           (fonts / "LICENSE-LuckiestGuy.txt", "fonts/LICENSE-LuckiestGuy.txt"),
                           (fonts / "README.md", "fonts/README.md"),
                           (make_app.runtime_dir() / "runtime/third_party/stb/LICENSE.txt", "stb/LICENSE.txt"),
                           (ROOT / "LICENSE", "biohazard-outbreak/LICENSE")]
    for source, name in found:
        if not source.exists():
            sys.exit(f"{source}: missing licence")
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, folder / name)
    (folder / "README.txt").write_text(
        "The licences of what this folder carries besides its own code (biohazard-outbreak/: MIT):\r\n"
        "  sdl3/       SDL 3 (zlib)\r\n"
        "  mingw-w64/  the MinGW-w64 runtime and winpthreads linked into the game (ZPL 2.1 and others; GCC's own runtime\r\n"
        "              is under the GCC Runtime Library Exception, which needs no notice)\r\n"
        "  fonts/      Luckiest Guy (Apache 2.0) and Fredoka (SIL Open Font License 1.1)\r\n"
        "  stb/        stb_truetype (public domain or MIT)\r\n"
        "  python/, pillow/, numpy/: Python 3.13 (PSF License), Pillow (MIT-CMU) and NumPy (BSD 3-Clause), when the folder\r\n"
        "              carries them: they make the English patch on your computer\r\n")


def make(game, build, out, python_source):
    """GAME's folder in `out` and its zip beside it; returns the zip."""
    g = GAMES[game]
    program = build / g["exe"]
    sdl = build / "SDL3.dll"
    for needed in (program, sdl):
        if not needed.exists():
            sys.exit(f"{needed}: not built (cmake --build {build})")
    check_imports(program)
    folder = out / g["folder"]
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    shutil.copy2(program, folder / program.name)
    # (the build's debug information left out: about half the size)
    subprocess.run([STRIP, "--strip-debug", str(folder / program.name)], check=True)
    shutil.copy2(sdl, folder / "SDL3.dll")
    builder = folder / "english-patch"
    digest = hashlib.sha256()
    files = make_app.builder_files(game)
    files["tools/windows_play.py"] = ROOT / "tools/windows_play.py"
    for name, source in sorted(files.items()):
        (builder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, builder / name)
        digest.update(name.encode() + b"\0" + source.read_bytes())
    # The patch is made again when this changes: a folder with other translations or tools
    (builder / "VERSION").write_text(f"{make_app.VERSION} {digest.hexdigest()[:16]}\n")
    found = copy_python(python_source, folder / "python") if python_source else []
    licences(folder / "licenses", found)
    (folder / "Play.cmd").write_bytes(play_cmd(game, python_source is not None).encode())
    (folder / "README.txt").write_bytes(readme(game, python_source is not None).encode())
    archive = out / f"{g['folder']}.zip"
    archive.unlink(missing_ok=True)
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                z.write(path, path.relative_to(out).as_posix())
    size = sum(p.stat().st_size for p in folder.rglob("*") if p.is_file())
    print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB (the folder {size / 1e6:.0f} MB)")
    return archive


def main():
    p = argparse.ArgumentParser(description="The Windows folder and zip of a game built for Windows")
    p.add_argument("game", choices=["file1", "file2", "both"])
    p.add_argument("--build", default=str(ROOT / "build-windows"), help="the Windows build's folder (build-windows)")
    p.add_argument("--out", help="where the folders and zips go (BUILD/dist)")
    p.add_argument("--python", help="the folder with the embeddable Python and the Pillow and NumPy wheels (see the top)")
    a = p.parse_args()
    build = Path(a.build).resolve()
    out = Path(a.out).resolve() if a.out else build / "dist"
    out.mkdir(parents=True, exist_ok=True)
    python_source = Path(a.python).resolve() if a.python else None
    for game in ("file1", "file2") if a.game == "both" else (a.game,):
        make(game, build, out, python_source)


if __name__ == "__main__":
    main()
