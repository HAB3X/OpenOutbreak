"""What the port plays beside what the original plays: every request to the two sound libraries, step by step, and the sound itself.

The original is its own code on the old port's runtime, without a sound device (tools/original.py). For the streams its libraries' own code
decodes the sound. For the banks the sound chip is the old port's, so there only loudness and likeness are judged. Nobody listens here.
"""
import array
import math
import shutil
import wave
from collections import namedtuple

import original
from gamecode import BUILD, newer

FOLDER = BUILD / "sounds"
RATE = 48000
LISTENED = 16 * RATE               # of a movie's sound track: until the game fades it out
SEARCH = 1200                      # samples: how much sooner or later than the original a sound may come, 25 thousandths of a second
MOST_APART = 3                     # of 32,768, for streams
LOUDNESS_APART = 0.03              # of a bank's sound
MOST_ERROR = -8                    # dB: what is left when one is taken from the other. Most of it is the echo: docs/SOUND.md
SHORTEST, LONGEST = RATE // 5, RATE          # of a bank's sound, as it is compared: up to the next request
RECORDINGS = 3                     # how often a run in real time is recorded anew at most
STILL_HEARD = 4 * RATE             # how long a sound of a bank and its echo last at most, about
STREAMS = "ADXT_"
SILENT = -999                      # a stream's volume, in tenths of a decibel
SOUND_TRACK = "ADXT_SetWaitPlayStart 1 0"    # the game holds a movie's sound track until the movie shows

# Sounds (bank and number) of a script where the original's recording is no yardstick. Its runtime loses or cuts some sounds of banks that
# were loaded while the game ran: the same request was heard in full in one run and cut short or silent in the next (docs/SOUND.md).
NO_YARDSTICK = {"scenario-sounds": {"12 0", "12 4"}}
SILENCE = 2                        # of 32,768: a level that counts as nothing

# Nothing pressed: the title and the demonstration movies.
Run = namedtuple("Run", "name steps refreshes real_time")
RUNS = (
    Run("demonstrations", 3400, 7000, True),             # in real time, for the steps: otherwise movies start late in the original
    Run("first-demonstration", 2200, 4650, False),       # not in real time, for the sound: a busy computer cannot tear holes in it
)


def port_files(system, run):
    folder = FOLDER / system
    folder.mkdir(parents=True, exist_ok=True)
    return folder / f"{run.name}.log", folder / f"{run.name}.wav"


def original_files(run, again=False):
    folder = FOLDER / "original"
    folder.mkdir(parents=True, exist_ok=True)
    log, sound, mark = (folder / f"{run.name}.{ending}" for ending in ("log", "wav", "txt"))
    if again or not newer(sound, original.program()) or mark.read_text() != str(run):
        original.play(run.refreshes, ["--audio-dump", sound], real_time=run.real_time, SOUND_LOG=str(log))
        mark.write_text(str(run))
    return log, sound


def agreed_log(run):
    """The recording of a run in real time that the port last agreed with: a later one may have slipped. None when the original has changed since."""
    kept = FOLDER / "original" / f"{run.name}.agreed.log"
    return kept if newer(kept, original.program()) else None


def requests_in(text):
    """The driver's list of bytes as words. The end of the list is followed by whatever was in memory."""
    data, at, found = bytes.fromhex(text), 0, []
    while data[at] != 0xFF:
        request = data[at]
        if request < 0x10:
            size = 5 + (request & 1) + (request >> 1 & 1) + (request >> 1 & 2)
            kind = "play" if request < 8 else "stop" if request == 8 else "change"
            bank, sound = data[at + 1] & 0x7F, data[at + 2] & 0x7F
            found.append(f"{kind} {bank} {sound} {data[at + 1:at + size].hex()}")
        else:
            size = {0x29: 3, 0x40: 1, 0x41: 2, 0x42: 2, 0x44: 6, 0x4A: 2, 0x4C: 4, 0x4D: 21}[request]
            found.append(data[at:at + size].hex())
        at += size
    return found


def read_log(path):
    """(step, milliseconds, request) of each request. The original's stream players go by their addresses, in the order they were made."""
    lines = [line.split() for line in path.read_text().splitlines()]
    players = sorted({int(w[3]) for w in lines if w[2].startswith(STREAMS) and w[2] != "ADXT_SetOutputMono"})
    found = []
    for step, time, what, *rest in lines:
        if what == "driver":
            words = requests_in(rest[0])
        else:
            if what != "ADXT_SetOutputMono":
                rest[0] = str(players.index(int(rest[0])))
            words = [" ".join([what, *rest])]
        found += [(int(step), int(time), word) for word in words]
    return found


def read_sound(path):
    with wave.open(str(path)) as file:
        return array.array("h", file.readframes(file.getnframes()))


def place_of(ours, start, theirs):
    """Where in `ours`, near `start`, the sound `theirs` is: the place with the smallest difference over its first loud part."""
    side = max((0, 1), key=lambda c: max(map(abs, theirs[c:2 * RATE:2])))       # a sound may be all on one side
    peak = max(map(abs, theirs[side:2 * RATE:2]))
    loud = next(i for i, v in enumerate(theirs[side::2]) if abs(v) > peak // 4)
    part = theirs[2 * loud + side:2 * loud + 1200:2]

    def apart(place):
        at = 2 * (place + loud)
        return sum((a - b) ** 2 for a, b in zip(part, ours[at + side:at + 1200:2]))
    return min(range(max(start - SEARCH, 0), start + SEARCH), key=apart)


def level(samples):
    return math.sqrt(sum(s * s for s in samples) / len(samples))


def side_by_side(ours, our_time, theirs, their_time, length):
    """Ours and the original's from a request on, laid on each other, and how much later ours is, in milliseconds."""
    b = theirs[2 * their_time:2 * (their_time + length)]
    place = place_of(ours, our_time, b)
    a = ours[2 * place:2 * place + len(b)]
    return a, b, array.array("i", (x - y for x, y in zip(a, b))), (place - our_time) * 1000 / RATE


def library_of(request):
    what, *rest = request.split()
    if not what.startswith(STREAMS):
        return "driver"
    return "all streams" if what == "ADXT_SetOutputMono" else f"stream {rest[0]}"


# Scripts that end where something always makes a sound. The original goes on a little after its script, so there the requests are compared as far as both
# runs go; one of them may have so many more of a kind.
NO_QUIET_END, MOST_AFTER_THE_END = {"rooms-hellfire"}, 10


def by_library(events):
    """The requests to the driver, and those to each stream player. Between them the order hangs on how fast a file or a movie comes."""
    found = {}
    for _, _, request in events:
        found.setdefault(library_of(request), []).append(request)
    return found


def compare_requests(name, ours, theirs):
    """Whether the game asks for the same, in the same order."""
    a, b = by_library(ours), by_library(theirs)
    if name in NO_QUIET_END:
        for library in set(a) & set(b):
            both = min(len(a[library]), len(b[library]))
            if max(len(a[library]), len(b[library])) - both <= MOST_AFTER_THE_END:
                a[library], b[library] = a[library][:both], b[library][:both]
    for library in sorted(set(a) | set(b)):
        first = next(((x, y) for x, y in zip(a.get(library, []), b.get(library, [])) if x != y), None)
        if first or len(a.get(library, [])) != len(b.get(library, [])):
            print(f"  {library}: ours {len(a.get(library, []))} requests, the original's {len(b.get(library, []))}; the first that differ: {first}")
    return a == b, f"{name}: the game's {len(ours)} sound requests are the original's, in the same order"


def compare(run, log, sound):
    """Answers a line for each thing compared: (whether it is right, text)."""
    ours, theirs = read_log(log), read_log(original_files(run)[0])
    # The two do not end at the same moment, so only what both had the time for counts.
    count = min(len(ours), len(theirs))
    if not run.real_time:
        yield compare_requests(run.name, ours[:count], theirs[:count])
        our_time, their_time = (next(t for _, t, w in events if w == SOUND_TRACK) * RATE // 1000 for events in (ours, theirs))
        _, _, apart, later = side_by_side(read_sound(sound), our_time, read_sound(original_files(run)[1]), their_time, LISTENED)
        most = max(map(abs, apart))
        yield most <= MOST_APART, (f"{run.name}: {LISTENED // RATE} seconds of its sound track differ from the original's by {most} of 32,768 at most; "
                                   f"heard {later:+.0f} ms from it")
        return

    def steps(events):
        return [(step, request) for step, _, request in events[:min(len(ours), len(theirs))]]
    def agrees():
        return steps(ours) == steps(theirs) and abs(len(ours) - len(theirs)) <= 1

    # A busy computer holds a run in real time up, and the original's requests slip by a step. The steps are never given room for that: another recording
    # of the original decides, first the one that the port agreed with before.
    which = "the recording at hand"
    if not agrees() and agreed_log(run):
        which, theirs = "the kept recording that it agreed with before", read_log(agreed_log(run))
    for again in range(1, RECORDINGS + 1):
        if agrees():
            break
        which, theirs = f"recorded anew, number {again} of {RECORDINGS} at most", read_log(original_files(run, again=True)[0])
    good = agrees()
    if good and which != "the kept recording that it agreed with before":
        shutil.copyfile(original_files(run)[0], FOLDER / "original" / f"{run.name}.agreed.log")
    yield good, f"{run.name}: the game's {count} sound requests are the original's, at the same steps ({which})"
    if not good:
        print("\n".join(f"  ours {a}, the original's {b}" for a, b in [p for p in zip(steps(ours), steps(theirs)) if p[0] != p[1]][:5]))


def struck(events):
    """(request, time, how long it can be compared) of each sound of a bank that is heard alone: before any stream that is not silent."""
    alone, volumes, found = [], {}, []
    for event in events:
        what, *rest = event[2].split()
        if what == "ADXT_SetOutVol":
            volumes[rest[0]] = int(rest[1])
        heard = what in ("ADXT_StartAfs", "ADXT_StartSeamless") and volumes.get(rest[0], 0) > SILENT
        if what in ("play", "stop") or heard:
            alone.append(event)
    for i, (_, time, request) in enumerate(alone):
        if request.startswith(STREAMS):
            break
        if request.startswith("play"):
            start = time * RATE // 1000
            until = alone[i + 1][1] * RATE // 1000 - start if i + 1 < len(alone) else LONGEST
            found.append((request, start, min(until, LONGEST)))
    return found


def alike_before(sounds, others, i):
    """Whether what may still be heard when sound i starts, started as long before it in both. Files load faster in one than in the other."""
    for (_, before, _), (_, other_before, _) in zip(reversed(sounds[:i]), reversed(others[:i])):
        since, other_since = sounds[i][1] - before, others[i][1] - other_before
        if min(since, other_since) > STILL_HEARD:
            return True
        if abs(since - other_since) > RATE // 1000 * 2:
            return False
    return True


def compare_script(ours, theirs):
    """The same for a script, whose runs left sound.log and sound.wav in these two folders."""
    events, original_events = read_log(ours / "sound.log"), read_log(theirs / "sound.log")
    good, text = compare_requests(ours.name, events, original_events)
    yield good, text
    if not good:
        return
    our_sound, their_sound = read_sound(ours / "sound.wav"), read_sound(theirs / "sound.wav")
    compared, wrong, worst, apart_most, latest = set(), [], -100, 0, 0
    our_struck, their_struck = struck(events), struck(original_events)
    for i, ((request, our_time, a), (_, their_time, b)) in enumerate(zip(our_struck, their_struck)):
        if not alike_before(our_struck, their_struck, i):
            continue
        length = min(a, b)
        name = " ".join(request.split()[1:3])
        if length < SHORTEST or name in compared or name in NO_YARDSTICK.get(ours.name, ()) or 2 * (their_time + length) > len(their_sound) or 2 * (our_time + length + SEARCH) > len(our_sound):
            continue
        if level(their_sound[2 * their_time:2 * (their_time + length)]) < SILENCE:
            if level(our_sound[2 * our_time:2 * (our_time + length)]) >= SILENCE:
                wrong.append(f"{name} (silent in the original)")
            compared.add(name)
            continue
        x, y, apart, later = side_by_side(our_sound, our_time, their_sound, their_time, length)
        loudness, error = level(x) / level(y) - 1, 20 * math.log10(level(apart) / level(y))
        compared.add(name)
        worst, apart_most, latest = max(worst, error), max(apart_most, abs(loudness)), max(latest, abs(later))
        if abs(loudness) > LOUDNESS_APART or error > MOST_ERROR:
            wrong.append(f"{name} ({100 * loudness:+.1f}%, {error:.0f} dB)")
    if compared:
        yield not wrong, (f"{ours.name}: bank sounds {', '.join(sorted(compared))} beside the original's: at most {100 * apart_most:.1f}% louder or quieter, "
                          f"an error of {worst:.0f} dB, {latest:.0f} ms sooner or later{'; WRONG: ' + ', '.join(wrong) if wrong else ''}")
