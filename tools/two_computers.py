#!/usr/bin/env python3
"""A match between two computers with an address each: this Mac and the Linux machine that tests run in (linux_vm.py). With both systems built first:

    python3 -I tools/two_computers.py [--game 2] mac      this Mac hosts, Linux joins by its address
    python3 -I tools/two_computers.py [--game 2] linux    the other way round

They go through the pages as players do, play for four minutes, and then the guest quits. On the Mac nothing is opened to the home's network: the machine's own network
leads to 127.0.0.1 here, and from there back into the machine. What both say, and the Mac's pictures, go to build/match/computers/."""
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import linux_vm  # noqa: E402
import pictures  # noqa: E402
from gamecode import DISC, FOR_BOTH, GAME  # noqa: E402
from two_players import FOLDER, TITLE, typed  # noqa: E402

MAC_FROM_LINUX = "192.168.5.2"           # in Lima's own network, which only this Mac and the machine are in
PLAY = 4 * 60 * 30                       # steps
LONGEST = 900                            # seconds
TO_NETWORK = "until main menu\nwait 20\nkey tap Down\nwait 5\nkey tap Enter\nuntil network\nwait 10\n"
# Both walk about: a second one way, a second another, and each looks at the other's world every half minute
WALK = "".join(f"key down {way}\nwait 30\nkey up {way}\nwait 30\n" for way in "WASD")
QUIT = "key tap Escape\nuntil pause\nwait 10\nkey tap Up\nwait 3\nkey tap Enter\nuntil pause question\nwait 5\nkey tap Left\nwait 3\nkey tap Enter\nuntil results\nwait 60\n"


def play_keys(takes_pictures, leaves):
    rounds, text = PLAY // 240, "until scene\nwait 90\nkey tap Enter\nuntil play\nwait 30\n"
    for i in range(rounds):
        text += WALK + (f"picture play{i // 4:02}\n" if takes_pictures and i % 4 == 0 else "")
    return text + (QUIT if leaves else "wait 900\n" + ("picture alone\n" if takes_pictures else ""))


def host_keys(takes_pictures):
    return (TITLE[GAME.number] + TO_NETWORK + "key tap Down\nwait 3\nkey tap Enter\nuntil host\nwait 10\nkey tap Up\nwait 3\nkey tap Enter\nuntil room\nwait 3000\n"
            "until room ready\nwait 60\n" + ("picture ready\n" if takes_pictures else "") + "key tap Enter\n" + play_keys(takes_pictures, False))


def guest_keys(takes_pictures, address):
    return (TITLE[GAME.number] + TO_NETWORK + "key tap Enter\nuntil join\nwait 10\nkey tap R\nuntil join line\nwait 5\n" + typed(address) + "until room\nwait 60\nkey tap Enter\n"
            "wait 60\n" + ("picture room\n" if takes_pictures else "") + play_keys(takes_pictures, True))


def command(on_linux, folder, name, extra):
    program = linux_vm.folder() / f"{GAME.program}-linux-arm64" if on_linux else FOR_BOTH / "port/mac-arm64" / GAME.program
    start = [*linux_vm.SHELL, "env", f"LD_LIBRARY_PATH={linux_vm.folder().parent}/sdl3/lib", "SDL_VIDEODRIVER=offscreen"] if on_linux else []
    look = [] if on_linux else ["--pictures", folder]
    return [str(c) for c in [*start, program, "--disc", (DISC / "disc.iso").resolve(), "--fast", "--fixed-clock", "--steps", 60000, "--setting", "look", "original", "--setting",
                             "player_name", name, "--setting", "skip_intro", "off" if GAME.number == 1 else "on", "--events", folder / "keys.txt", *look, *extra]]


def play(host_is_linux, more=()):
    """Answers [(who, exit status, what it said)], the host first."""
    running = []
    try:
        for is_host in (True, False):
            on_linux = host_is_linux == is_host
            folder = FOLDER / "computers" / ("host" if is_host else "guest")
            shutil.rmtree(folder, ignore_errors=True)
            folder.mkdir(parents=True)
            address = "127.0.0.1" if host_is_linux else MAC_FROM_LINUX
            (folder / "keys.txt").write_text(host_keys(not on_linux) if is_host else guest_keys(not on_linux, address))
            log = open(folder / "log.txt", "w")
            running.append((folder, subprocess.Popen(command(on_linux, folder, "Marlowe" if is_host else "Reyes", (["--reach-others"] if on_linux else []) + list(more)), stdout=log,
                                                     stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)))
            if is_host:
                wait_for(folder / "log.txt", "on the screen: room")
        end = time.monotonic() + LONGEST
        while any(program.poll() is None for _, program in running) and time.monotonic() < end:
            time.sleep(0.5)
    finally:
        for _, program in running:
            if program.poll() is None:
                program.terminate()
                program.wait()
    for folder, _ in running:
        for file in sorted(folder.glob("*.ppm")):
            pictures.write_png(file.with_suffix(".png"), *pictures.read_ppm(file))
            file.unlink()
    return [(folder.name, program.returncode, (folder / "log.txt").read_text(errors="replace")) for folder, program in running]


def wait_for(log, line):
    for _ in range(600):
        if line in log.read_text(errors="replace"):
            time.sleep(4)                    # the way into the machine opens a moment after the program listens there
            return
        time.sleep(0.2)
    sys.exit(f"two_computers: the host never said: {line}\n{log.read_text(errors='replace')[-600:]}")


def main():
    if sys.argv[1:] not in (["mac"], ["linux"]):
        sys.exit(__doc__)
    good = True
    for who, status, said in play(sys.argv[1] == "linux"):
        whole = status == 0 and "THE SCRIPT DID NOT COME" not in said
        came = "> until play\n" in said and said.split("> until play\n")[1].count("> key down") > 0
        refused = [line for line in said.splitlines() if "refused here" in line]
        good &= came and whole
        print(f"  {who}: {'played' if came else 'DID NOT COME INTO PLAY'}, {'to the end of his list' if whole else 'NOT TO THE END OF HIS LIST'}; exit status {status}; {refused}")
    sys.exit(not good)


if __name__ == "__main__":
    main()
