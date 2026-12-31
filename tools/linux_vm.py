"""The Linux virtual machine (Lima) that tests run in. It sees this folder. This Mac's clang makes the machine code, because the
machine's older one ignores a setting for tiny decimals in places; the machine reads its system headers in, links and runs.

The headers and libraries are those of Ubuntu 22.04 and not the machine's own, so that the programs also start on systems from that year on: a program
asks for the glibc it was linked with, or a newer one. They lie in the machine's home folder (tools/launcher_kits.py makes them)."""
import functools
import re
import shutil
import sys
import threading
from pathlib import Path

from gamecode import CLANG, FOR_BOTH, ROOT, SYSTEMS, run

NAME = "bh-linux"
NEWEST_GLIBC = (2, 35)
SHELL = ["limactl", "shell", "--workdir", str(ROOT), NAME]


def vm(command):
    return run([*SHELL, *command])


@functools.cache
def sysroot(system):
    return f"--sysroot={vm(['sh', '-c', 'echo $HOME']).strip()}/openoutbreak-kits/{system}/sysroot"


def lent(name, *folders):
    """A folder with copies of some of this Mac's folders of headers, where the machine sees them."""
    here = FOR_BOTH / "lent-headers" / name
    with one_lends:                                     # several files are compiled at once
        if name not in is_lent:
            for folder in folders:
                shutil.copytree(folder, here / Path(folder).name, copy_function=shutil.copyfile, dirs_exist_ok=True)     # the originals may only be read
            is_lent.add(name)
    return here


one_lends, is_lent = threading.Lock(), set()


def compile_c(system, source, out, options, include, others={}):
    """others: {name: folders} of headers from this Mac. This Mac's clang also reads only its own for the processor's special instructions."""
    whole = out.with_suffix(".i")
    target = [*SYSTEMS[system], "-std=gnu11", "-D_GNU_SOURCE"]
    of_clang = lent("clang", run([CLANG, "-print-resource-dir"]).strip() + "/include") / "include"
    more = [part for name, folders in others.items() for part in ("-idirafter", lent(name, *folders))]
    whole.write_text(vm(["clang", *target, sysroot(system), "-nobuiltininc", "-isystem", of_clang, *include, *more, "-E", source]))
    run([CLANG, *target, *options, "-c", whole, "-o", out])


def link(system, objects, program):
    """Links in the machine. Answers the command that runs the program there from this Mac. With -rdynamic a report of a fault has the functions' names."""
    # The list of objects goes in as a file: it is too long for a command line.
    listing = Path(objects[0]).parent / "objects.txt"
    listing.write_text("".join(f'"{o}"\n' for o in objects))
    vm(["clang", *SYSTEMS[system], sysroot(system), "-fuse-ld=lld", f"@{listing}", "-o", program, "-lm", "-rdynamic", "-Wl,-rpath,$ORIGIN/lib"])
    asked = {tuple(map(int, version.split("."))) for version in re.findall(r"GLIBC_(2\.\d+)", vm(["objdump", "-T", program]))}
    if max(asked) > NEWEST_GLIBC:
        sys.exit(f"port: {program} asks for glibc {'.'.join(map(str, max(asked)))}, more than {'.'.join(map(str, NEWEST_GLIBC))}")
    return [*SHELL, program]


def in_wine(program):
    """The command that runs a Windows program there. Its folders are drive Z:, so a path of this Mac is right for it as it stands. Under Rosetta a
    fault of the program cannot be caught: Wine then ends with "invalid gdt selector". qemu catches it."""
    return with_settings([*SHELL, "wine", program], WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")


VULKAN_CHECKER = {"VK_INSTANCE_LAYERS": "VK_LAYER_KHRONOS_validation", "VK_LAYER_VALIDATE_SYNC": "1"}


def can_check_vulkan(system):
    """The machine has Khronos's checker for its own processor only."""
    return system == "linux-arm64"


def with_settings(command, **settings):
    """The same command with environment variables set in the machine."""
    return [*command[:len(SHELL)], "env", *(f"{name}={value}" for name, value in settings.items()), *command[len(SHELL):]]

