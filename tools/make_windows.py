#!/usr/bin/env python3
"""Makes the Windows folder (and zip) of a game built for Windows (docs/building-windows.md): Biohazard Outbreak (file1) or
File 2 (file2). Run it on the build machine, a Mac with MinGW-w64; nothing in it is run on Windows.

    python3 tools/make_windows.py file1|file2|both [--build DIR] [--out DIR] [--python DIR]
    python3 tools/make_windows.py launcher [--build DIR] [--launcher-build DIR] [--out DIR] [--python DIR]

launcher: one folder, OpenOutbreak-Windows, whose "OpenOutbreak.exe" (the Qt launcher, launcher-qt/,
docs/launcher.md) is what the player opens in place of Play.cmd: both games, Qt's and MinGW-w64's C++ runtime DLLs, the
builder and the Python, every DLL checked to be Windows's own or in the folder.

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
import os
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
# The DLLs Windows itself has (the game's imports other than SDL3.dll must all be among them; the launcher's and Qt's too)
SYSTEM_DLLS = {"advapi32.dll", "avrt.dll", "bcrypt.dll", "comdlg32.dll", "dnsapi.dll", "gdi32.dll", "imm32.dll", "iphlpapi.dll",
               "kernel32.dll", "msvcrt.dll", "ole32.dll", "oleaut32.dll", "opengl32.dll", "setupapi.dll", "shell32.dll",
               "shlwapi.dll", "user32.dll", "uuid.dll", "version.dll", "winmm.dll", "ws2_32.dll", "dwmapi.dll", "ntdll.dll",
               "authz.dll", "mpr.dll", "netapi32.dll", "userenv.dll", "d3d9.dll", "d3d11.dll", "d3d12.dll", "dwrite.dll",
               "dxgi.dll", "uxtheme.dll", "mscms.dll", "shcore.dll", "wtsapi32.dll"}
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
    found = list(found) + make_app.font_licences() + [
                           (SDL_LICENCE, "sdl3/LICENSE.txt"), (MINGW_LICENCE, "mingw-w64/COPYING"),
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
        "  fonts/      Luckiest Guy (Apache 2.0) and Fredoka (SIL Open Font License 1.1): the menus' and the patch's pictures';\r\n"
        "              Arimo, Archivo Narrow, Barlow, Nunito Sans and Inter (SIL Open Font License 1.1): the patch's pictures'\r\n"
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
    files = make_app.builder_files(game)
    files["tools/windows_play.py"] = ROOT / "tools/windows_play.py"
    make_app.copy_builder(folder / "english-patch", files)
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


# --- the launcher's folder (launcher-qt/, docs/launcher.md) -------------------------------------------------------------

LAUNCHER_FOLDER = "OpenOutbreak-Windows"
# Qt built for Windows with this MinGW-w64 (docs/launcher.md) and MinGW-w64's own C++ runtime, which Qt's DLLs load
QT_WINDOWS = Path(os.environ.get("QT_WINDOWS", Path.home() / "Developer/qt6-mingw64/6.12.1"))
MINGW_RUNTIME = [Path("/opt/homebrew/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32/lib"),
                 Path("/opt/homebrew/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32/bin")]
# The plug-ins Qt needs on Windows: the platform's, and the Windows 10/11 look
QT_PLUGINS = ["platforms/qwindows.dll", "styles/qmodernwindowsstyle.dll"]


def is_system_dll(name):
    return name in SYSTEM_DLLS or name.startswith(SYSTEM_DLL_PREFIXES)


def deploy_dlls(folder, programs):
    """What windeployqt does, from the Mac: each DLL the programs (and the DLLs found) load that isn't Windows's own, copied
    from Qt's bin or MinGW-w64's runtime into the folder. Stops when one is found nowhere."""
    places = [QT_WINDOWS / "bin", *MINGW_RUNTIME]
    waiting = list(programs)
    while waiting:
        for dll in imports(waiting.pop()):
            if is_system_dll(dll) or dll == "sdl3.dll":
                continue
            target = next((p for p in folder.iterdir() if p.name.lower() == dll), None)
            if target is not None:
                continue
            source = next((place / f for place in places if place.is_dir() for f in os.listdir(place) if f.lower() == dll), None)
            if source is None:
                sys.exit(f"{dll}: not Windows's own, and not in Qt's bin or MinGW-w64's runtime ({', '.join(map(str, places))})")
            shutil.copy2(source, folder / source.name)
            waiting.append(folder / source.name)


def check_folder_dlls(folder):
    """Every program and DLL in the folder loads only Windows's own DLLs and the folder's (a plug-in's from the folder too)."""
    present = {p.name.lower() for p in folder.iterdir()}
    missing = []
    for binary in [*folder.glob("*.exe"), *folder.glob("*.dll"), *folder.glob("*/*.dll")]:
        missing += [f"{binary.relative_to(folder)}: {d}" for d in imports(binary) if not is_system_dll(d) and d not in present]
    if missing:
        sys.exit("loaded but not in the folder:\n" + "\n".join(missing))


def launcher_readme(bundled_python):
    python = ("" if bundled_python else
              "This folder has no Python of its own: the launcher uses yours (python.exe on the PATH), which needs\r\n"
              "Pillow and NumPy.\r\n\r\n")
    return (f"OpenOutbreak {make_app.VERSION} for Windows: Biohazard Outbreak File 1 and File 2\r\n\r\n"
            "You need your own disc image of the Japanese release (an .iso, or a .cue/.bin).\r\n\r\n"
            "Open \"OpenOutbreak.exe\". The first time, its install wizard asks for your disc image and the\r\n"
            "language; in English the English patch is made from your disc (about a minute). Then the launcher opens:\r\n"
            "choose File 1 or File 2, change the settings, and press Play. Your settings, keys and saves are kept in\r\n"
            "the games' settings folders (%APPDATA%), not in this one.\r\n\r\n" + python +
            "Not affiliated with Capcom or Sony. No game data is included. The licences of what this folder carries\r\n"
            "are in licenses\\.\r\n")


def make_launcher_folder(build, launcher_build, out, python_source):
    """The one folder with the launcher (what the player opens), both games (each one built), Qt and the C++ runtime's DLLs,
    the builder and the Python, and its zip beside it; returns the zip."""
    launcher = launcher_build / "biohazard-launcher.exe"
    if not launcher.exists():
        sys.exit(f"{launcher}: not built (docs/launcher.md)")
    games = [g for g in GAMES if (build / GAMES[g]["exe"]).exists()]
    if not games or not (build / "SDL3.dll").exists():
        sys.exit(f"{build}: neither game is built, or SDL3.dll is missing (cmake --build {build})")
    folder = out / LAUNCHER_FOLDER
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    programs = []
    for game in games:
        program = build / GAMES[game]["exe"]
        check_imports(program)
        programs.append(folder / program.name)
        shutil.copy2(program, programs[-1])
    shutil.copy2(launcher, folder / "OpenOutbreak.exe")
    programs.append(folder / "OpenOutbreak.exe")
    for program in programs:
        subprocess.run([STRIP, "--strip-debug", str(program)], check=True)
    shutil.copy2(build / "SDL3.dll", folder / "SDL3.dll")
    plugins = []
    for plugin in QT_PLUGINS:
        (folder / plugin).parent.mkdir(exist_ok=True)
        shutil.copy2(QT_WINDOWS / "plugins" / plugin, folder / plugin)
        plugins.append(folder / plugin)
    deploy_dlls(folder, [folder / "OpenOutbreak.exe", *plugins])
    check_folder_dlls(folder)
    files = {}
    for game in games:
        files.update(make_app.builder_files(game))
    make_app.copy_builder(folder / "english-patch", files)
    found = copy_python(python_source, folder / "python") if python_source else []
    # Qt's licences, those of the libraries built into it included (FreeType, HarfBuzz, libpng, PCRE2, zlib...)
    found += [(p, f"qt/{p.name}") for p in sorted(make_app.QT_LICENCES.glob("*.txt"))]
    licences(folder / "licenses", found)
    with open(folder / "licenses/README.txt", "a", newline="") as readme:
        readme.write("  qt/        Qt 6 (LGPL 3, which builds on the GPL 3), with the licences of what it has built in: the\r\n"
                     "              launcher's windows. Qt 6.12.1, built unchanged from Qt's source\r\n"
                     "              (https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/) with MinGW-w64. The\r\n"
                     "              launcher loads it from Qt6Core.dll, Qt6Gui.dll, Qt6Widgets.dll and the plug-ins in\r\n"
                     "              platforms\\ and styles\\: replace them with your own compatible Qt 6 build for MinGW-w64 x64\r\n"
                     "              to use it instead. The launcher's source is launcher-qt/ in the game's repository (MIT).\r\n")
    (folder / "README.txt").write_bytes(launcher_readme(python_source is not None).encode())
    shutil.copy2(ROOT / "recomplauncher.json", folder / "recomplauncher.json")
    archive = out / f"OpenOutbreak-{make_app.VERSION}-Windows-x64.zip"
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
    p.add_argument("game", choices=["file1", "file2", "both", "launcher"])
    p.add_argument("--build", default=str(ROOT / "build-windows"), help="the Windows build's folder (build-windows)")
    p.add_argument("--out", help="where the folders and zips go (BUILD/dist)")
    p.add_argument("--python", help="the folder with the embeddable Python and the Pillow and NumPy wheels (see the top)")
    p.add_argument("--launcher-build", default=str(ROOT / "build-launcher-windows"),
                   help="launcher: the launcher's Windows build folder (build-launcher-windows)")
    a = p.parse_args()
    build = Path(a.build).resolve()
    out = Path(a.out).resolve() if a.out else build / "dist"
    out.mkdir(parents=True, exist_ok=True)
    python_source = Path(a.python).resolve() if a.python else None
    if a.game == "launcher":
        make_launcher_folder(build, Path(a.launcher_build).resolve(), out, python_source)
        return
    for game in ("file1", "file2") if a.game == "both" else (a.game,):
        make(game, build, out, python_source)


if __name__ == "__main__":
    main()
