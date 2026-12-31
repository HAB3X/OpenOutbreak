"""What the launcher is built with for each system a player has: Qt and SDL, made here from their own source.

    python3 -I tools/launcher_kits.py [SYSTEM ...]      mac windows-x86_64 linux-x86_64 linux-arm64; default all. What is there stays

Homebrew's Qt runs on this Mac's processor and its newest system only, so a download needs one of its own. Linux's is built
in the Linux machine (linux_vm.py), against the libraries of Ubuntu 22.04, because a program starts only where glibc is at least as new as the one it
was built with. The kits are in ~/Developer/openoutbreak-kits, Linux's in a folder of that name in the machine; none of it goes into the repository.
A system takes half an hour to an hour. It downloads nothing to the Mac: put Qt's three source files into openoutbreak-kits/sources first.
"""
import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import linux_vm  # noqa: E402

KITS = Path(os.environ.get("OPENOUTBREAK_KITS", Path.home() / "Developer/openoutbreak-kits"))
SOURCES = KITS / "sources"
MACHINE_FOLDER = "openoutbreak-kits"                # the same in the home folder of the Linux machine
HOMEBREW = Path("/opt/homebrew")                    # its Qt, of the same version, has the tools that run during a build
QT_VERSION = "6.12.1"
QT_PARTS = {                                        # in the order they need each other, with the sums Homebrew publishes for the same files
    "qtbase": "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53",
    "qtshadertools": "f8c5b9c91eca0927198918c537d1b4d515f96dc9a3b178a88a1ff1d2f85c7877",
    "qtdeclarative": "91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc",
}
SDL_SOURCE = Path(os.environ.get("SDL_SOURCE", Path.home() / "Developer/sdl3-src"))      # release 3.4.16
OLDEST_MAC = "13.0"
JOBS = os.environ.get("KITS_JOBS", "3")             # low: others work on this Mac too
LINUX = {"linux-x86_64": ("amd64", "x86_64-linux-gnu", "http://archive.ubuntu.com/ubuntu"),
         "linux-arm64": ("arm64", "aarch64-linux-gnu", "http://ports.ubuntu.com/ubuntu-ports")}
MACHINE = "linux-arm64"                             # what the Linux machine is itself; its Qt then has the tools for the other one
SYSTEMS = ("windows-x86_64", "mac", MACHINE, "linux-x86_64")

# The launcher uses none of these. Qt's own copies of small libraries are built in, so that nothing of Homebrew's is needed.
WITHOUT = ["sql", "network", "printsupport", "concurrent", "openssl", "zstd", "icu", "glib", "widgets", "system_zlib", "system_png", "system_jpeg", "system_harfbuzz",
           "system_pcre2", "system_doubleconversion", "system_textmarkdownreader"]
WITHOUT_QUICK = ["qml_jit", "qml_debug", "qml_preview", "qml_profiler", "qml_labs", "qml_xmllistmodel", "quick_designer", "quick_dialogs", "quick_particles", "quick_vectorimage",
                 *(f"quickcontrols2_{style}" for style in ("fusion", "imagine", "material", "universal", "fluentwinui3", "stylekit", "macos", "windows"))]
PACKAGES = """libc6-dev libstdc++-12-dev linux-libc-dev libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev
    libxkbcommon-dev libxkbcommon-x11-dev libxcb1-dev libxcb-cursor-dev libxcb-glx0-dev libxcb-icccm4-dev libxcb-image0-dev libxcb-keysyms1-dev libxcb-randr0-dev
    libxcb-render0-dev libxcb-render-util0-dev libxcb-shape0-dev libxcb-shm0-dev libxcb-sync-dev libxcb-util-dev libxcb-xfixes0-dev libxcb-xinerama0-dev libxcb-xkb-dev
    libxcb-xinput-dev libwayland-dev wayland-protocols libdecor-0-dev libegl-dev libgl-dev libgles-dev libopengl-dev libdrm-dev libgbm-dev libfontconfig-dev
    libfreetype-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev libusb-1.0-0-dev libatspi2.0-dev""".split()


def place(system):
    """The folder of a system's kit. Linux's is in the machine."""
    return KITS / system if system not in LINUX else Path(linux_vm.vm(["sh", "-c", "echo $HOME"]).strip()) / MACHINE_FOLDER / system


def run(command, log=None, **more):
    """A command that must work. A long one writes to a log, whose end is shown when it does not."""
    with open(log or os.devnull, "a") as out:
        status = subprocess.run([str(c) for c in command], stdout=out if log else None, stderr=subprocess.STDOUT if log else None, **more).returncode
    if status:
        tail = "\n".join(log.read_text(errors="replace").splitlines()[-25:]) if log else ""
        sys.exit(f"launcher_kits: {command[0]} failed ({status}): {' '.join(str(c) for c in command[1:6])}\n{tail}")


def qt_source(part):
    folder = SOURCES / part
    if folder.is_dir():
        return folder
    name = f"{part}-everywhere-src-{QT_VERSION}"
    packed = SOURCES / f"{name}.tar.xz"
    if not packed.exists():                         # it downloads nothing by itself
        sys.exit(f"launcher_kits: put {packed.name} into {SOURCES}. It is at https://download.qt.io/official_releases/qt/"
                 f"{QT_VERSION.rsplit('.', 1)[0]}/{QT_VERSION}/submodules/")
    if hashlib.sha256(packed.read_bytes()).hexdigest() != QT_PARTS[part]:
        sys.exit(f"launcher_kits: {packed} is not the file it should be")
    run(["tar", "xf", packed, "-C", SOURCES])
    (SOURCES / name).rename(folder)
    return folder


def sysroot(system, name="sysroot"):
    """Ubuntu 22.04's headers and libraries, unpacked from its packages, in the Linux machine's own home folder. apt works in a folder of its own, so what is
    installed in the machine does not change."""
    processor, _, mirror = LINUX[system]
    script = f"""set -e
        folder=$HOME/{MACHINE_FOLDER}/{system}/{name}; echo "$folder"; [ -d "$folder" ] && exit
        rm -rf "$folder.part"; mkdir -p "$folder.part"
        apt=$(mktemp -d); trap 'rm -rf "$apt"' EXIT; cd "$apt"
        mkdir -p etc/apt/apt.conf.d etc/apt/preferences.d etc/apt/trusted.gpg.d var/lib/apt/lists/partial var/cache/apt/archives/partial var/lib/dpkg; touch var/lib/dpkg/status
        for suite in jammy jammy-updates; do echo "deb [signed-by=/usr/share/keyrings/ubuntu-archive-keyring.gpg] {mirror} $suite main universe"; done > etc/apt/sources.list
        own="-o Dir=$apt -o Dir::State::status=$apt/var/lib/dpkg/status -o APT::Architecture={processor} -o APT::Architectures={processor} -o APT::Install-Recommends=false"
        apt-get $own -qq update >&2; apt-get $own -qq -y --download-only install {' '.join(PACKAGES)} >&2
        for package in var/cache/apt/archives/*.deb; do
            dpkg-deb --fsys-tarfile "$package" > one.tar
            tar -tf one.tar > names; for part in usr/include usr/lib lib lib64 usr/share/pkgconfig usr/share/wayland usr/share/wayland-protocols usr/share/doc; do
                if grep -q "^./$part/." names; then tar -xf one.tar -C "$folder.part" --no-same-permissions "./$part"; fi; done
        done
        find "$folder.part/usr/share/doc" -type f ! -name copyright -delete
        cd "$folder.part"; find . -type l -lname '/*' | while read -r link; do ln -sfn "$(realpath -m --relative-to="$(dirname "$link")" ".$(readlink "$link")")" "$link"; done
        mv "$folder.part" "$folder"
    """
    done = subprocess.run([*linux_vm.SHELL, "bash", "-c", script], capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"launcher_kits: {system}'s libraries could not be fetched:\n{done.stderr[-2000:]}")
    return Path(done.stdout.split()[0])


def toolchain(system):
    """A file that tells CMake how to build for the system. None for the Mac, where it knows."""
    if system == "mac":
        return None
    folder = place(system)
    find = "\n".join(f"set(CMAKE_FIND_ROOT_PATH_MODE_{what} {how})" for what, how in (("PROGRAM", "NEVER"), ("LIBRARY", "ONLY"), ("INCLUDE", "ONLY"), ("PACKAGE", "ONLY")))
    if system.startswith("windows"):
        tools = "x86_64-w64-mingw32-"
        file = folder / "toolchain.cmake"
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(f"""set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER {tools}gcc)
set(CMAKE_CXX_COMPILER {tools}g++)
set(CMAKE_RC_COMPILER {tools}windres)
list(APPEND CMAKE_FIND_ROOT_PATH {HOMEBREW}/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32 {folder})
{find}
""")
        return file
    triple, root = LINUX[system][1], sysroot(system)
    # The machine's own processor is arm64. Named as the system it would count as another machine, whose programs cannot run while Qt is built
    other = "" if system == MACHINE else f"set(CMAKE_SYSTEM_NAME Linux)\nset(CMAKE_SYSTEM_PROCESSOR {triple.split('-')[0]})\n"
    text = f"""{other}set(CMAKE_SYSROOT {root})
set(CMAKE_LIBRARY_ARCHITECTURE {triple})
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET {triple})
set(CMAKE_CXX_COMPILER_TARGET {triple})
foreach(kind EXE SHARED MODULE)
    set(CMAKE_${{kind}}_LINKER_FLAGS_INIT "-fuse-ld=lld")
endforeach()
set(ENV{{PKG_CONFIG_SYSROOT_DIR}} {root})
set(ENV{{PKG_CONFIG_LIBDIR}} {root}/usr/lib/{triple}/pkgconfig:{root}/usr/share/pkgconfig)
list(APPEND CMAKE_FIND_ROOT_PATH {root} {folder})
{find}
"""
    subprocess.run([*linux_vm.SHELL, "tee", folder / "toolchain.cmake"], input=text, text=True, stdout=subprocess.DEVNULL, check=True)
    return folder / "toolchain.cmake"


def configured(system):
    """What every CMake project is told."""
    file = toolchain(system)
    if file:
        return [f"-DCMAKE_TOOLCHAIN_FILE={file}", "-DCMAKE_BUILD_TYPE=Release"]
    return ["-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64", f"-DCMAKE_OSX_DEPLOYMENT_TARGET={OLDEST_MAC}", "-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local",
            "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF", "-DCMAKE_BUILD_TYPE=Release"]


def make(system, name, source, to, options):
    """Builds and installs one project, unless that has been done."""
    done, log = KITS / system / f"{name}.done", KITS / system / f"{name}.log"
    if done.exists():
        return
    done.parent.mkdir(parents=True, exist_ok=True)
    log.unlink(missing_ok=True)
    print(f"{system}: {name}", flush=True)
    folder, there = place(system) / f"build-{name}", linux_vm.SHELL if system in LINUX else []
    run([*there, "cmake", "-S", source, "-B", folder, "-G", "Ninja", f"-DCMAKE_INSTALL_PREFIX={to}", *configured(system), *options], log)
    run([*there, "nice", "cmake", "--build", folder, "--parallel", JOBS], log)
    run([*there, "cmake", "--install", folder], log)
    run([*there, "rm", "-rf", folder])
    done.touch()


def make_kit(system):
    kit, linux = place(system), system in LINUX
    qt, off = kit / "qt", [f"-DFEATURE_{name}=OFF" for name in WITHOUT]
    # On Linux letters come from the system's own font libraries; dbus, for screen readers, is looked for when the program starts
    base = [*off, "-DFEATURE_system_freetype=ON", "-DFEATURE_fontconfig=ON", "-DFEATURE_xcb=ON", "-DFEATURE_dbus=ON", "-DFEATURE_dbus_linked=OFF"] if linux \
        else [*off, "-DFEATURE_system_freetype=OFF", "-DFEATURE_dbus=OFF"]
    common = ["-DBUILD_SHARED_LIBS=ON", "-DQT_BUILD_EXAMPLES=OFF", "-DQT_BUILD_TESTS=OFF"]
    if system == "windows-x86_64":
        common += [f"-DQT_HOST_PATH={HOMEBREW}", f"-DQT_HOST_PATH_CMAKE_DIR={HOMEBREW}/lib/cmake"]
    elif linux and system != MACHINE:
        common.append(f"-DQT_HOST_PATH={place(MACHINE) / 'qt'}")
    for part in QT_PARTS:
        make(system, part, qt_source(part), qt, [*common, *(base if part == "qtbase" else [f"-DCMAKE_PREFIX_PATH={qt}"]),
                                                *([f"-DFEATURE_{name}=OFF" for name in WITHOUT_QUICK] if part == "qtdeclarative" else [])])
    make(system, "sdl", SDL_SOURCE, kit / "sdl", ["-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF", "-DSDL_STATIC=OFF", "-DSDL_TEST_LIBRARY=OFF", "-DSDL_X11_XTEST=OFF"])


if __name__ == "__main__":
    wanted = sys.argv[1:] or SYSTEMS
    if unknown := [name for name in wanted if name not in SYSTEMS]:
        sys.exit(f"{__doc__}\nunknown: {' '.join(unknown)}")
    for name in wanted:
        make_kit(name)
        print(f"{name}: {place(name)}", flush=True)
