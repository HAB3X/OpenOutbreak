"""Runs in the Linux machine, for tools/downloads.py: puts Qt, SDL and every library they load into a download's folder, each finding the others there.

    linux_libraries.py FOLDER KIT TRIPLE SYSTEM_PATTERN PLUGIN,... QML_PART,...

SYSTEM_PATTERN matches the names of libraries that every Linux with a window has. The rest comes from the kit or from Ubuntu's packages, with its licence.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path

folder, kit, triple, pattern = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3], re.compile(sys.argv[4])
plugins, parts = sys.argv[5].split(","), sys.argv[6].split(",")
root = kit / "sysroot"
places = [kit / "qt/lib", kit / "sdl/lib", root / "usr/lib" / triple, root / "lib" / triple]


def said(*command):
    return subprocess.run([str(c) for c in command], capture_output=True, text=True, check=True).stdout


def owner(library):
    """The package of Ubuntu's that a library is from: libxcb-util.so.1 is libxcb-util1's. The names differ, so the texts are gone through by likeness."""
    stem = library.split(".so")[0]
    found = [text for text in (root / "usr/share/doc").glob("*/copyright") if re.fullmatch(re.escape(stem) + r"[-\d]*", text.parent.name)]
    if not found:
        sys.exit(f"linux_libraries: no licence for {library}")
    return found[0]


copied = {}
for name in plugins:
    copied[folder / "plugins" / name] = kit / "qt/plugins" / name
for part in parts:
    for file in (kit / "qt/qml" / part).iterdir():
        if file.name == "qmldir" or file.suffix == ".so":
            copied[folder / "qml" / part / file.name] = file
copied[folder / "lib/libSDL3.so.0"] = kit / "sdl/lib/libSDL3.so.0"             # the games look for it by name
waiting = [folder / name for name in ("OpenOutbreak", "outbreak", "outbreak2")]
for target, source in copied.items():
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source.resolve(), target)
    if target.name != "qmldir":
        waiting.append(target)
while waiting:
    file = waiting.pop()
    for name in said("patchelf", "--print-needed", file).split():
        target = folder / "lib" / name
        if pattern.fullmatch(name) or target.exists():
            continue
        source = next((place / name for place in places if (place / name).exists()), None)
        if not source:
            sys.exit(f"linux_libraries: {file.name} loads {name}, which is nowhere")
        shutil.copy2(source.resolve(), target)
        waiting.append(target)
        if places.index(source.parent) > 1:
            (folder / "copyrights").mkdir(exist_ok=True)
            shutil.copy2(owner(name), folder / "copyrights" / f"{name}.txt")
for file in [p for p in folder.rglob("*") if p.is_file() and p.read_bytes()[:4] == b"\x7fELF"]:
    file.chmod(0o755)
    said("llvm-strip-21", "--strip-unneeded", file)
    if file.name not in ("outbreak", "outbreak2"):                            # the games look into lib/ as they are linked
        said("patchelf", "--set-rpath", "$ORIGIN" + ("" if file.parent.name == "lib" else "/" + "../" * len(file.parent.relative_to(folder).parts) + "lib"), file)
