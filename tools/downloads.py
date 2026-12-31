"""Makes the files players download, one for each system, and checks each: `python3 -I tools/launcher.py downloads [SYSTEM ...]`.

    build/downloads/OpenOutbreak-VERSION-macOS.zip              one app for Apple and Intel chips
                    OpenOutbreak-VERSION-Windows-x64.zip
                    OpenOutbreak-VERSION-Linux-x86_64.tar.gz, -arm64.tar.gz
                    SHA256SUMS.txt                              of all that are there

The games must have been built for the system (tools/port.py), and the kits the launcher is built with must be there (tools/launcher_kits.py). Nothing here
needs the discs; when they are there, the check makes sure that nothing of them is inside.
"""
import functools
import hashlib
import json
import os
import pickle
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

import launcher_kits as kits
import linux_vm
import mac_app
from gamecode import BUILD, DISC, ROOT, run

PROGRAMS = Path(os.environ.get("OUTBREAK_PROGRAMS", BUILD / "port"))        # the games

OUT = BUILD / "downloads"
LLVM = Path("/opt/homebrew/opt/llvm/bin")
MINGW = Path("/opt/homebrew/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32")
NAMES = {"mac": "macOS.zip", "windows-x86_64": "Windows-x64.zip", "linux-x86_64": "Linux-x86_64.tar.gz", "linux-arm64": "Linux-arm64.tar.gz"}
QML_PARTS = ("QtQuick", "QtQuick/Window", "QtQml", "QtQml/Models", "QtQml/WorkerScript")
PLUGINS = {"windows-x86_64": ("platforms/qwindows.dll", "platforms/qoffscreen.dll"),
           "linux": ("platforms/libqxcb.so", "platforms/libqwayland.so", "platforms/libqoffscreen.so", "xcbglintegrations/libqxcb-egl-integration.so",
                     "xcbglintegrations/libqxcb-glx-integration.so", "wayland-shell-integration/libxdg-shell.so", "wayland-graphics-integration-client/libqt-plugin-wayland-egl.so",
                     "wayland-decoration-client/libbradient.so", "platforminputcontexts/libcomposeplatforminputcontextplugin.so", "platforminputcontexts/libibusplatforminputcontextplugin.so")}
# What every system of its kind has. Anything else a program loads has to be in the download
IN_WINDOWS = re.compile(r"(api-ms-win-.*|kernel32|user32|gdi32|shell32|ole32|oleaut32|advapi32|ws2_32|winmm|version|imm32|setupapi|dwmapi|uxtheme|dwrite|d2d1|d3d11|d3d12|dxgi|dcomp|mscms|"
                        r"opengl32|shlwapi|shcore|comdlg32|comctl32|rpcrt4|userenv|netapi32|authz|ntdll|bcrypt|crypt32|secur32|wtsapi32|winspool|mpr|iphlpapi|dnsapi|ucrtbase|"
                        r"cfgmgr32|hid|propsys|runtimeobject|combase|synchronization|d3d9|powrprof|avrt)(\.dll|\.drv)", re.I)
IN_LINUX = re.compile(r"(ld-linux.*|libc|libm|libdl|librt|libpthread|libstdc\+\+|libgcc_s|libX11|libX11-xcb|libxcb|libEGL|libGL|libGLX|libOpenGL|libGLESv2|libfontconfig|libfreetype|"
                      r"libwayland-(client|cursor|egl)|libdrm|libgbm)\.so.*")
NEWEST = {"GLIBC": (2, 35), "GLIBCXX": (3, 4, 30)}  # Ubuntu 22.04's
NEVER = re.compile(r"\.(iso|bin|cue|img|afs|sfd|dat|ps2|adx|nbd|pss)$", re.I)


def version():
    return re.search(r"launcher VERSION ([\d.]+)", (ROOT / "launcher/CMakeLists.txt").read_text())[1]


def stage():
    """What stands behind the version while there is something: beta, beta2, or nothing."""
    return re.search(r"^set\(stage ?(\w*)\)", (ROOT / "launcher/CMakeLists.txt").read_text(), re.M)[1]


def whole_version(between):
    return between.join(filter(None, (version(), stage())))


def games(system):
    """Both programs, for the Mac each joined from its two halves."""
    end = ".exe" if system.startswith("windows") else ""
    parts = ("mac-arm64", "mac-x86_64") if system == "mac" else (system,)
    made = []
    for name in ("outbreak", "outbreak2"):
        halves = [PROGRAMS / part / (name + end) for part in parts]
        if missing := [str(half) for half in halves if not half.exists()]:
            sys.exit(f"downloads: not built: {', '.join(missing)}: python3 -I tools/port.py build SYSTEM, and with --game 2")
        if len(halves) > 1:
            joined = BUILD / "port/mac" / name
            joined.parent.mkdir(parents=True, exist_ok=True)
            run(["lipo", "-create", *halves, "-output", joined])
            run(["strip", "-S", joined])             # notes for debugging name the folders of this Mac
            halves = [joined]
        made += halves
    return made


def build_launcher(system, icon):
    """The launcher for a system, with its tests. Answers the folder with the programs."""
    out, there = BUILD / f"launcher-{system}", []
    folder = out
    if system in kits.LINUX:                        # built in the Linux machine; its programs are then copied here
        there, folder = linux_vm.SHELL, kits.place(system) / "build-launcher"
    kit = kits.place(system)
    more = [f"-DQT_HOST_PATH={kits.HOMEBREW}"] if system.startswith("windows") else [f"-DQT_HOST_PATH={kits.place(kits.MACHINE) / 'qt'}"] if system == "linux-x86_64" else []
    out.mkdir(exist_ok=True)
    log = BUILD / f"launcher-{system}.log"
    log.unlink(missing_ok=True)
    kits.run([*there, "cmake", "-S", ROOT / "launcher", "-B", folder, "-G", "Ninja", *kits.configured(system), f"-DCMAKE_PREFIX_PATH={kit / 'qt'};{kit / 'sdl'}",
              f"-DLAUNCHER_ICON={icon}", *more], log)
    kits.run([*there, "nice", "cmake", "--build", folder, "--parallel", kits.JOBS], log)
    if there:
        kits.run([*there, "sh", "-c", f"mkdir -p '{out}/program' && cp {folder}/program/OpenOutbreak {folder}/program/swap '{out}/program'"], log)
    return out


def licences(folder, system):
    """The licence of everything inside."""
    folder.mkdir(parents=True)
    shutil.copy2(ROOT / "LICENSE", folder / "OpenOutbreak.txt")
    for file in [*(ROOT / "launcher/licences").glob("*.txt"), *(ROOT / "launcher/fonts").glob("OFL-*.txt")]:
        shutil.copy2(file, folder)
    for file in (ROOT / "third_party").glob("*/LICENSE*"):
        shutil.copy2(file, folder / f"{file.parent.name}.txt")
    shutil.copy2(kits.SDL_SOURCE / "LICENSE.txt", folder / "SDL3.txt")
    parts = []                                      # what others wrote and Qt has built in: Qt keeps a list
    for part in ("qtbase", "qtdeclarative"):
        for file in sorted(kits.qt_source(part).glob("src/**/qt_attribution.json")):
            entries = json.loads(file.read_text(), strict=False)
            for entry in entries if isinstance(entries, list) else [entries]:
                copyrights = entry.get("Copyright", "")
                parts.append(f"{entry['Name']}\n{entry.get('License', '')}\n" + "\n".join(copyrights if isinstance(copyrights, list) else [copyrights]))
        for text in (kits.qt_source(part) / "LICENSES").glob("*.txt"):
            (folder / "Qt").mkdir(exist_ok=True)
            shutil.copy2(text, folder / "Qt")
    (folder / "Qt/parts-by-others.txt").write_text("\n\n".join(parts) + "\n")
    if system.startswith("windows"):
        shutil.copy2(MINGW.parent.parent / "COPYING", folder / "mingw-w64.txt")
    else:
        (folder / "GCC-runtime.txt").unlink()


READ_ME = """OpenOutbreak {version}

Biohazard Outbreak File 1 and File 2 on your computer. You need your own Japanese discs as disc images: SLPM-65428 for File 1, SLPM-65692 for File 2.

Open {program}, drop your disc image on the window and choose Play.

Needs: {needs}
Your saves and settings: {place}

More: https://github.com/HAB3X/OpenOutbreak
Licenses: the folder licenses. Not affiliated with Capcom or Sony. No game data is included.
"""


def windows(folder):
    system = "windows-x86_64"
    kit = kits.place(system)
    icon = BUILD / "OpenOutbreak.ico"
    make_ico(icon)
    built = build_launcher(system, icon)
    folder.mkdir(parents=True)
    for file in (built / "program/OpenOutbreak.exe", built / "program/swap.exe", *games(system)):
        shutil.copy2(file, folder)
    copy_qt(kit / "qt", folder, PLUGINS[system], "*.dll")
    places = [kit / "qt/bin", kit / "sdl/bin", MINGW / "lib", MINGW / "bin"]
    shutil.copy2(kit / "sdl/bin/SDL3.dll", folder)                    # the games look for it by name
    waiting = [*folder.rglob("*.exe"), *folder.rglob("*.dll")]
    while waiting:
        for name in loads(waiting.pop(), system):
            source = next((place / name for place in places if (place / name).exists()), None)
            if source and not (folder / name).exists():
                waiting.append(Path(shutil.copy2(source, folder)))
    (folder / "qt.conf").write_text("[Paths]\nPrefix = .\nPlugins = plugins\nQmlImports = qml\n")
    for file in [*folder.rglob("*.dll"), *folder.rglob("*.exe")]:
        run(["x86_64-w64-mingw32-strip", "--strip-unneeded", file])
    without_our_paths(folder, folder / "Qt6Core.dll", kit)
    write_read_me(folder, "OpenOutbreak.exe", "Windows 10 or 11, 64 bit, and a graphics card with Vulkan.", "%APPDATA%\\OpenOutbreak", "\r\n")
    licences(folder / "licenses", system)


def linux(folder, system):
    kit = kits.place(system)
    built = build_launcher(system, "")
    folder.mkdir(parents=True)
    for file in (built / "program/OpenOutbreak", built / "program/swap", *games(system)):
        shutil.copy2(file, folder)
        (folder / file.name).chmod(0o755)
    # In the machine, where the kit is: tools/linux_libraries.py follows what each file loads
    run([*linux_vm.SHELL, "python3", "-I", ROOT / "tools/linux_libraries.py", folder, kit, kits.LINUX[system][1], IN_LINUX.pattern, ",".join(PLUGINS["linux"]), ",".join(QML_PARTS)])
    (folder / "qt.conf").write_text("[Paths]\nPrefix = .\nPlugins = plugins\nQmlImports = qml\n")
    without_our_paths(folder, next(folder.glob("lib/libQt6Core.so.6")), kit)
    write_read_me(folder, "OpenOutbreak", "a 64-bit Linux with glibc 2.35 or later, as Ubuntu has since 22.04, and a graphics driver with Vulkan.", "~/.local/share/OpenOutbreak", "\n")
    licences(folder / "licenses", system)
    texts = folder / "licenses/libraries"
    if (folder / "copyrights").exists():
        (folder / "copyrights").rename(texts)


def mac(folder):
    kit = kits.place("mac")
    icon = BUILD / "OpenOutbreak.icns"
    make_icns(icon)
    built = build_launcher("mac", "")
    app = folder / "OpenOutbreak.app"
    folder.mkdir(parents=True)
    run(["strip", "-S", built / "outbreak-launcher", built / "swap"])
    mac_app.make(app, [built / "outbreak-launcher", built / "swap", *games("mac")], {"CFBundleName": "OpenOutbreak", "CFBundleIdentifier": "openoutbreak.launcher",
                 "CFBundleShortVersionString": version(), "CFBundleVersion": version(), "LSMinimumSystemVersion": kits.OLDEST_MAC}, icon, kit / "qt", [kit / "sdl/lib"])
    without_our_paths(app, app / "Contents/Frameworks/libQtCore.dylib", kit)
    licences(app / "Contents/Resources/licenses", "mac")
    mac_app.seal(app)


def copy_qt(qt, folder, plugins, libraries):
    """Qt's parts that are opened by name while the launcher runs."""
    for plugin in plugins:
        (folder / "plugins" / plugin).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(qt / "plugins" / plugin, folder / "plugins" / plugin)
    for part in QML_PARTS:
        for file in (qt / "qml" / part).iterdir():
            if file.name == "qmldir" or file.match(libraries):
                (folder / "qml" / part).mkdir(parents=True, exist_ok=True)
                shutil.copy2(file, folder / "qml" / part)


def without_our_paths(folder, core, kit):
    """Qt's core writes down where it was installed when it was built, in a place of fixed length that is meant to be changed. qt.conf says where it is now. Messages
    about faults name the compiler's folder and the source's: that becomes slashes, so that no text changes its length."""
    homes = b"|".join(re.escape(str(home).encode()) for home in (kit.parent.parent, Path.home()))
    for file in programs_in(folder):
        data = file.read_bytes()
        cleaned = re.sub(rb"/opt/homebrew/Cellar/[^/\0]+/[^/\0]+|" + homes, lambda m: b"/" * len(m[0]), data)
        if cleaned != data:
            file.write_bytes(cleaned)
    data = core.read_bytes()
    for mark in (b"qt_prfxpath=", b"qt_epfxpath=", b"qt_hpfxpath="):
        data = re.sub(re.escape(mark) + rb"[^\0]+", lambda m: (mark + b"/").ljust(len(m[0]), b"\0"), data)
    old = str(kit / "qt").encode()
    data = data.replace(old, b"/".ljust(len(old), b"\0"))
    core.write_bytes(data)


def write_read_me(folder, program, needs, place, end):
    text = READ_ME.format(version=whole_version(" "), program=program, needs=needs, place=place)
    (folder / "README.txt").write_bytes(text.replace("\n", end).encode())


def pictures_of_icon():
    """The icon in several sizes, drawn by launcher/tools/make_icon.cpp."""
    folder = BUILD / "launcher.iconset"
    folder.mkdir(exist_ok=True)
    run([BUILD / "launcher/make_icon", folder])
    return folder


def make_icns(target):
    run(["iconutil", "-c", "icns", pictures_of_icon(), "-o", target])


def make_ico(target):
    """Windows' form: a table, then the pictures as they are."""
    files = [pictures_of_icon() / f"icon_{name}.png" for name in ("16x16", "32x32", "32x32@2x", "128x128", "256x256")]
    pictures = [(file.read_bytes(), int.from_bytes(file.read_bytes()[16:20], "big")) for file in files]
    at, table, end = 6 + 16 * len(pictures), b"", b""
    for data, size in pictures:
        table += bytes([size % 256, size % 256, 0, 0, 1, 0, 32, 0]) + len(data).to_bytes(4, "little") + (at + len(end)).to_bytes(4, "little")
        end += data
    target.write_bytes(b"\0\0\1\0" + len(pictures).to_bytes(2, "little") + table + end)


# ---- The check

def loads(file, system):
    """The libraries a file names."""
    if system.startswith("windows"):
        return re.findall(r"^  Name: (.+)$", run([LLVM / "llvm-readobj", "--coff-imports", file]), re.M)
    if system == "mac":
        return mac_app.loaded_by(file)
    return re.findall(r"^  (\S+\.so\S*)$", run([LLVM / "llvm-readobj", "--needed-libs", file]), re.M)


def programs_in(folder):
    """All files with machine code."""
    heads = (b"\x7fELF", b"MZ", b"\xca\xfe\xba\xbe", b"\xcf\xfa\xed\xfe")
    found = []
    for file in sorted(folder.rglob("*")):
        if file.is_file() and not file.is_symlink():
            with open(file, "rb") as opened:
                if opened.read(4).startswith(heads):
                    found.append(file)
    return found


def is_right_code(file, system):
    if system == "mac":
        kinds = run(["lipo", "-archs", file]).split()
        oldest = [tuple(map(int, v.split("."))) for v in re.findall(r"minos (\S+)", run(["otool", "-l", file]))]
        return set(kinds) == {"arm64", "x86_64"} and max(oldest) <= tuple(map(int, kits.OLDEST_MAC.split(".")))
    head = run([LLVM / "llvm-readobj", "--file-headers", file])
    return {"windows-x86_64": "IMAGE_FILE_MACHINE_AMD64", "linux-x86_64": "EM_X86_64", "linux-arm64": "EM_AARCH64"}[system] in head


def faults_of_libraries(folder, system):
    files, faults = programs_in(folder), []
    here = {file.name for file in folder.rglob("*")}
    for file in files:
        if not is_right_code(file, system):
            faults.append(f"{file.name} is for another processor or a newer system")
        for name in loads(file, system):
            if system == "mac":
                ours = name.startswith("@executable_path/") and (folder / "OpenOutbreak.app/Contents/MacOS" / name.split("/", 1)[1]).exists()
            else:
                ours = name in here or (IN_WINDOWS if system.startswith("windows") else IN_LINUX).fullmatch(name)
            if not ours:
                faults.append(f"{file.name} loads {name}, which is not inside")
        if system.startswith("windows") and file.suffix == ".exe" and "IMAGE_SUBSYSTEM_WINDOWS_GUI" not in run([LLVM / "llvm-readobj", "--file-headers", file]):
            faults.append(f"{file.name} opens a console window")
        if system in kits.LINUX:
            for name, most in NEWEST.items():
                asked = [tuple(map(int, v.split("."))) for v in re.findall(rf"\b{name}_([\d.]+)", run([LLVM / "llvm-readobj", "--version-info", file]))]
                if asked and max(asked) > most:
                    faults.append(f"{file.name} needs {name} {'.'.join(map(str, max(asked)))}")
    return faults


def faults_of_contents(folder):
    """Paths of this Mac or of the Linux machine, and files as only a disc has them."""
    own = [str(Path.home()).encode(), Path.home().name.encode(), b"/opt/homebrew/Cellar", b"/private/tmp"]
    faults = [f"{file.name}: a file as on the disc" for file in folder.rglob("*") if NEVER.search(file.name)]
    for file in folder.rglob("*"):
        if file.is_file() and not file.is_symlink():
            data = file.read_bytes()
            faults += [f"{file.relative_to(folder)} holds {word.decode()}" for word in own if word in data]
    return faults


@functools.cache
def pieces_of_discs():
    """Short pieces from all over the discs' archives of pictures, sounds, films and rooms, by their first 8 bytes. Not of their programs: the C has the same tables."""
    import disc_image
    kept = BUILD / "pieces-of-discs"                # reading them takes minutes
    if kept.exists():
        return pickle.loads(kept.read_bytes())
    pieces = {}
    for image in (DISC / "disc.iso", DISC.parent / "SLPM_656.92/disc.iso"):
        if not image.exists():
            continue
        with open(image, "rb") as disc:
            for file in disc_image.files(disc):
                if "/" not in file.name or file.size < 1 << 16:
                    continue
                for at in range(0, file.size - 64, max(1 << 16, file.size // 200)):
                    disc.seek(file.start + at)
                    piece = disc.read(48)
                    if len(set(piece)) >= 24:
                        pieces[piece[:8]] = (piece, file.name)
    kept.write_bytes(pickle.dumps(pieces))
    return pieces


def faults_of_disc_data(folder):
    """Looks for those pieces at every place of every file."""
    import numpy as np
    pieces = pieces_of_discs()
    if not pieces:
        return ["no disc to compare with"]
    # A table of 4 million places, most of them empty, throws out nearly every word at one look
    spread, table = np.uint64(0x9E3779B97F4A7C15), np.zeros(1 << 22, bool)
    table[(np.frombuffer(b"".join(pieces), "<u8") * spread) >> np.uint64(42)] = True
    faults = []
    for file in folder.rglob("*"):
        if file.is_file() and not file.is_symlink() and file.stat().st_size >= 48:
            data = file.read_bytes()
            for shift in range(8):
                words = np.frombuffer(data, "<u8", (len(data) - shift) // 8, shift)
                for at in shift + 8 * np.nonzero(table[(words * spread) >> np.uint64(42)])[0]:
                    piece, name = pieces.get(data[at:at + 8], (None, None))
                    if data[at:at + 48] == piece:
                        faults.append(f"{file.name} holds a piece of {name}")
    print(f"  {len(pieces)} pieces of the discs looked for")
    return sorted(set(faults))


def faults_of_licences(folder, system):
    texts = {file.relative_to(place).as_posix() for place in folder.rglob("licenses") for file in place.rglob("*.txt")}
    wanted = ["OpenOutbreak.txt", "README.txt", "SDL3.txt", "GPL-3.txt", "LGPL-3.txt", "OFL-ArchivoNarrow.txt", "OFL-Barlow.txt", "smaa.txt", "xxhash.txt", "Qt/LGPL-3.0-only.txt", "Qt/parts-by-others.txt"]
    if system.startswith("windows"):
        wanted += ["GCC-runtime.txt", "mingw-w64.txt"]
    if system in kits.LINUX:
        wanted += [f"libraries/{file.name}.txt" for file in (folder.glob("*/lib/*") if not (folder / "lib").exists() else folder.glob("lib/*")) if not file.name.startswith(("libQt6", "libSDL3"))]
    return [f"the licence {name} is missing" for name in wanted if name not in texts]


def archive_of(system):
    return OUT / f"OpenOutbreak-{whole_version('-')}-{NAMES[system]}"


def unpack(archive, folder):
    folder.mkdir(parents=True, exist_ok=True)
    run(["tar", "-xf", archive, "-C", folder] if archive.suffix == ".gz" else ["unzip", "-q", archive, "-d", folder])


def check(archive, system):
    """Unpacks the finished file, as a player does, and says what is wrong with it."""
    with tempfile.TemporaryDirectory(dir=OUT) as place:
        folder = Path(place)
        unpack(archive, folder)
        json.loads(next(folder.rglob("recomplauncher.json")).read_text())
        faults = faults_of_libraries(folder, system) + faults_of_contents(folder) + faults_of_disc_data(folder) + faults_of_licences(folder, system)
        if system == "mac":
            run(["codesign", "--verify", "--deep", "--strict", folder / "OpenOutbreak.app"])
    print(f"{'FAIL' if faults else 'PASS'}: {archive.name}: {archive.stat().st_size / 1e6:.0f} MB" + "".join(f"\n  {fault}" for fault in faults[:20]))
    return not faults


def make(system):
    """One download. The folder inside keeps its name from version to version, as in the earlier ones."""
    OUT.mkdir(exist_ok=True)
    archive = archive_of(system)
    work = OUT / f"in-{system}"
    shutil.rmtree(work, ignore_errors=True)
    inside = "" if system == "mac" else {"windows-x86_64": "OpenOutbreak-Windows"}.get(system, f"OpenOutbreak-{NAMES[system].split('.')[0]}")
    folder = work / inside if inside else work
    {"mac": mac, "windows-x86_64": windows}.get(system, lambda place: linux(place, system))(folder)
    shutil.copy2(ROOT / "recomplauncher.json", folder)
    if system != "mac":
        list_files(folder)
    archive.unlink(missing_ok=True)
    if archive.suffix == ".zip":
        subprocess.run(["zip", "-qryX", archive, *(p.name for p in sorted(work.iterdir()))], cwd=work, check=True)          # links stay links
    else:
        def nobodys(entry):
            entry.uid = entry.gid = 0
            entry.uname = entry.gname = ""
            return entry
        with tarfile.open(archive, "w:gz") as packed:
            packed.add(folder, inside, filter=nobodys)
    return check(archive, system)


def list_files(folder):
    """files.txt: what is ours in the folder. An update leaves everything else to the player (launcher/src/installed.cpp)."""
    files = {file.relative_to(folder).as_posix() for file in folder.rglob("*") if not file.is_dir()} | {"files.txt"}
    (folder / "files.txt").write_text("".join(f"{name}\n" for name in sorted(files)))


def main(wanted):
    if unknown := [name for name in wanted if name not in NAMES]:
        sys.exit(f"downloads: no system {' '.join(unknown)}; there are {', '.join(NAMES)}")
    good = all([make(system) for system in wanted or NAMES])
    files = sorted(file for file in OUT.glob(f"OpenOutbreak-{version()}*") if file.is_file())
    (OUT / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(file.read_bytes()).hexdigest()}  {file.name}\n" for file in files))
    print(OUT)
    return good
