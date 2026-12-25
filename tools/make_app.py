#!/usr/bin/env python3
"""Makes a double-clickable Mac app of a built game: Biohazard Outbreak (file1) or File 2 (file2). Both kinds hold a copy of
the build's program and SDL3 (each non-system library in Contents/Frameworks: nothing is loaded from Homebrew) and are signed
ad hoc, as Apple silicon needs.

    python3 tools/make_app.py file1|file2|both [--out DIR] [--disc PATH] [--arch arm64|x86_64|universal]
    python3 tools/make_app.py file1|file2|both --release [--out DIR] [--disc PATH] [--arch ...]
    python3 tools/make_app.py launcher [--release] [--out DIR] [--arch ...]
    python3 tools/make_app.py qt-launcher [--release] [--out DIR] [--arch ...] [--launcher-build DIR]

qt-launcher: one app, "OpenOutbreak", whose executable is the Qt launcher (launcher-qt/, docs/launcher.md)
with both games, Qt, the Python and the English patch builder inside it; its install wizard takes the player's disc.

For this Mac (the default, on the Desktop): the app starts the game with the disc image from local.json (or --disc) and the
English patch built here from that disc and translations/ (tools/bh_build_patch.py), with the game's title logo as its icon.
Make it again after a rebuild, a change to the translations, or a change of keys in the PC menus' Controls: its patch's key
caps are the keys bound when it's made.

--release: the app to share (docs/RELEASING.md), with none of the disc's data in it. On its first launch it asks for the
player's disc image and checks it (the game's --disc-check), then builds the English patch from it into the settings folder
with the Python, Pillow and NumPy it carries (tools/app_python.py) and the builder's files (Resources/english-patch); it builds
it again when the app or the disc changes, or the keys do (bindings.txt newer than the patch: tools/app_launcher.sh). Its icon
is drawn, not the game's. Each app is checked by launching it as a player would (with --disc's or local.json's disc, headless)
and zipped as Biohazard-Outbreak-File1-macOS.zip / -File2- in --out (default build/dist).

--arch: the processors the app runs on. arm64 (the default) takes the program from build/, x86_64 from build-x86_64/
(docs/building-intel-mac.md), universal joins the two with lipo; SDL3 is taken from what each build was linked with
(Homebrew's for arm64, ~/Developer/sdl3-x86_64 for x86_64) and joined the same way. The launcher is built for the same
processors. A release's Python needs Pillow and NumPy with code for each of them: --python-wheels DIR gives the wheels for
the processors this Mac's install lacks (tools/app_python.py says how to fetch them, and stops when they're missing).

Both keep their settings, key bindings and saves where run.sh's runs do (~/Library/Application Support/PS2 Native
Runtime/<the game's executable>): the runtime's folder doesn't depend on how the game was started. Options can be passed for
a test run: open -a "Biohazard Outbreak" --args --run-seconds 60 --snapshots DIR --snapshot-at 50.
"""
import argparse
import hashlib
import json
import modulefinder
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import app_python  # noqa: E402
import bh_archive  # noqa: E402
import make_icon  # noqa: E402

GAMES = {
    "file1": {"name": "Biohazard Outbreak", "id": "org.biohazardoutbreak.mac.file1", "exe": "biohazard-file1",
              "code": "SLPM_654.28", "zip": "Biohazard-Outbreak-File1-macOS.zip"},
    "file2": {"name": "Biohazard Outbreak File 2", "id": "org.biohazardoutbreak.mac.file2", "exe": "biohazard-file2",
              "code": "SLPM_656.92", "zip": "Biohazard-Outbreak-File2-macOS.zip"},
}
VERSION = "0.4.0-test1"
SYSTEM = ("/usr/lib/", "/System/")
RELEASE_OUT = ROOT / "build" / "dist"
# Each processor's build folder, and the processors of each --arch
BUILDS = {"arm64": ROOT / "build", "x86_64": ROOT / "build-x86_64"}
ARCHS = {"arm64": ("arm64",), "x86_64": ("x86_64",), "universal": ("arm64", "x86_64")}


def run(*cmd, **kwargs):
    return subprocess.run(cmd, check=True, capture_output=True, text=True, **kwargs).stdout


def references(binary):
    """The libraries a Mach-O loads (otool -L), its own install name left out."""
    own = run("otool", "-D", str(binary)).splitlines()[1:]
    lines = run("otool", "-L", str(binary)).splitlines()[1:]
    return [p for p in (line.strip().split(" (compatibility")[0] for line in lines) if p not in own]


def runtime_dir():
    return bh_archive.runtime_tools().parent


def title_picture(game, disc, binary):
    """A picture of the game's title screen (work/title-GAME.png), taken by running the game headless if there isn't one."""
    picture = ROOT / "work" / f"title-{game}.png"
    if picture.exists():
        return picture
    shots = ROOT / "work" / f"title-{game}-shots"
    state = ROOT / "work" / f"title-{game}-state"
    for d in (shots, state):
        shutil.rmtree(d, ignore_errors=True)
        d.mkdir(parents=True)
    keys = ",".join(f"{t}:Escape:0.3" for t in (20, 27, 34, 41))
    subprocess.run([str(binary), "--disc", str(disc), "--headless", "--run-seconds", "52",
                    "--key", keys, "--snapshot-at", "50", "--snapshots", str(shots), "--memcards", str(state),
                    "--settings", str(state)], check=True, capture_output=True)
    taken = sorted(shots.glob("*.png"))
    if not taken:
        sys.exit(f"{game}: the title screen wasn't photographed")
    taken[-1].rename(picture)
    return picture


def build_binary(game, arch):
    """The built program of one processor (BUILDS), checked to be that processor's."""
    binary = BUILDS[arch] / GAMES[game]["exe"]
    if not binary.exists():
        sys.exit(f"{binary}: not built (cmake --build {BUILDS[arch].name})")
    if run("lipo", "-archs", str(binary)).split() != [arch]:
        sys.exit(f"{binary}: not an {arch} program ({run('lipo', '-archs', str(binary)).strip()})")
    return binary


def non_system_libraries(binary):
    """{reference: the file} of the libraries outside the system a single-processor Mach-O loads, @rpath/ references found
    through its own rpaths (an x86_64 build's SDL3 is @rpath/libSDL3.0.dylib from ~/Developer/sdl3-x86_64/lib)."""
    found = {}
    for reference in references(binary):
        if reference.startswith(SYSTEM):
            continue
        if reference.startswith("@rpath/"):
            places = [Path(r) / reference.removeprefix("@rpath/") for r in app_python.rpaths(binary) if not r.startswith("@")]
        else:
            places = [Path(reference)]
        library = next((p.resolve() for p in places if p.exists()), None)
        if library is None:
            sys.exit(f"{binary}: can't find {reference}")
        if any(not r.startswith(SYSTEM) for r in references(library)):
            sys.exit(f"{library}: loads other non-system libraries ({references(library)}): bundle those too")
        found[reference] = library
    return found


def join(files, archs, output):
    """One Mach-O at output with each processor's code from files (one per processor, in archs' order): copied for one,
    joined with lipo for several (each file thinned to its processor first: Homebrew's SDL3 may be universal itself)."""
    if len(files) == 1:
        shutil.copy2(files[0], output)
        return
    with tempfile.TemporaryDirectory() as tmp:
        thin = []
        for file, arch in zip(files, archs):
            slice_ = Path(tmp) / f"{arch}-{file.name}"
            if run("lipo", "-archs", str(file)).split() == [arch]:
                shutil.copy2(file, slice_)
            else:
                run("lipo", str(file), "-thin", arch, "-output", str(slice_))
            thin.append(str(slice_))
        run("lipo", "-create", *thin, "-output", str(output))


def add_program(app, exe, builds, archs):
    """A program (one build per processor in archs' order: copied, or joined with lipo) into the app's Contents/MacOS, with
    each non-system library it loads in Contents/Frameworks (its install name @rpath/NAME) and the build's rpaths replaced by
    Frameworks'. Returns {library name: [each processor's file]}."""
    macos, frameworks = app / "Contents/MacOS", app / "Contents/Frameworks"
    for d in (macos, frameworks):
        d.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        slices, libraries = [], {}  # libraries: {name: [each processor's file]}
        for binary, a in zip(builds, archs):
            slice_ = Path(tmp) / f"{a}-{binary.name}"
            shutil.copy2(binary, slice_)
            for reference, library in non_system_libraries(binary).items():
                libraries.setdefault(library.name, []).append(library)
                run("install_name_tool", "-change", reference, f"@rpath/{library.name}", str(slice_))
            # Its libraries from the app only: a build's rpaths (Homebrew's lib) would be searched first
            for rpath in app_python.rpaths(slice_):
                run("install_name_tool", "-delete_rpath", rpath, str(slice_))
            run("install_name_tool", "-add_rpath", "@executable_path/../Frameworks", str(slice_))
            slices.append(slice_)
        join(slices, archs, macos / exe)
    for name, files in libraries.items():
        if len(files) != len(archs):
            sys.exit(f"{name}: loaded by only some of the builds ({', '.join(map(str, files))})")
        if not (frameworks / name).exists():
            join(files, archs, frameworks / name)
            run("install_name_tool", "-id", f"@rpath/{name}", str(frameworks / name))
    return libraries


def bundle(game, out, launcher, arch):
    """The app's skeleton: the program in Contents/MacOS with each non-system library it loads in Contents/Frameworks (its
    install name @rpath/NAME), the launcher as the app's executable, the Info.plist; each for --arch's processors (one
    processor's build each, joined). Returns (app, [the libraries' files, the first processor's])."""
    g = GAMES[game]
    archs = ARCHS[arch]
    builds = [build_binary(game, a) for a in archs]
    app = out / f"{g['name']}.app"
    if app.exists():
        shutil.rmtree(app)
    macos = app / "Contents/MacOS"
    (app / "Contents/Resources").mkdir(parents=True)
    libraries = add_program(app, g["exe"], builds, archs)
    (macos / "Biohazard").write_text(launcher)
    (macos / "Biohazard").chmod(0o755)
    plist = {
        "CFBundleDevelopmentRegion": "en",
        "CFBundleExecutable": "Biohazard",
        "CFBundleIconFile": "AppIcon",
        "CFBundleIdentifier": g["id"],
        "CFBundleInfoDictionaryVersion": "6.0",
        "CFBundleName": g["name"],
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": VERSION,
        "CFBundleVersion": VERSION,
        "LSApplicationCategoryType": "public.app-category.action-games",
        "LSMinimumSystemVersion": max((minimum_macos(b) for b in builds), key=lambda v: tuple(map(int, v.split(".")))),
        "NSHighResolutionCapable": True,
        "GCSupportsControllerUserInteraction": True,
    }
    (app / "Contents/Info.plist").write_bytes(plistlib.dumps(plist))
    return app, [files[0] for files in libraries.values()]


def minimum_macos(binary):
    """The macOS a single-processor program was built for at least (its LC_BUILD_VERSION's minos)."""
    for line in run("otool", "-l", str(binary)).splitlines():
        if line.strip().startswith("minos "):
            return line.split()[1]
    sys.exit(f"{binary}: no minimum macOS in its load commands")


def sign_and_check(app):
    """Signed ad hoc (each plug-in, library and program, then the bundle), the signature verified, and no Mach-O in the app
    loading anything from outside the system or the app. (The programs are signed again because only arm64 links come
    signed: an x86_64 or universal one isn't.)"""
    programs = [p for p in (app / "Contents/MacOS").iterdir() if app_python.is_macho(p)]
    plugins = app / "Contents/PlugIns"  # the Qt launcher's (macdeployqt): inside-out, before the bundle
    plugins = [p for p in plugins.rglob("*") if p.is_file() and app_python.is_macho(p)] if plugins.is_dir() else []
    for code in [*plugins, *(app / "Contents/Frameworks").iterdir(), *programs]:
        run("codesign", "--force", "--sign", "-", str(code))
    run("codesign", "--force", "--sign", "-", str(app))
    run("codesign", "--verify", "--deep", "--strict", str(app))
    outside = []
    for path in app.rglob("*"):
        if path.is_file() and not path.is_symlink() and app_python.is_macho(path):
            outside += [f"{path.relative_to(app)}: {r}" for r in references(path)
                        if not r.startswith(SYSTEM + ("@rpath/", "@loader_path/", "@executable_path/"))]
            outside += [f"{path.relative_to(app)}: rpath {r}" for r in app_python.rpaths(path) if not r.startswith("@")]
    if outside:
        sys.exit("still loaded from outside the app:\n" + "\n".join(outside))
    run("touch", str(app))


def make(game, out, disc, arch):
    """The app for this Mac: this disc, the English patch built now."""
    g = GAMES[game]
    app, _ = bundle(game, out, f"""#!/bin/sh
DIR="$(cd "$(dirname "$0")" && pwd)"
DISC="$(cat "$DIR/../Resources/disc.txt")"
if [ ! -f "$DISC" ]; then
    osascript -e 'display alert "Disc image not found" message "Put the disc image back where it was, or run tools/make_app.py again with --disc."' >/dev/null
    exit 1
fi
for a in "$@"; do
    shift
    case "$a" in -psn_*) ;; --prepare) exit 0 ;; *) set -- "$@" "$a" ;; esac
done
# The launcher's character mods, as tools/app_launcher.sh lays them (from this repository's tools)
SETTINGS="$HOME/Library/Application Support/PS2 Native Runtime/{g['code']}"
if grep -q '^[^#]' "$SETTINGS/characters.txt" 2>/dev/null; then
    if "{sys.executable}" "{ROOT / 'tools/bh_character_patch.py'}" {game} "$SETTINGS/characters.txt" "$SETTINGS/characters.patch" \
        >"$SETTINGS/characters-patch.log" 2>&1; then
        set -- --patch "$SETTINGS/characters.patch" "$@"
    else
        osascript -e 'display alert "The character mods could not be put in" message "'"$(tail -n 2 "$SETTINGS/characters-patch.log")"'"' >/dev/null
    fi
fi
# The rooms edited with tools/bh_rdt_edit.py, as tools/app_launcher.sh lays them
[ -f "$SETTINGS/rooms.patch" ] && set -- --patch "$SETTINGS/rooms.patch" "$@"
exec "$DIR/{g['exe']}" --disc "$DISC" --patch "$DIR/../Resources/english.patch" "$@"
""", arch)
    resources = app / "Contents/Resources"
    (resources / "disc.txt").write_text(str(disc) + "\n")
    # The English, from this disc and the translations as they are now (the keys of the settings folder's bindings.txt)
    subprocess.run([sys.executable, str(ROOT / "tools" / "bh_build_patch.py"), game, str(resources / "english.patch")],
                   check=True, stdout=subprocess.DEVNULL, env={**os.environ, f"{game.upper()}_DISC": str(disc)})
    make_icon.write_icns(make_icon.draw(title_picture(game, disc, build_binary(game, ARCHS[arch][0])), game), resources / "AppIcon.icns")
    sign_and_check(app)
    # The disc remembered in the game's settings folder too, as a release app's first launch does: the launcher finds it there
    run(str(app / "Contents/MacOS" / g["exe"]), "--disc", str(disc), "--disc-check", "--headless")
    print(app)


# --- the release ----------------------------------------------------------------------------------------------------------

def builder_files(game):
    """{path in Resources/english-patch: the file}: what tools/bh_build_patch.py reads to build GAME's patch, in the
    repository's layout (the builder finds them from its own folder; the runtime's part from $PS2_RUNTIME_DIR)."""
    files = {}
    # (and the character patch's, tools/app_launcher.sh's: a finder each, as each script is its __main__)
    for script in ("bh_build_patch.py", "bh_character_patch.py"):
        finder = modulefinder.ModuleFinder(path=[str(ROOT / "tools"), str(runtime_dir() / "tools")])
        finder.run_script(str(ROOT / "tools" / script))
        for module in finder.modules.values():
            source = Path(module.__file__ or "")
            if source.parent == ROOT / "tools":
                files[f"tools/{source.name}"] = source
            elif source.parent == runtime_dir() / "tools":
                files[f"ps2-native-runtime/tools/{source.name}"] = source
    if "ps2-native-runtime/tools/disc.py" not in files:
        sys.exit("bh_build_patch.py no longer imports the runtime's tools/disc.py: check builder_files")
    translate = tomllib.loads((ROOT / "config/translate.toml").read_text())
    for name in {game, translate[game].get("fallback", game)}:
        files.update({f"translations/{name}/{p.name}": p for p in (ROOT / "translations" / name).iterdir() if p.is_file()})
    files["translations/pictures-shared.toml"] = ROOT / "translations/pictures-shared.toml"
    for config in ("translate.toml", f"{game}.toml"):
        files[f"config/{config}"] = ROOT / "config" / config
    files["src/controls.cpp"] = ROOT / "src/controls.cpp"  # the controls' defaults: bh_pictures reads its table
    files.update({f"ps2-native-runtime/runtime/fonts/{p.name}": p for p in (runtime_dir() / "runtime/fonts").glob("*.ttf")})
    files.update({f"translations/fonts/{p.name}": p for p in (ROOT / "translations/fonts").glob("*.ttf")})
    return files


def copy_builder(builder, files):
    """The builder's files ({path in the folder: the file}) copied into `builder`, with its VERSION: this release's and a
    digest of the files, so a patch is made again when the translations or tools change."""
    digest = hashlib.sha256()
    for name, source in sorted(files.items()):
        (builder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, builder / name)
        digest.update(name.encode() + b"\0" + source.read_bytes())
    (builder / "VERSION").write_text(f"{VERSION} {digest.hexdigest()[:16]}\n")


def font_licences():
    """[(licence file, name in licenses/)] of every font a download carries: the runtime's (the PC menus') and
    translations/fonts (the English patch's pictures')."""
    fonts = runtime_dir() / "runtime/fonts"
    return [(fonts / "OFL-Fredoka.txt", "fonts/OFL-Fredoka.txt"),
            (fonts / "LICENSE-LuckiestGuy.txt", "fonts/LICENSE-LuckiestGuy.txt"),
            (fonts / "README.md", "fonts/README.md"),
            *[(p, f"fonts/{p.name}") for p in sorted((ROOT / "translations/fonts").glob("OFL-*.txt"))],
            (ROOT / "translations/fonts/README.md", "fonts/README-pictures.md")]


def licences(resources, libraries, python_licences):
    """Contents/Resources/licenses: Python's, Pillow's, NumPy's, each bundled library's (its Homebrew package's LICENSE.txt),
    the fonts' and stb_truetype's."""
    folder = resources / "licenses"
    found = list(python_licences)
    for library in libraries:  # /opt/homebrew/Cellar/sdl3/3.4.16/lib/libSDL3.0.dylib: the package is lib's parent
        package = library.parent.parent
        found.append((package / "LICENSE.txt", f"{package.parent.name}/LICENSE.txt"))
    found += font_licences() + [(runtime_dir() / "runtime/third_party/stb/LICENSE.txt", "stb/LICENSE.txt")]
    for source, name in found:
        if not source.exists():
            sys.exit(f"{source}: missing licence")
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, folder / name)
    (folder / "README.txt").write_text(
        "The licences of what this app carries besides its own code:\n"
        "  python/  Python 3.13 (PSF License Agreement), which builds the English patch on your Mac\n"
        "  pillow/  Pillow (MIT-CMU), with the licences of the libraries in it (FreeType, HarfBuzz, libjpeg, libpng, ...)\n"
        "  numpy/   NumPy (BSD 3-Clause), with the licences of what it bundles\n"
        "  sdl3/    SDL 3 (zlib)\n"
        "  fonts/   Luckiest Guy (Apache 2.0) and Fredoka (SIL Open Font License 1.1): the PC menus' and the patch's pictures';\n"
        "           Arimo, Archivo Narrow, Barlow, Nunito Sans and Inter (SIL Open Font License 1.1): the patch's pictures'\n"
        "  stb/     stb_truetype (public domain or MIT)\n")


def make_release(game, out, disc, arch, wheels=None):
    """The app to share (no disc data in it), checked as a player would launch it, and zipped. Returns the zip."""
    g = GAMES[game]
    launcher = (ROOT / "tools/app_launcher.sh").read_text()
    for key, value in (("@GAME_UPPER@", game.upper()), ("@GAME@", game), ("@EXE@", g["exe"]), ("@NAME@", g["name"])):
        launcher = launcher.replace(key, value)
    app, libraries = bundle(game, out, launcher, arch)
    resources = app / "Contents/Resources"
    python_licences = app_python.copy(resources / "python", ARCHS[arch], wheels)
    builder = resources / "english-patch"
    copy_builder(builder, builder_files(game))
    run(str(resources / "python/bin/python3"), "-m", "compileall", "-q", "--invalidation-mode", "unchecked-hash",
        str(builder), env=app_python.environment(resources / "python"))
    licences(resources, libraries, python_licences)
    make_icon.write_icns(make_icon.draw_plain(game, runtime_dir() / "runtime/fonts/Fredoka-Bold.ttf"),
                         resources / "AppIcon.icns")
    sign_and_check(app)
    check_release(game, app, disc)
    archive = out / g["zip"]
    archive.unlink(missing_ok=True)
    run("ditto", "-c", "-k", "--keepParent", str(app), str(archive))
    print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB (the app {app_python.size(app) / 1e6:.0f} MB)")
    return archive


def check_release(game, app, disc):
    """The app launched as on a player's first launch (a new settings folder, only the system's PATH, headless for a few
    seconds) must build the same patch as this folder's builder does with the same bindings, and leave the app's signature
    good (nothing written into it)."""
    with tempfile.TemporaryDirectory(prefix="bh-release-check-") as tmp:
        settings = Path(tmp) / "settings"
        log = settings / "english-patch.log"
        result = subprocess.run([str(app / "Contents/MacOS/Biohazard"), "--disc", str(disc), "--settings", str(settings),
                                 "--headless", "--mute", "--run-seconds", "3"],
                                env={"PATH": "/usr/bin:/bin", "HOME": tmp}, capture_output=True, text=True)
        if result.returncode != 0 or not (settings / "english.patch").exists():
            sys.exit(f"{app.name}: the first launch failed ({result.returncode}):\n{result.stderr[-2000:]}\n"
                     f"{log.read_text() if log.exists() else ''}")
        here = Path(tmp) / "here.patch"
        subprocess.run([sys.executable, str(ROOT / "tools/bh_build_patch.py"), game, str(here)], check=True,
                       stdout=subprocess.DEVNULL,
                       env={**os.environ, f"{game.upper()}_DISC": str(disc), "BH_SETTINGS": str(settings)})
        if here.read_bytes() != (settings / "english.patch").read_bytes():
            sys.exit(f"{app.name}: its English patch differs from this folder's builder's")
        run("codesign", "--verify", "--deep", "--strict", str(app))
    print(f"{app.name}: first launch checked (its English patch is this folder's builder's, byte for byte)")


# --- the launcher ---------------------------------------------------------------------------------------------------------

LAUNCHER = {"name": "Biohazard Outbreak Launcher", "id": "org.biohazardoutbreak.mac.launcher",
            "zip": "Biohazard-Outbreak-Launcher-macOS.zip"}


def make_launcher(out, games, release, arch):
    """The launcher (launcher/, SwiftUI) for --arch's processors with both games' apps inside it (Contents/Resources/Games,
    from `games`: the Desktop's for this Mac, build/dist's for the release, or --out's when given); the release's zipped."""
    swift = ["swift", "build", "-c", "release", "--package-path", str(ROOT / "launcher")]
    swift += [option for a in ARCHS[arch] for option in ("--arch", a)]
    run(*swift)
    binary = Path(run(*swift, "--show-bin-path").strip())
    binary = binary / "Launcher"
    apps = [games / f"{GAMES[g]['name']}.app" for g in GAMES]
    missing = [a for a in apps if not a.is_dir()]
    if missing:
        sys.exit(f"the games' apps aren't made yet: {', '.join(map(str, missing))}")
    app = out / f"{LAUNCHER['name']}.app"
    if app.exists():
        shutil.rmtree(app)
    (app / "Contents/MacOS").mkdir(parents=True)
    resources = app / "Contents/Resources"
    (resources / "Games").mkdir(parents=True)
    shutil.copy2(binary, app / "Contents/MacOS/Launcher")
    for game_app in apps:
        run("ditto", str(game_app), str(resources / "Games" / game_app.name))
    make_icon.write_icns(make_icon.draw_plain("launcher", runtime_dir() / "runtime/fonts/Fredoka-Bold.ttf", "FILE 1+2"),
                         resources / "AppIcon.icns")
    plist = {
        "CFBundleDevelopmentRegion": "en",
        "CFBundleExecutable": "Launcher",
        "CFBundleIconFile": "AppIcon",
        "CFBundleIdentifier": LAUNCHER["id"],
        "CFBundleInfoDictionaryVersion": "6.0",
        "CFBundleName": "Biohazard Outbreak",
        "CFBundleDisplayName": LAUNCHER["name"],
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": VERSION,
        "CFBundleVersion": VERSION,
        "LSApplicationCategoryType": "public.app-category.action-games",
        "LSMinimumSystemVersion": "14.0",
        "NSHighResolutionCapable": True,
        # Disc images and mods can be opened with it (dropped on its icon): it takes them as a drop on its window
        "CFBundleDocumentTypes": [{"CFBundleTypeName": "Disc image or mod", "CFBundleTypeRole": "Viewer",
                                   "LSHandlerRank": "Alternate", "LSItemContentTypes": ["public.item", "public.folder"]}],
    }
    (app / "Contents/Info.plist").write_bytes(plistlib.dumps(plist))
    # The games inside are signed as they were made; the launcher's own program, then the whole
    run("codesign", "--force", "--sign", "-", str(app / "Contents/MacOS/Launcher"))
    run("codesign", "--force", "--sign", "-", str(app))
    run("codesign", "--verify", "--deep", "--strict", str(app))
    print(app)
    if release:
        archive = out / LAUNCHER["zip"]
        archive.unlink(missing_ok=True)
        run("ditto", "-c", "-k", "--keepParent", str(app), str(archive))
        print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB")


# --- the Qt launcher (launcher-qt/, docs/launcher.md) ---------------------------------------------------------------------

QT_APP = {"name": "OpenOutbreak", "id": "org.openoutbreak.launcher", "exe": "biohazard-launcher",
          "zip": f"OpenOutbreak-{VERSION}-macOS.zip"}
# The Qt plug-ins the launcher needs on macOS: the platform's, and the Mac look
QT_MAC_PLUGINS = ["platforms/libqcocoa.dylib", "styles/libqmacstyle.dylib"]
# Qt's licences (LGPL 3 and the GPL 3 it builds on): the LICENSES folder of Qt's source, the same for every platform's Qt
QT_LICENCES = Path(os.environ.get("QT_LICENSES", Path.home() / "Developer/qt6-mingw64/qtbase-src/LICENSES"))


# What the LGPL asks of an app that carries Qt: the player may put a Qt of their own in its place
QT_MAC_LGPL = """Qt in this app

The launcher (Contents/MacOS/biohazard-launcher) uses Qt 6.12.1's QtCore, QtGui and QtWidgets, under the GNU Lesser General
Public License version 3 (LGPL-3.0-only.txt here). Qt was built unchanged from Qt's own source,
qtbase-everywhere-src-6.12.1.tar.xz from https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/ , for arm64 and
x86_64 (docs/launcher.md in the game's source says how).

The launcher loads Qt dynamically from Contents/Frameworks (QtCore.framework, QtGui.framework, QtWidgets.framework) and its
plug-ins from Contents/PlugIns. To use a Qt of your own, a compatible Qt 6 build for the same processors:

  1. replace those frameworks and plug-ins with yours;
  2. sign the app again, as macOS requires after any change: codesign --force --deep --sign - "OpenOutbreak.app"

The launcher's own source is in the game's repository, launcher-qt/ (MIT licence), so you may also build it yourself against
any Qt 6.5 or later.
"""


def thin_copy(binary, archs, output):
    """A copy of a Mach-O with only archs' code (a universal launcher made into an arm64 app keeps only arm64)."""
    have = run("lipo", "-archs", str(binary)).split()
    missing = [a for a in archs if a not in have]
    if missing:
        sys.exit(f"{binary}: has no {', '.join(missing)} code (it has {', '.join(have)}): build it with a Qt for those "
                 "processors (docs/launcher.md)")
    if sorted(have) == sorted(archs):
        shutil.copy2(binary, output)
    else:
        run("lipo", str(binary), *[o for a in archs for o in ("-extract", a)], "-output", str(output))


def homebrew_licences(frameworks):
    """[(licence file, name in licenses/)] of the Homebrew libraries macdeployqt copied next to Qt (ICU, PCRE2, ...): each
    package's own LICENSE or COPYING files, found from the library's name in Homebrew's lib."""
    found = []
    for library in sorted(frameworks.glob("*.dylib")):
        source = Path("/opt/homebrew/lib") / library.name
        if not source.exists():
            continue
        package = source.resolve().parent.parent  # /opt/homebrew/Cellar/NAME/VERSION
        files = [p for p in package.iterdir() if p.is_file() and p.name.upper().startswith(("LICENSE", "LICENCE", "COPYING"))]
        found += [(f, f"{package.parent.name}/{f.name}") for f in files]
    return found


def launcher_qt(launcher_build):
    """The Qt the launcher was built with (its CMakeCache's Qt6_DIR, PREFIX/lib/cmake/Qt6): its frameworks and plug-ins go
    into the app, so they match what the launcher links. A universal app needs a universal Qt (docs/launcher.md)."""
    cache = Path(launcher_build) / "CMakeCache.txt"
    for line in cache.read_text().splitlines() if cache.exists() else []:
        if line.startswith("Qt6_DIR:"):
            return Path(line.split("=", 1)[1]).parent.parent.parent
    sys.exit(f"{cache}: no Qt6_DIR (configure the launcher: docs/launcher.md)")


def make_qt_launcher(out, release, arch, launcher_build, disc, wheels=None):
    """One app with the Qt launcher as its executable and both games beside it (each one whose build there is), Qt's
    frameworks and plug-ins (macdeployqt), the Python and the English patch builder; signed ad hoc and checked as the games'
    apps are. --release zips it after checking that its Python builds the same English patch as this folder's builder."""
    archs = ARCHS[arch]
    launcher = Path(launcher_build) / QT_APP["exe"]
    if not launcher.exists():
        sys.exit(f"{launcher}: not built (cmake -S launcher-qt -B {launcher_build} && cmake --build {launcher_build})")
    app = out / f"{QT_APP['name']}.app"
    if app.exists():
        shutil.rmtree(app)
    contents = app / "Contents"
    resources = contents / "Resources"
    resources.mkdir(parents=True)
    games = [g for g in GAMES if all((BUILDS[a] / GAMES[g]["exe"]).exists() for a in archs)]
    if not games:
        sys.exit(f"neither game is built for {arch} ({', '.join(str(BUILDS[a]) for a in archs)})")
    libraries, programs = {}, []
    for game in games:
        builds = [build_binary(game, a) for a in archs]
        libraries.update(add_program(app, GAMES[game]["exe"], builds, archs))
        programs += builds
    program = contents / "MacOS" / QT_APP["exe"]
    thin_copy(launcher, archs, program)
    plist = {
        "CFBundleDevelopmentRegion": "en",
        "CFBundleExecutable": QT_APP["exe"],
        "CFBundleIconFile": "AppIcon",
        "CFBundleIdentifier": QT_APP["id"],
        "CFBundleInfoDictionaryVersion": "6.0",
        "CFBundleName": "OpenOutbreak",
        "CFBundleDisplayName": QT_APP["name"],
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": VERSION,
        "CFBundleVersion": VERSION,
        "LSApplicationCategoryType": "public.app-category.action-games",
        "LSMinimumSystemVersion": max((minimum_macos(b) for b in programs), key=lambda v: tuple(map(int, v.split(".")))),
        "NSHighResolutionCapable": True,
        "GCSupportsControllerUserInteraction": True,
    }
    (contents / "Info.plist").write_bytes(plistlib.dumps(plist))
    # Qt's frameworks and the libraries they load (Homebrew's ICU, PCRE2, ...), with qt.conf; of the plug-ins only the two
    # the launcher uses (macdeployqt would add every one Homebrew has: Qt Quick's virtual keyboard, PDF...)
    qt = launcher_qt(launcher_build)
    qt_plugins = Path(run(str(qt / "bin/qtpaths"), "--query", "QT_INSTALL_PLUGINS").strip())
    plugins = []
    for plugin in QT_MAC_PLUGINS:
        plugins.append(contents / "PlugIns" / plugin)
        plugins[-1].parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(qt_plugins / plugin, plugins[-1])
    run(str(qt / "bin/macdeployqt"), str(app), "-no-plugins", *[f"-executable={p}" for p in plugins])
    # Qt's plug-ins from the app only (without it, Qt also looks in Homebrew's folder, where they load Homebrew's Qt)
    (resources / "qt.conf").write_text("[Paths]\nPlugins = PlugIns\n")
    # The build's and Homebrew's own rpaths left in the launcher and the libraries copied: nothing may be looked for there
    for binary in [program, *(contents / "Frameworks").rglob("*")]:
        if binary.is_file() and not binary.is_symlink() and app_python.is_macho(binary):
            for rpath in app_python.rpaths(binary):
                if not rpath.startswith("@"):
                    run("install_name_tool", "-delete_rpath", rpath, str(binary))
    python_licences = app_python.copy(resources / "python", archs, wheels)
    builder = resources / "english-patch"
    files = {}
    for game in games:
        files.update(builder_files(game))
    copy_builder(builder, files)
    run(str(resources / "python/bin/python3"), "-m", "compileall", "-q", "--invalidation-mode", "unchecked-hash",
        str(builder), env=app_python.environment(resources / "python"))
    licences(resources, [files_[0] for files_ in libraries.values()], python_licences)
    # Qt's licences, those of the libraries built into it included (FreeType, HarfBuzz, libpng, PCRE2, zlib...)
    extra = [(p, f"qt/{p.name}") for p in sorted(QT_LICENCES.glob("*.txt"))]
    for source, name in extra + homebrew_licences(contents / "Frameworks"):
        if not source.exists():
            sys.exit(f"{source}: missing licence (QT_LICENSES names Qt's LICENSES folder)")
        (resources / "licenses" / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, resources / "licenses" / name)
    if not extra:
        # Qt's source folder is gone (the licence texts come from it): a test app is made without them, a release is not
        if release:
            sys.exit(f"{QT_LICENCES}: not there (QT_LICENSES names Qt's LICENSES folder): a release needs Qt's licences")
        print(f"note: {QT_LICENCES} is not there: this app carries no Qt licence texts, so it is not to be shared")
    (resources / "licenses/qt").mkdir(parents=True, exist_ok=True)
    (resources / "licenses/qt/REPLACING-QT.txt").write_text(QT_MAC_LGPL)
    with open(resources / "licenses/README.txt", "a") as readme:
        readme.write("  qt/      Qt 6 (LGPL 3, which builds on the GPL 3), with the licences of what it has built in: the\n"
                     "           launcher's windows. How to use your own Qt in its place: qt/REPLACING-QT.txt\n")
    make_icon.write_icns(make_icon.draw_plain("launcher", runtime_dir() / "runtime/fonts/Fredoka-Bold.ttf", "FILE 1+2"),
                         resources / "AppIcon.icns")
    sign_and_check(app)
    print(app)
    if release:
        if "file1" not in games:
            sys.exit("qt-launcher --release: the check needs File 1's build and disc")
        check_qt_launcher(app, "file1", disc)
        archive = out / QT_APP["zip"]
        archive.unlink(missing_ok=True)
        # (recomplauncher.json, for RecompLauncher, beside the app: in it, it would be under the signature)
        with tempfile.TemporaryDirectory(prefix="bh-qt-release-zip-") as tmp:
            run("ditto", str(app), str(Path(tmp) / app.name))
            shutil.copy2(ROOT / "recomplauncher.json", tmp)
            run("ditto", "-c", "-k", tmp, str(archive))
        print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB (the app {app_python.size(app) / 1e6:.0f} MB)")


def check_qt_launcher(app, game, disc):
    """The app's own Python, with only the system's PATH, must build the same English patch from its builder as this
    folder's builder does (the launcher runs it so: launcher-qt/src/starter.cpp), and leave the signature good."""
    resources = app / "Contents/Resources"
    with tempfile.TemporaryDirectory(prefix="bh-qt-release-check-") as tmp:
        settings = Path(tmp) / "settings"
        run(str(app / "Contents/MacOS" / GAMES[game]["exe"]), "--disc", str(disc), "--disc-check", "--headless",
            "--settings", str(settings))
        env = {**app_python.environment(resources / "python"), "HOME": tmp, f"{game.upper()}_DISC": str(disc),
               "BH_SETTINGS": str(settings), "PS2_RUNTIME_DIR": str(resources / "english-patch/ps2-native-runtime")}
        theirs, here = Path(tmp) / "app.patch", Path(tmp) / "here.patch"
        subprocess.run([str(resources / "python/bin/python3"), str(resources / "english-patch/tools/bh_build_patch.py"),
                        game, str(theirs)], check=True, stdout=subprocess.DEVNULL, env=env)
        subprocess.run([sys.executable, str(ROOT / "tools/bh_build_patch.py"), game, str(here)], check=True,
                       stdout=subprocess.DEVNULL,
                       env={**os.environ, f"{game.upper()}_DISC": str(disc), "BH_SETTINGS": str(settings)})
        if here.read_bytes() != theirs.read_bytes():
            sys.exit(f"{app.name}: its English patch differs from this folder's builder's")
        run("codesign", "--verify", "--deep", "--strict", str(app))
    print(f"{app.name}: its Python makes the same English patch as this folder's builder, byte for byte")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("game", choices=["file1", "file2", "both", "launcher", "qt-launcher"])
    p.add_argument("--release", action="store_true", help="the apps to share, zipped (see the top of this file)")
    p.add_argument("--out")
    p.add_argument("--disc", help="the disc image (default local.json's); --release only checks the app with it")
    p.add_argument("--arch", choices=list(ARCHS), default="arm64", help="the processors the app runs on (arm64)")
    p.add_argument("--python-wheels", help="--release: Pillow and NumPy wheels for the processors this Mac lacks")
    p.add_argument("--launcher-build", default=str(ROOT / "build-launcher"),
                   help="qt-launcher: the launcher's build folder (build-launcher)")
    a = p.parse_args()
    out = Path(a.out or (RELEASE_OUT if a.release else Path.home() / "Desktop"))
    out.mkdir(parents=True, exist_ok=True)
    if a.game == "launcher":
        make_launcher(out, out, a.release, a.arch)
        return
    local = json.loads((ROOT / "local.json").read_text()) if (ROOT / "local.json").exists() else {}
    if a.game == "qt-launcher":
        disc = Path(a.disc or local.get("file1") or os.environ.get("FILE1_DISC", ""))
        if a.release and not disc.is_file():
            sys.exit("qt-launcher --release: no File 1 disc image to check it with (--disc, local.json or $FILE1_DISC)")
        make_qt_launcher(out, a.release, a.arch, a.launcher_build, disc, a.python_wheels)
        return
    for game in ("file1", "file2") if a.game == "both" else (a.game,):
        disc = Path(a.disc or local.get(game) or os.environ.get(f"{game.upper()}_DISC", ""))
        if not disc.is_file():
            sys.exit(f"{game}: no disc image (--disc, local.json or ${game.upper()}_DISC)")
        if a.release:
            make_release(game, out, disc, a.arch, a.python_wheels)
        else:
            make(game, out, disc, a.arch)


if __name__ == "__main__":
    main()
