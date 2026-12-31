"""Puts programs and every library they load into one Mac app, so that it runs on a Mac that has nothing else installed.

Qt's own tool for this copies all of Qt's button styles, databases and players as well: 147 MB. This one follows what each file loads.
"""
import os
import plistlib
import re
import shutil
import sys
from pathlib import Path

from gamecode import run

QT = Path(os.environ.get("QT", "/opt/homebrew/share/qt"))       # for an app for this Mac alone; a download brings its own (tools/downloads.py)
HOMEBREW = Path("/opt/homebrew/lib")
# What Qt opens by name while it runs: the way to the screen, the one without a screen for tests, and the parts of QML in use
PLUGINS = ["platforms/libqcocoa.dylib", "platforms/libqoffscreen.dylib"]
QML_PARTS = ["QtQuick", "QtQuick/Window", "QtQml", "QtQml/Models", "QtQml/WorkerScript"]
IN_SYSTEM = ("/usr/lib/", "/System/")


def loaded_by(file):
    """The libraries a file names, but not itself and not the system's."""
    own = run(["otool", "-D", file]).splitlines()[1:]
    names = re.findall(r"^\t(\S+) \(compat", run(["otool", "-L", file]), re.M)
    return [name for name in names if name not in own and not name.startswith(IN_SYSTEM)]


def found(name, beside, places):
    """The real file behind a library's name. Homebrew writes full paths, or paths that start at a list of places (@rpath)."""
    if not name.startswith("@"):
        return Path(name).resolve()
    rest = name.split("/", 1)[1]
    for place in (beside.parent, *places):
        if (place / rest).exists():
            return (place / rest).resolve()
    sys.exit(f"mac_app: {beside} loads {name}, which is nowhere")


def name_in_app(library):
    return library.name if library.suffix == ".dylib" else f"lib{library.name}.dylib"        # a framework's library has a bare name


def take_libraries(app, files, places):
    """Copies all that `files`, already in the app, load, and what those load, and has each look in the app. Answers {copy: original}."""
    folder = app / "Contents/Frameworks"
    folder.mkdir()
    taken, waiting = {}, list(files.items())
    while waiting:
        copy, original = waiting.pop()
        changes = []
        for name in loaded_by(original):
            library = found(name, original, places)
            target = folder / name_in_app(library)
            if target not in taken:
                shutil.copy2(library, target)
                target.chmod(0o755)
                taken[target] = library
                waiting.append((target, library))
            elif taken[target] != library:
                sys.exit(f"mac_app: two libraries are called {target.name}: {taken[target]} and {library}")
            changes += ["-change", name, f"@executable_path/../Frameworks/{target.name}"]
        if copy.parent == folder:
            changes += ["-id", f"@executable_path/../Frameworks/{copy.name}"]
        # Places where this Mac has the libraries; in the app every name says where it is
        for place in sorted(set(re.findall(r"cmd LC_RPATH\n.*\n\s+path (.+) \(offset", run(["otool", "-l", copy])))):
            changes += ["-delete_rpath", place]
        if changes:
            run(["install_name_tool", *changes, copy])
    return taken


def make(app, programs, details, icon, qt=QT, places=(HOMEBREW,)):
    """The app with these programs, the first of which opens. Answers {library in the app: where it came from}."""
    shutil.rmtree(app, ignore_errors=True)
    contents = app / "Contents"
    files = {}
    for source, target in [*((p, f"MacOS/{p.name}") for p in programs), *((qt / "plugins" / p, f"PlugIns/{p}") for p in PLUGINS),
                           *((file, f"Resources/qml/{part}/{file.name}") for part in QML_PARTS for file in (qt / "qml" / part).iterdir() if file.is_file())]:
        target = contents / target
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        target.chmod(0o755 if target.parent.name == "MacOS" or target.suffix == ".dylib" else 0o644)
        if target.parent.name == "MacOS" or target.suffix == ".dylib":
            files[target] = Path(source).resolve()
    taken = take_libraries(app, files, [qt / "lib", *places])
    shutil.copy2(icon, contents / "Resources" / icon.name)
    (contents / "Resources/qt.conf").write_text("[Paths]\nPlugins = PlugIns\nQmlImports = Resources/qml\n")
    (contents / "Info.plist").write_bytes(plistlib.dumps({
        "CFBundleExecutable": programs[0].name, "CFBundleIconFile": icon.name, "CFBundlePackageType": "APPL", "NSHighResolutionCapable": True,
        "LSMinimumSystemVersion": "13.0",
        "NSLocalNetworkUsageDescription": "OpenOutbreak finds and joins rooms of players in your home network.",
        # Without these words the system ends a program that opens the microphone. With them it asks the player, the first time
        "NSMicrophoneUsageDescription": "Voice Chat, when you turn it on: the players in your room hear you while you hold the key.", **details}))
    return taken


def seal(app):
    """Signs it, which every program for Apple chips needs, and checks that nothing is loaded from elsewhere."""
    files = [f for f in app.rglob("*") if f.is_file() and not f.is_symlink() and (f.suffix == ".dylib" or f.parent.name == "MacOS")]
    first = plistlib.loads((app / "Contents/Info.plist").read_bytes())["CFBundleExecutable"]
    for file in sorted(files, key=lambda f: (f.parent.name == "MacOS", f.name == first)):         # the one that opens comes last: signing it looks at those beside it
        run(["codesign", "--force", "--sign", "-", file])
    run(["codesign", "--force", "--sign", "-", app])
    run(["codesign", "--verify", "--deep", "--strict", app])
    outside = [f"{file.name}: {name}" for file in files for name in loaded_by(file) if not name.startswith("@executable_path/")]
    if outside:
        sys.exit("mac_app: loaded from outside the app:\n" + "\n".join(outside))
