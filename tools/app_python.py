"""The Python inside a release app, which builds the English patch on the player's Mac from their own disc
(docs/adr/0001-english-patch-in-the-app.md says why): a trimmed copy of this Mac's python.org Python 3.13 framework with
Pillow and NumPy, made relocatable. Used by make_app.py --release.

    copy(dest, archs=("arm64",), wheels=None) -> [(licence file, its name in the app's licences)]
    python3 tools/app_python.py DEST      (to try it on its own)

wheels: a folder of Pillow and NumPy wheels for the processors this Mac's install lacks (for an Intel or universal app on
Apple silicon: pip download --only-binary=:all: --platform macosx_10_13_x86_64 --python-version 3.13 pillow==X numpy==Y,
the installed versions). Their Mach-Os are joined with the installed ones file by file; a library only one processor's
build carries (NumPy's OpenBLAS on Intel, Pillow's zlib under another name) goes in as it is, loaded only by that
processor's code.

dest gets the layout of a Python prefix: bin/python3, lib/libpython3.13.dylib, lib/python3.13 (the standard library less
its tests, IDLE, Tk, curses and SSL, which the builder doesn't use), lib/python3.13/site-packages (Pillow and NumPy only, less
their tests). Every Mach-O keeps the code of the app's processors only (arm64; x86_64 or both for an Intel or universal
app, which needs Pillow and NumPy installed with x86_64 code: python.org's Python is universal2, but pip installs their
wheels for this Mac's processor alone), refers to the libraries beside it (never /Library/Frameworks), and is signed
ad hoc; the .py files are compiled (unchecked-hash .pyc) so the app never writes into itself. The launcher runs it with
PYTHONHOME=dest and a clean environment.
"""
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

SOURCE = Path("/Library/Frameworks/Python.framework/Versions/3.13")
VERSION = "3.13"
STDLIB = SOURCE / "lib" / f"python{VERSION}"
SITE = STDLIB / "site-packages"
PACKAGES = ("PIL", "numpy")
# The standard library's parts the builder never uses, and the extension modules that would need libraries outside the
# standard library's (Tcl/Tk, ncurses, OpenSSL: hashlib has its own md5 and sha modules without _hashlib)
LEFT_OUT = {"test", "idlelib", "tkinter", "turtledemo", "turtle.py", "ensurepip", "pydoc_data", "site-packages",
            f"config-{VERSION}-darwin", "__pycache__"}
LEFT_OUT_EXTENSIONS = ("_test", "_ctypes_test", "_xxtestfuzz", "xxlimited", "xxsubtype", "_tkinter", "_curses", "_ssl",
                       "_hashlib")
SYSTEM = ("/usr/lib/", "/System/")
LIBPYTHON = f"libpython{VERSION}.dylib"


def run(*command, **kwargs):
    return subprocess.run(command, check=True, capture_output=True, text=True, **kwargs).stdout


def is_macho(path):
    with open(path, "rb") as f:
        return f.read(4) in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca")


def _ignore(directory, names):
    left = {n for n in names if n in LEFT_OUT or n == "tests" or n.endswith(".pyc")}
    if Path(directory).name == "lib-dynload":
        left |= {n for n in names if n.startswith(LEFT_OUT_EXTENSIONS)}
    return left


def _dist_info(package):
    """The package's .dist-info folder (its licence, version and record), by the name pip installed it under."""
    wheel = {"PIL": "pillow", "numpy": "numpy"}[package]
    found = sorted(SITE.glob(f"{wheel}-*.dist-info"))
    if len(found) != 1:
        raise SystemExit(f"{SITE}: expected one {wheel} .dist-info, found {[f.name for f in found]}")
    return found[0]


def _version(dist_info):
    return dist_info.name.removesuffix(".dist-info").split("-", 1)[1]


def _join_wheels(site, wheels, archs):
    """Gives the copied packages' Mach-Os the processors they lack from wheels (see the top): same relative path, joined
    with lipo; a Mach-O only the wheel has is added as it is."""
    with tempfile.TemporaryDirectory() as unpacked:
        unpacked = Path(unpacked)
        for package in PACKAGES:
            name = {"PIL": "pillow", "numpy": "numpy"}[package]
            found = sorted(Path(wheels).glob(f"{name}-*.whl"))
            if len(found) != 1:
                raise SystemExit(f"{wheels}: expected one {name} wheel, found {[f.name for f in found]}")
            want = _version(_dist_info(package))
            if found[0].name.split("-")[1] != want:
                raise SystemExit(f"{found[0].name}: not the installed {name} {want}")
            with zipfile.ZipFile(found[0]) as z:
                z.extractall(unpacked)
        for other in sorted(p for p in unpacked.rglob("*") if p.is_file() and is_macho(p)):
            relative = other.relative_to(unpacked)
            if relative.parts[0] not in PACKAGES or "tests" in relative.parts:
                continue
            mine = site / relative
            if not mine.exists():
                mine.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(other, mine)
                continue
            have, adds = run("lipo", "-archs", str(mine)).split(), run("lipo", "-archs", str(other)).split()
            if set(adds) & set(have):
                raise SystemExit(f"{relative}: the wheel's {' '.join(adds)} code overlaps the installed {' '.join(have)}")
            if set(adds) & set(archs):
                # each processor's slice has its own build machine's rpaths: take them out before joining, because
                # install_name_tool works on every slice of a joined file at once and refuses an rpath one slice lacks
                _strip_rpaths(mine)
                _strip_rpaths(other)
                run("lipo", "-create", str(mine), str(other), "-output", str(mine))


def copy(dest, archs=("arm64",), wheels=None):
    if not (SOURCE / "Python").exists():
        raise SystemExit(f"{SOURCE}: no Python {VERSION} framework (python.org's installer puts it there)")
    for package in PACKAGES:
        if not (SITE / package).is_dir():
            raise SystemExit(f"{SITE / package}: not installed ({SOURCE}/bin/python3 -m pip install pillow numpy)")
    if dest.exists():
        shutil.rmtree(dest)
    for folder in ("bin", "lib"):
        (dest / folder).mkdir(parents=True)
    # The interpreter itself: the framework's bin/python3.13 is a stub that starts this one from inside the framework
    shutil.copy2(SOURCE / "Resources/Python.app/Contents/MacOS/Python", dest / "bin" / "python3")
    shutil.copy2(SOURCE / "Python", dest / "lib" / LIBPYTHON)
    shutil.copytree(STDLIB, dest / "lib" / f"python{VERSION}", ignore=_ignore)
    site = dest / "lib" / f"python{VERSION}" / "site-packages"
    for package in PACKAGES:
        shutil.copytree(SITE / package, site / package, ignore=_ignore)
        shutil.copytree(_dist_info(package), site / _dist_info(package).name)
    if wheels:
        _join_wheels(site, wheels, archs)

    machos = [p for p in dest.rglob("*") if p.is_file() and not p.is_symlink() and is_macho(p)]
    # a library only one processor's wheel carries is loaded only by that processor's code
    single = {p for p in machos if wheels and ".dylibs" in p.parts
              and len(run("lipo", "-archs", str(p)).split()) == 1} if wheels else set()
    lacking = [f"{path.relative_to(dest)}: {' '.join(have)}" for path in machos if path not in single
               for have in [run("lipo", "-archs", str(path)).split()] if not set(archs) <= set(have)]
    if lacking:
        raise SystemExit(f"the Python's Mach-Os lack code for {' and '.join(archs)} ({len(lacking)} of {len(machos)}; "
                         f"they have only what's listed):\n" + "\n".join(lacking[:10]))
    for path in single:  # one processor's own library, for a processor the app doesn't have
        if run("lipo", "-archs", str(path)).split()[0] not in archs:
            path.unlink()
    machos = [p for p in machos if p.exists()]
    for path in machos:
        if path in single:
            continue
        if sorted(run("lipo", "-archs", str(path)).split()) != sorted(archs):
            extract = [option for a in archs for option in ("-extract", a)]
            run("lipo", str(path), *(extract if len(archs) > 1 else ["-thin", archs[0]]), "-output", str(path))
    for path in machos:  # the rpaths of the machines they were built on (Pillow's libjpeg has its CI's)
        _strip_rpaths(path)
    framework = str(SOURCE / "Python")
    run("install_name_tool", "-id", f"@rpath/{LIBPYTHON}", str(dest / "lib" / LIBPYTHON))
    run("install_name_tool", "-change", framework, f"@rpath/{LIBPYTHON}", "-add_rpath", "@executable_path/../lib",
        str(dest / "bin" / "python3"))
    outside = []
    for path in machos:
        own = run("otool", "-D", str(path)).splitlines()[1:]
        for line in run("otool", "-L", str(path)).splitlines()[1:]:
            reference = line.strip().split(" (compatibility")[0]
            if reference not in own and not reference.startswith(SYSTEM + ("@rpath/", "@loader_path/")):
                outside.append(f"{path.relative_to(dest)}: {reference}")
    if outside:
        raise SystemExit("the app's Python still loads from outside it:\n" + "\n".join(outside))
    for path in machos:
        run("codesign", "--force", "--sign", "-", str(path))

    # Compiled once here: the app is signed, and Python must never write its caches into it
    python = dest / "bin" / "python3"
    run(str(python), "-m", "compileall", "-q", "-j", "0", "--invalidation-mode", "unchecked-hash",
        str(dest / "lib" / f"python{VERSION}"), env=environment(dest))
    version = run(str(python), "-c", "import sys, PIL, numpy; print(sys.version.split()[0], PIL.__version__, numpy.__version__)",
                  env=environment(dest)).split()
    print(f"Python {version[0]}, Pillow {version[1]}, NumPy {version[2]}: {size(dest) / 1e6:.0f} MB")
    return [(STDLIB / "LICENSE.txt", "python/LICENSE.txt"),
            (_dist_info("PIL") / "licenses" / "LICENSE", "pillow/LICENSE"),
            (_dist_info("numpy") / "LICENSE.txt", "numpy/LICENSE.txt")]


def _strip_rpaths(path):
    """Takes out a Mach-O's rpaths that name a folder on the machine it was built on (keeps the @-relative ones)."""
    for rpath in rpaths(path):
        if not rpath.startswith("@"):
            run("install_name_tool", "-delete_rpath", rpath, str(path))


def rpaths(binary):
    """A Mach-O's LC_RPATH paths."""
    lines = run("otool", "-l", str(binary)).splitlines()
    return [lines[i + 2].split()[1] for i, line in enumerate(lines) if line.strip() == "cmd LC_RPATH"]


def environment(home):
    """The whole environment the app's Python runs with: nothing of the user's (their PYTHONPATH, their site-packages)."""
    return {"PYTHONHOME": str(home), "PYTHONNOUSERSITE": "1", "PYTHONDONTWRITEBYTECODE": "1", "PATH": "/usr/bin:/bin",
            "LANG": "en_US.UTF-8"}


def size(folder):
    return sum(p.stat().st_size for p in folder.rglob("*") if p.is_file() and not p.is_symlink())


if __name__ == "__main__":
    copy(Path(sys.argv[1]))
