"""The two games the port plays, and everything about each that the tools must know. The place for a difference between them is here.

Every tool works on File 1 unless `--game 2` stands somewhere in its command.
"""
import sys
from dataclasses import dataclass, field


@dataclass(frozen=True)
class Game:
    number: int
    boot_file: str               # its first program on the disc, whose name the decompilation uses for the game as well
    disc: str                    # the folder of the unpacked disc, from the player's home folder
    old_port_settings: str       # the old port's settings for translating the original
    program: str                 # what the port's own program is called
    drivers: str                 # the file on the disc with the programs for the PS2's second processor
    letters: str                 # the file with its letters, among the pictures of its menus
    scenarios: tuple             # the numbers of its archives of rooms: r001.afs
    memory: tuple                # what of its memory is compared with the original's: its programs' data and what malloc gives. The code between is the
                                 # same bytes in both
    files: dict = field(hash=False)          # the game's other programs: {name: (file on the disc, address)}
    main_names: tuple = ()       # the decompilation's lists of names that are for the boot file
    other_names: tuple = ()      # and those for each other program, where {} is its name
    # Whether the decompilation also builds, for this game, files with functions the game does not use or has in a file of its own. File 1's
    # own link found none that harm; File 2's lists of them have hundreds.
    leaves_out: bool = False
    tests: str = ""              # the folder of its scripts and kept answers, inside those of File 1
    without: tuple = ()          # files of port/ that are not for this game
    without_natives: tuple = ()  # and files of our own side whose functions stand in for the game's
    programs: tuple = ("main", "submain", "demo", "game", "single")      # those the port is made of
    only_ours: tuple = ()        # programs of which only our own C in port/ is there
    same_place: tuple = ()       # two of which only one is loaded at a time; they may have names of functions in common

    @property
    def suffix(self):
        """How the decompilation marks a file that only this game has: zombie_f1.c."""
        return f"f{self.number}"

    @property
    def version(self):
        """The word that settles the C of a file of both games."""
        return f"VERSION_F{self.number}"


GAMES = {
    1: Game(1, "SLPM_654.28", "Developer/outbreak-decomp/repos/wt-zmf8/orig/SLPM_654.28", "config/file1.toml", "outbreak", "IOP/MODULES/DRIVE.DAT", "s20le04.bin", (1, 2, 28, 35, 41),
            ((0x1D9B00, 0x334600), (0x34F3C0, 0x53B500), (0x557BC0, 0x5A4480), (0x8B9180, 0x1FCB000)),
            {"submain": ("PROG/SUBMAIN.BIN", 0x340000), "demo": ("PROG/DEMO.BIN", 0x540000), "game": ("PROG/GAME.BIN", 0x540000),
             "netwk": ("PROG/NETWK.BIN", 0x540000), "netdnas": ("PROG/NETDNAS.BIN", 0x6C0000), "nethttp": ("PROG/NETHTTP.BIN", 0x6C0000),
             "single": ("PROG/SINGLE.BIN", 0x820000), "netaq": ("PROG/NETAQ.BIN", 0x820000)},
            ("symbol_addrs.txt", "main-overlay-refs.symbol_addrs.txt"), ("{}.symbol_addrs.txt",),
            # single is loaded offline and netaq in a match. Of the old lobby, netwk, only our own network screens are there: port/online/
            programs=("main", "submain", "demo", "game", "single", "netaq"), only_ours=("netwk",), same_place=("single", "netaq")),
    2: Game(2, "SLPM_656.92", "Developer/outbreak-decomp/repos/Outbreak-decomp/orig/SLPM_656.92", "config/file2.toml", "outbreak2", "MODULES/DRIVE.DAT", "d20le04.bin",
            (6, 10, 15, 20, 21, 22, 23, 26, 27, 29, 30, 40),
            ((0x1DDB80, 0x341D00), (0x3531C0, 0x542E00), (0x564440, 0x5ACB00), (0x86BE00, 0x1FCB000)),
            {"submain": ("BIN/0.DAT", 0x343000), "demo": ("BIN/1.DAT", 0x543000), "game": ("BIN/2.DAT", 0x543000),
             "netwk": ("BIN/3.DAT", 0x543000), "netdnas": ("BIN/4.DAT", 0x6AF000), "nethttp": ("BIN/5.DAT", 0x6AF000),
             "insdnas": ("BIN/6.DAT", 0x6AF000), "single": ("BIN/8.DAT", 0x7D2000), "netaq": ("BIN/9.DAT", 0x7D2000)},
            ("symbol_addrs.txt", "shared.symbol_addrs.txt", "main-overlay-refs.symbol_addrs.txt"),
            ("{}.symbol_addrs.txt", "{}.shared.symbol_addrs.txt"), leaves_out=True,
            tests="file2",
programs=("main", "submain", "demo", "game", "single", "netaq"), only_ours=("netwk",), same_place=("single", "netaq")),
}


def chosen():
    """The game that `--game N` in the command names. The two words are taken out, so no tool has to know them."""
    if "--game" not in sys.argv:
        return GAMES[1]
    at = sys.argv.index("--game")
    number = "".join(sys.argv[at + 1:at + 2])
    if number not in ("1", "2"):
        sys.exit("--game takes 1 or 2")
    del sys.argv[at:at + 2]
    return GAMES[int(number)]
