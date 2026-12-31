#!/usr/bin/env python3
"""Two copies of the port, without windows, in one match on this Mac: python3 -I tools/two_players.py check

The first one hosts: it also keeps the middle of the match. Each plays a script of its own, tests/match/PLAYER.txt. Nothing but this computer is
reached. What each says goes to build/match/.
"""
import math
import os
import re
import socket
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import pictures  # noqa: E402
import stand_in_server  # noqa: E402
from gamecode import BUILD, DISC, FOR_BOTH, GAME, HOME, ROOT  # noqa: E402
from games import GAMES  # noqa: E402

FOLDER = Path(os.environ.get("MATCH_FOLDER", BUILD / "match"))
PROGRAM = FOR_BOTH / "port/mac-arm64" / GAME.program
CODES = ("10000001", "20000002")
OUTBREAK, FILE, NORMAL = 1, 1, 1
CHARACTERS = (0, 2)                     # Kevin and Jim
NAMES = ("Marlowe", "Reyes", "Ingrid", "Tobias")
LONGEST_BY_PAGES = 300
LONGEST = 900                           # seconds
NEAR = 60                               # how far apart the two may see somebody: the game slides others to their places over half a second
# What may differ, and how far. The two copies write a moment down up to a third of a second apart, and a zombie walks 240 a second in that time.
WALKING = 150
# An enemy of another room is kept hidden (action 5, step 17), wherever each copy last had it
ELSEWHERE = "1105"
# A zombie that finds its way around a wall (action 1, step 13) does so in each copy by itself, until the next report puts both at one place
AROUND_A_WALL = "0D01"
DOWNED = "04"                           # a zombie's action 4
# While a zombie holds somebody, only his own copy counts the health he loses; the others hear it when it is over. docs/ONLINE.md
HELD = "00060105", "00000105", "00010105", "00020105", "00030105"
# The scene in which the zombies break in hides this one, for those who are in the bar. Who comes in later gets it standing: docs/ONLINE.md
OPEN = {"enemy 49"}


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def wait_for(log, line):
    for _ in range(600):
        if line in log.read_text(errors="replace"):
            return
        time.sleep(0.1)
    sys.exit(f"two_players: the host never said: {line}")


def play(steps, scripts=None):
    """Runs both to the end of their scripts. Answers [(exit status, what it said, its folder)]."""
    where = f"127.0.0.1:{free_port()}"
    running = []
    try:
        for me, code in enumerate(CODES):
            folder = FOLDER / str(me)
            folder.mkdir(parents=True, exist_ok=True)
            for old in [*folder.glob("*.ppm"), *folder.glob("*.png"), *folder.glob("*.here")]:
                old.unlink()
            script = scripts[me] if scripts else ROOT / f"tests/match/{me}.txt"
            command = [PROGRAM, "--disc", (DISC / "disc.iso").resolve(), "--no-window", "--fast", "--fixed-clock", "--original", "--steps", steps, "--card", folder / "card",
                       "--script", script, "--pictures", folder, "--match",
                       f"{where},{code},{me},{len(CODES)},{OUTBREAK},{FILE},{NORMAL},{CHARACTERS[me]}"]
            if me == 0:
                command += ["--relay", f"{where},{','.join(CODES)}", "--keep-packets", FOLDER / "packets.txt"]
            log = open(folder / "log.txt", "w")
            running.append((subprocess.Popen([str(c) for c in command], stdout=log, stderr=subprocess.STDOUT), folder))
            if me == 0:                 # the others knock only once somebody can open
                wait_for(folder / "log.txt", "the match can meet")
        end = time.monotonic() + LONGEST
        while any(program.poll() is None for program, _ in running) and not any(program.poll() for program, _ in running) and time.monotonic() < end:
            time.sleep(0.2)
        # When one has fallen out, the others would wait for him for ever
        return [(program.poll(), (folder / "log.txt").read_text(errors="replace"), folder) for program, folder in running]
    finally:
        for program, _ in running:      # only the two started here
            if program.poll() is None:
                program.kill()
                program.wait()


PERSON = re.compile(r"(character|enemy) (\d+): kind (\d+), room (\d+), place (\S+) (\S+) (\S+), heading (\w+), action (\w+), motion (\d+), health (-?\d+)")
ITEM = re.compile(r"item (\w+): (.*)")


def seen(said):
    """What a copy wrote down, {moment: ({who: (room, x, z, health, action)}, {item: its line})}."""
    moments = {}
    for moment, text in re.findall(r"\] state (\S+) (.*)", said):
        people, items = moments.setdefault(moment, ({}, {}))
        if found := PERSON.match(text):
            what, number, _, room, x, _, z, _, action, _, health = found.groups()
            people[f"{what} {number}"] = int(room), float(x), float(z), int(health), action
        elif found := ITEM.match(text):
            items[found[1]] = found[2]
    return moments


def lies_dead(person):
    """Its health is gone; or it lies there with 1. A watcher's own bullet that lands after the news of the death sets it back to 1 in his copy."""
    _, _, _, health, action = person
    return health <= 0 or (health == 1 and action.endswith(DOWNED))


def dead(moments):
    """The enemies that lay dead at any of the moments. Later the game sends new ones in their places."""
    return {who for people, _ in moments.values() for who, person in people.items() if who.startswith("enemy") and who not in OPEN and lies_dead(person)}


def differences(mine, others, replaced=frozenset()):
    """What two copies see differently at one moment, a line each, and the largest distance of somebody they both see. A copy has only the enemies
    of the room its own player is in, as the original. `replaced`: who lay dead in both copies before; the game may have sent a new one in his place for
    one of them already, and in the next moment for the other."""
    (people, items), (other_people, other_items) = mine, others
    if len({person[0] for who, person in people.items() if who.startswith("character")}) > 1:
        people, other_people = ({who: person for who, person in all_there.items() if who.startswith("character")} for all_there in (people, other_people))
    found, farthest = [], 0
    for who in sorted(people.keys() | other_people.keys()):
        if who not in people or who not in other_people:
            found.append(f"{who} is there for one only")
            continue
        (room, x, z, health, action), (other_room, other_x, other_z, other_health, other_action) = people[who], other_people[who]
        if action.endswith(ELSEWHERE) and other_action.endswith(ELSEWHERE):
            continue
        away = math.dist((x, z), (other_x, other_z))
        farthest = max(farthest, away)
        if who in OPEN or who in replaced and lies_dead(people[who]) != lies_dead(other_people[who]):
            continue
        if room != other_room:
            found.append(f"{who}: room {room} and {other_room}")
        elif away > (WALKING if who.startswith("enemy") else NEAR) and not (action.endswith(AROUND_A_WALL) and other_action.endswith(AROUND_A_WALL)):
            found.append(f"{who}: {away:.0f} apart")
        # Each copy lets the bullets fly by itself, and guesses a zombie's health. Whoever runs the zombie says when it dies: a guess ends at 1
        a_guess = who.startswith("enemy") and lies_dead(people[who]) == lies_dead(other_people[who])
        if health != other_health and not a_guess and not (action in HELD or other_action in HELD):
            found.append(f"{who}: health {health} and {other_health}")
    found += [f"item {i}: {items.get(i, 'not there')} | {other_items.get(i, 'not there')}" for i in sorted(items.keys() | other_items.keys())
              if items.get(i) != other_items.get(i)]
    return found, farthest


def check():
    """Whether both see the same at every moment of tests/match/. Answers (good, what was found)."""
    runs = play(60000)
    lost = [f"player {folder.name} did not come to the end of the script: {folder / 'log.txt'}" for _, said, folder in runs if "script: finished" not in said]
    first, second = (seen(said) for _, said, _ in runs)
    lines, good = lost, not lost
    for moment in second:
        if moment not in first or moment.startswith("fight"):       # in the fight each writes down what he sees when he has the time
            continue
        before = [dead({m: looks[m] for m in list(looks)[:list(looks).index(moment)]}) for looks in (first, second)]
        found, farthest = differences(first[moment], second[moment], before[0] & before[1])
        good &= not found
        lines.append(f"  {moment}: " + ("; ".join(found) if found else f"the same, nobody more than {farthest:.0f} apart"))
    mine, others = dead(first), dead(second)
    good &= mine == others != set()
    lines.append(f"  killed: {', '.join(sorted(mine)) or 'nobody'} for one, {', '.join(sorted(others)) or 'nobody'} for the other")
    packets = re.search(r"the match: (\d+) packets passed on, (\d+) refused", runs[0][1])
    refused = [int(count) for _, said, _ in runs for count in re.findall(r"the match: (\d+) packets from the others were refused here", said)]
    good &= bool(packets) and int(packets[2]) == 0 and refused == [0] * len(runs)
    lines.append(f"  {packets[1]} packets passed on, {packets[2]} refused there, {refused} at the players" if packets else "  no packets were counted")
    return good, "\n".join(lines)


def check_way_out():
    """A step of one player's game does not end, or uses memory that is not there (tests/match/way-out). Whether he is back at the title and can play, and
    the other one plays on. Answers (good, what was found)."""
    lines, good = [], True
    for what, line in (("stall", "a step of the game did not end; back"), ("stray", "the game used memory that is not there; back")):
        script = FOLDER / f"{what}.txt"
        FOLDER.mkdir(parents=True, exist_ok=True)
        script.write_text((ROOT / "tests/match/way-out/0.txt").read_text().replace("\nstall\n", f"\n{what}\n"))
        left, other = (said for _, said, _ in play(60000, [script, ROOT / "tests/match/way-out/1.txt"]))
        found = line in left and "state alone" in left and "script: finished" in left, "script: finished" in other
        good &= all(found)
        lines.append(f"  {what}: he {'is back at the title and plays alone' if found[0] else 'IS NOT BACK'}, the other one {'plays on' if found[1] else 'DOES NOT PLAY ON'}")
    return good, "\n".join(lines)


def play_by_pages(what, players, *extra, lists=ROOT / "tests/match", games=None, own=lambda me: ()):
    """HOST and JOIN: LISTS/WHAT/PLAYER.txt are lists of keys. Answers [(what it said, its folder)]."""
    running = []
    try:
        for me in range(players):
            folder = FOLDER / what / str(me)
            shutil.rmtree(folder, ignore_errors=True)            # with the save: a second one is asked about
            folder.mkdir(parents=True)
            game = GAMES[games[me]] if games else GAME
            disc = DISC if game is GAME else HOME / game.disc
            command = [FOR_BOTH / "port/mac-arm64" / game.program, "--disc", (disc / "disc.iso").resolve(), "--fast", "--fixed-clock", "--steps", 60000, "--setting", "look", "original", "--setting", "player_name",
                       NAMES[me], "--events", lists / what / f"{me}.txt", "--pictures", folder, "--card", folder / "card", *extra, *own(me)]
            running.append((subprocess.Popen([str(c) for c in command], stdout=open(folder / "log.txt", "w"), stderr=subprocess.STDOUT), folder))
        end = time.monotonic() + LONGEST_BY_PAGES
        while any(program.poll() is None for program, _ in running) and time.monotonic() < end:
            time.sleep(0.2)
    finally:
        for program, _ in running:
            if program.poll() is None:
                program.kill()
                program.wait()
    for _, folder in running:
        for file in sorted(folder.glob("*.ppm")):
            pictures.write_png(file.with_suffix(".png"), *pictures.read_ppm(file))
            file.unlink()
    return [((folder / "log.txt").read_text(errors="replace"), folder) for _, folder in running]


def at_a_server(what, game=None, names=None, own=None, door=0):
    """Does `what(server, certificate)` beside a server of ours that speaks the Japanese way (stand_in_server.py). Answers (what came out, the server's complaints)."""
    page, ours = stand_in_server.make_certificates(FOLDER / "certificates")
    said, ends = [], threading.Event()
    server = stand_in_server.Server(web_port=door, say=said.append, certificate=own or page, game=game or GAME.number, names=names)

    def serve():
        while not ends.is_set():
            server.step(0.005)
    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    try:
        result = what(server, ours)
    finally:
        ends.set()
        thread.join(10)
        server.close()
    return result, [f"  the server: {line}" for line in said if "put out" in line or "wrong length" in line]


def check_lobby(command, game=1):
    """The test program of the lobby, twice: a host and a guest, for either game. Answers (good, what was found)."""
    def both(server, certificate):
        runs = [subprocess.Popen([*map(str, command), str(server.web_port), who, str(certificate), str(game), stand_in_server.key_print(FOLDER / "certificates/page.pem")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                for who in ("host", "guest")]
        try:
            return [(run.communicate(timeout=120)[0].strip(), run.returncode) for run in runs], server.results
        finally:
            for run in runs:
                if run.poll() is None:
                    run.kill()
                    run.wait()
    (runs, results), faults = at_a_server(both, game)
    told = [(r["cleared"], r["time"], r["points"], r["scenario"], r["character"], [partner[:2] + partner[3:] for partner in r["partners"]]) for r in results]
    right = told == [(1, 5400, 1234, {1: 2, 2: 9}[game], 0, [(1, 1, "Reyes"), (0, 0, ""), (0, 0, "")])]          # The Hive or Showdown 2, Kevin; Mark came through
    lines = [f"  {text}" for text, _ in runs] + [f"  the server {'hears' if right else 'DID NOT HEAR'} of the match that the host has cleared"]
    return all(status == 0 for _, status in runs) and right and not faults, "\n".join(lines + faults)


def check_server():
    """Two copies come into play through the lobby of such a server. The host quits, comes back into the lobby, and the server hears how his match went. Answers (good,
    what was found)."""
    def play(server, certificate):
        runs = play_here("server", 2, saves_as_file_2 if GAME.number == 2 else lambda me, keys: keys,
                         ("--setting", "servers", f"Stand-In=127.0.0.1:{server.web_port}", "--test-certificate", certificate))
        return runs, server.results
    (runs, results), faults = at_a_server(play)
    there = [(folder / picture).exists() for (_, folder), picture in zip(runs, ("back.png", "play.png"))]
    lines = [f"  {name} {'' if came else 'DID NOT COME '}{what}" for name, came, what in zip(NAMES, there, ("into play and back into the lobby", "into play"))]
    told = [(r["cleared"], r["time"], r["scenario"], r["character"], [partner[3] for partner in r["partners"]]) for r in results]
    right = told == [(0, 0, 0, 0, [NAMES[1], "", ""])]          # who quits has cleared nothing
    lines.append(f"  the server {'hears' if right else 'DID NOT HEAR'} how the host's match went: {results}")
    return all(there) and right and not faults, "\n".join(lines + faults)


def check_dns():
    """The host adds the server on the page SERVERS, by its DNS number alone; the guest has it by name. Once the DNS answers, by way of another name, and once
    it is silent, so that the number has to be the server itself. Answers (good, what was found)."""
    add = "key tap R\nuntil join line\nwait 5\n" + typed("FAN") + "until join line\nwait 5\npicture asks\n" + typed("127.0.0.1", "picture written\n") + "until join\nwait 20\n"
    lines, good = [], True
    for how, names in (("the DNS answers", {stand_in_server.LOGIN_NAME: "login.example", "login.example": "127.0.0.1"}), ("the DNS is silent", None)):
        def play(server, certificate):
            def keys_of(me, keys):
                keys = (saves_as_file_2(me, keys) if GAME.number == 2 else keys).replace("picture servers\n", ("" if me else add) + "picture servers\n")
                for awaited in ("until join found\n", "until room ready\n"):          # the game runs fast here, and a DNS has four real seconds to answer
                    keys = keys.replace(awaited, "wait 3000\n" + awaited)
                return keys
            runs = play_here("server", 2, keys_of, ("--test-certificate", certificate, "--test-doors", f"{server.dns_port},{server.web_port}"),
                             lambda me: ("--setting", "servers", "Stand-In=localhost" if me else "none"))
            return runs, server.questions
        (runs, questions), faults = at_a_server(play, names=names)
        there = [(folder / "play.png").exists() for _, folder in runs]
        good &= all(there) and len(questions) >= (2 if names else 6) and len(set(questions)) == len(questions) and not faults
        lines += [f"  {how}: {'both play' if all(there) else f'NOT BOTH PLAY {there}'}; {len(questions)} questions, {len(set(questions))} of them different", *faults]
    return good, "\n".join(lines)


def check_trust():
    """A server that made its certificate itself: the player is asked, says yes, and is in the lobby. The second time he is not asked. Then the server has another key:
    he is warned and does not come in. Answers (good, what was found)."""
    first, second = (stand_in_server.make_own_certificate(FOLDER / "certificates", name) for name in ("one", "another"))
    kept, door = FOLDER / "trust-settings.txt", free_port()
    kept.write_text(f"servers = Stand-In=127.0.0.1:{door}\n")
    before = (ROOT / "tests/match/server/0.txt").read_text().split("until joining\n")[0].replace(TITLE[1], TITLE[GAME.number])
    asked = "until joining question\nwait 10\npicture asked\n"
    lists = {"trusts": asked + "key tap Left\nwait 3\nkey tap Enter\nuntil join\nwait 20\npicture connected\n", "again": "until joining\nuntil join\nwait 20\npicture connected\n",
             "changed": asked + "key tap Enter\nuntil join\nwait 20\npicture back\n"}
    lines, good = [], True
    for what, certificate in (("trusts", first), ("again", first), ("changed", second)):
        (FOLDER / "lists" / what).mkdir(parents=True, exist_ok=True)
        (FOLDER / "lists" / what / "0.txt").write_text(before + lists[what])
        (runs, logins), _ = at_a_server(lambda server, _: (play_by_pages(what, 1, "--setting", "skip_intro", "off" if GAME.number == 1 else "on", "--settings", kept,
                                                                        lists=FOLDER / "lists"), len(server.sessions)), own=certificate, door=door)
        right = "THE SCRIPT DID NOT COME" not in runs[0][0] and logins == (what != "changed") and (stand_in_server.key_print(first) in kept.read_text())
        good &= right
        lines.append(f"  {what}: {'as it should be' if right else 'WRONG'}; {logins} logins reached the server")
    return good, "\n".join(lines)


# By their place in HOST
OTHERS = {1: {1: "Below Freezing Point", 2: "The Hive", 3: "Hellfire", 4: "Decisions, Decisions"}, 2: {1: "Underbelly", 2: "Flashback", 3: "Desperate Times", 4: "End of the Road", 5: "Elimination 1", 8: "Showdown 1"}}
TITLE = {1: "wait 700\nkey tap Enter\n", 2: "until intro\nwait 300\nkey tap Enter\n"}        # File 2 has the card and a warning before PRESS START


def typed(text, before_enter=""):
    """The keys for a line that is written."""
    return "".join(f"key tap {'Period' if letter == '.' else letter}\n" for letter in text) + f"wait 40\n{before_enter}key tap Enter\n"


def play_here(what, players, changes=lambda me, keys: keys, extra=(), own=lambda me: ()):
    """The lists of tests/match/WHAT for the game that is tested, after `changes`."""
    name, lists = f"{what}-here", FOLDER / "lists"
    (lists / name).mkdir(parents=True, exist_ok=True)
    for me in range(players):
        keys = (ROOT / f"tests/match/{what}/{me}.txt").read_text().replace(TITLE[1], TITLE[GAME.number])
        (lists / name / f"{me}.txt").write_text(changes(me, keys))
    return play_by_pages(name, players, "--setting", "skip_intro", "off" if GAME.number == 1 else "on", *extra, lists=lists, own=own)


def check_scenarios():
    """One start of the other scenarios, until both stand in the first room. Answers (good, what was found)."""
    lines, good = [], True
    for number, name in OTHERS[GAME.number].items():
        runs = play_here("pages", 2, lambda me, keys: keys.replace("picture host\n", "key tap Right\nwait 3\n" * number + "picture host\n"))
        there = [(folder / "play.png").exists() for _, folder in runs]
        good &= all(there)
        lines.append(f"  {name}: {'both play' if all(there) else f'NOT BOTH PLAY {there}'}")
    return good, "\n".join(lines)


def check_other_game():
    """A host with File 1 and a guest with File 2, then the other way round: the room is seen, and nobody of the other game comes in. Answers (good, what was found)."""
    lines, good = [], True
    for host, guest in ((1, 2), (2, 1)):
        what, lists = f"other-{host}", FOLDER / "lists"
        (lists / what).mkdir(parents=True, exist_ok=True)
        for me, (who, game) in enumerate((("host", host), ("guest", guest))):
            (lists / what / f"{me}.txt").write_text((ROOT / f"tests/match/other/{who}.txt").read_text().replace(TITLE[1], TITLE[game]))
        runs = play_by_pages(what, 2, "--setting", "skip_intro", "on", lists=lists, games=(host, guest))
        kept_out = (runs[1][1] / "at-the-end.png").exists()
        good &= kept_out
        lines.append(f"  File {guest} at a room of File {host}: {'stays out' if kept_out else 'IS NOT KEPT OUT AS HE SHOULD BE'}")
    return good, "\n".join(lines)


def saves_as_file_2(me, keys):
    """After the results File 2 asks whether to save, with No lit; File 1 saves by itself."""
    return keys.replace("until memory card: saved\nwait 10\n", "until memory card\nwait 60\n")


def check_file_2():
    """File 2: two come from the title into play, then four, then three whose host quits and is back in his room; then the other scenarios. Answers (good, what was found)."""
    lines, good = [], True
    for what, players, last in (("pages", 2, "play"), ("four", 4, "at-the-end"), ("three", 3, "at-the-end")):
        there = [(folder / f"{last}.png").exists() for _, folder in play_here(what, players, saves_as_file_2)]
        good &= all(there)
        lines.append(f"  {players} in Wild Things: {'all came through' if all(there) else f'NOT ALL CAME THROUGH {there}'}")
    others, found = check_scenarios()
    return good and others, "\n".join([*lines, found])


def check_pages():
    """Two come from the title into play by HOST and JOIN alone; then three do, their host leaves, and the others play on. Then a room with a password:
    by its code, by its address, muting, removing. Then four, and the list of servers. Answers (good, what was found)."""
    lines, good = [], True
    for what, players, last in (("pages", 2, "play"), ("three", 3, "at-the-end"), ("doors", 3, "at-the-end"), ("four", 4, "at-the-end"), ("list", 1, "at-the-end")):
        for name, (_, folder) in zip(NAMES, play_by_pages(what, players)):
            came = (folder / f"{last}.png").exists()
            good &= came
            lines.append(f"  {what}: {name} {'came to' if came else 'DID NOT COME TO'} {last}")
    return good, "\n".join(lines)


def main():
    if sys.argv[1:] == ["check"]:
        good, text = check()
        print(text)
        sys.exit(not good)
    for status, said, folder in play(int(sys.argv[1]) if len(sys.argv) > 1 else 20000):
        for file in sorted(folder.glob("*.ppm")):
            pictures.write_png(file.with_suffix(".png"), *pictures.read_ppm(file))
            file.unlink()
        print(f"== player {folder.name}: exit status {status}", *said.splitlines()[-25:], sep="\n")


if __name__ == "__main__":
    main()
