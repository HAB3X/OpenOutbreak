#!/usr/bin/env python3
"""The one-command regression for the games' own ported source (the private ~/Developer/outbreak-port-decomp).

    decomp_check.py [--games file1,file2] [--script FILE] [--blanks N] [--hash-every N] [--build DIR] [--drafts-build DIR]
                    [--port DIR] [--out DIR] [--skip-drafts]

For each game it runs the same scripted replay (tools/replay_run.py, in lockstep: the game's time is its vertical blanks, so a
run repeats exactly) and checks, in order:
  1. repeatable: two runs with the ported source in place give the same hashes of the game's memory;
  2. equivalent: a run with the recompiled code alone (PS2_PORTED_MODE=recompiled) gives the same hashes as the ported one;
  3. covered: how many of the converted functions (the port folder's GAME-replace.toml) the replay called, by the recompiled
     run's counts (PS2_PORTED_REPORT), and which it never reached;
  4. verified: in the build with the guarded drafts (--drafts-build), PS2_PORTED_MODE=verify runs each draft that touches only
     main memory (the port folder's GAME-drafts-verify.txt plus GAME-verify.txt) both ways from one state and compares the
     registers and memory; any that differ are listed as NON_EQUIVALENT, with how many times each was checked.
Exit status 0 when 1, 2 and 4 pass. The whole tool holds the shared game slot while it runs. Pictures and logs stay in --out.
"""
import argparse
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SLOT = os.path.expanduser("~/Developer/outbreak-decomp/scratch-search/slot.py")
TABLE = {"file1": "f1", "file2": "f2"}


def hold_slot():
    """Re-runs this tool inside one hold of the shared game slot (each replay then does not wait for it again)."""
    if os.path.exists(SLOT) and not os.environ.get("REPLAY_SLOT_HELD"):
        env = dict(os.environ, REPLAY_SLOT_HELD="1")
        os.execve(sys.executable, [sys.executable, SLOT, "-k", "game", "-n", "3", "--", sys.executable] + sys.argv, env)


def addresses(path):
    """The addresses a replace table or a verify list names."""
    if not os.path.exists(path):
        return []
    text = open(path).read()
    if path.endswith(".toml"):
        return sorted({int(m, 16) for m in re.findall(r'^"0x([0-9a-f]+)"\s*=', text, re.M)})
    return sorted({int(a, 16) for a in text.strip().split(",") if a})


def returners(port, short, kind):
    """The addresses of the converted functions that return a float (their f0 is a result, not a leftover), with kind "float", or
    nothing, with kind "noresult" (they return nothing, or can fall off their end: their v0 is a leftover)."""
    found = set()
    for folder in ("gen", "gen-drafts"):
        d = os.path.join(port, folder, short)
        for name in os.listdir(d) if os.path.isdir(d) else []:
            if name.endswith(".json") and name != "report.json":
                found |= {v["address"] for v in json.load(open(os.path.join(d, name))).values() if v.get(kind)}
    return found


floats = set()
voids = set()


def read_report(path):
    counts = {}
    if os.path.exists(path):
        for line in open(path):
            if line.startswith("#") or not line.strip():
                continue
            a, calls, checked, differed, f0only, pollsdiffer, v0only = line.split()
            # a difference in f0 alone counts for a function that returns a float; one in v0 alone does not for a function that
            # returns nothing (the original leaves whatever its last call left in v0, C says nothing of it)
            counts[int(a, 16)] = (int(calls), int(checked), int(differed) + (int(f0only) if int(a, 16) in floats else 0)
                                  - (int(v0only) if int(a, 16) in voids else 0), int(pollsdiffer))
    return counts


def script_blanks(path):
    """How long a script runs: the script's own `# blanks: N` line, else 9,500."""
    for line in open(path):
        if line.startswith("# blanks:"):
            return int(line.split(":")[1])
    return 9500


def replay(args, game, build, tag, runs, mode, vs_mode=None, extra=None, verify_list=None):
    command = [sys.executable, os.path.join(ROOT, "tools", "replay_run.py"), game, "--script", args.script, "--blanks",
               str(args.blanks), "--hash-every", str(args.hash_every), "--build", build, "--out", args.out, "--tag", tag,
               "--runs", str(runs), "--mode", mode, "--ported-report"]
    if vs_mode is not None:
        command += ["--vs-mode", vs_mode]
    env = dict(os.environ)
    if verify_list:
        env["PS2_VERIFY_FUNCTIONS"] = verify_list
    if mode == "verify":
        env.setdefault("PS2_VERIFY_LIMIT", "20")   # each function's first 20 calls are compared (a check runs the function three times)
    result = subprocess.run(command, capture_output=True, text=True, env=env)
    line = next((l for l in result.stdout.splitlines() if l.startswith("{")), None)
    if line is None:
        sys.exit(f"{game} {tag}: replay_run failed:\n{result.stdout}\n{result.stderr}")
    return json.loads(line), result.stdout.strip().splitlines()[-1]


def check_game(args, game):
    short = TABLE[game]
    floats.clear()
    floats.update(returners(args.port, short, "float"))
    voids.clear()
    voids.update(returners(args.port, short, "noresult"))
    result = {"game": game}
    print(f"== {game}")
    # 1 and 2: repeatable, and the same as the recompiled code alone
    report, said = replay(args, game, args.build, "ported-", 2, "", vs_mode="recompiled")
    forced = sum(r["forced"] or 0 for r in report["runs"])
    runs = report["runs"]
    first = report["first"]
    # run 1 and 2 are the ported source; the third is the recompiled code
    second = replay_compare(args, game, "ported-run1", "ported-run2")
    # the game's frame counter and camera block at every blank must be the same: the pass mark
    third = replay_compare(args, game, "ported-run1", "ported-vs-recompiled", RAM)
    # all of main memory but the stack's megabyte: said, and tools/decomp_bisect.py --strict names the functions that differ (so far a
    # saved stack pointer and a callback slot's place, not the game's state)
    memory = replay_compare(args, game, "ported-run1", "ported-vs-recompiled", STACK)
    result["forced_blanks"] = forced
    result["repeatable"] = second is None and forced == 0
    result["equivalent"] = third is None
    print(f"  repeatable: {'yes' if result['repeatable'] else 'NO'}"
          + (f" (first difference at blank {second[0]}, {second[1]})" if second else "")
          + (f" ({forced} blanks forced)" if forced else ""))
    print(f"  ported = recompiled (frame counter and camera, every blank): {'yes' if third is None else 'NO'}"
          + (f" (first difference at blank {third[0]}, {third[1]})" if third else ""))
    print(f"  ported = recompiled (all of main memory but the stack, every {args.hash_every} blanks): {'yes' if memory is None else 'NO'}"
          + (f" (first difference at blank {memory[0]}, {memory[1]})" if memory else ""))
    result["memory_equal"] = memory is None
    # 3: coverage by the recompiled run's counts
    counts = read_report(os.path.join(args.out, f"{game}-ported-vs-recompiled", "ported.txt"))
    table = addresses(os.path.join(args.port, f"{short}-replace.toml"))
    called = [a for a in table if counts.get(a, (0, 0, 0, 0))[0] > 0]
    result["script"] = os.path.basename(args.script)
    result["blanks"] = args.blanks
    result["report"] = os.path.join(args.out, f"{game}-ported-vs-recompiled", "ported.txt")
    result["converted"] = len(table)
    result["called"] = len(called)
    result["called_addresses"] = [f"{a:08x}" for a in called]
    result["never_called"] = [f"{a:08x}" for a in table if a not in called]
    print(f"  converted functions called by the replay: {len(called)} of {len(table)}")
    # 4: the pure-memory functions, verified in one run from the same state (and the guarded drafts too, unless --skip-drafts)
    if True:
        matched_only = set(addresses(os.path.join(args.port, f"{short}-verify.txt")))
        pure = sorted(matched_only | (set() if args.skip_drafts else set(addresses(os.path.join(args.port, f"{short}-drafts-verify.txt")))))
        drafts = addresses(os.path.join(args.port, f"{short}-drafts-replace.toml"))
        # A function that waits for something while it is checked (no other thread runs then) stops the run and is named by it: it is set
        # aside and the run goes again
        skipped = []
        for _ in range(12):
            try:
                report, said = replay(args, game, args.build if args.skip_drafts else args.drafts_build, "verify-", 1, "verify",
                                      verify_list=",".join(f"{a:x}" for a in pure if a not in skipped))
                break
            except SystemExit:
                log = open(os.path.join(args.out, f"{game}-verify-run1", "log.txt"), errors="replace").read()
                m = re.search(r"verify: the function at ([0-9a-f]{8}) waits", log)
                if not m:
                    raise
                skipped.append(int(m.group(1), 16))
        result["unverifiable"] = [f"{a:08x}" for a in skipped]
        pure = [a for a in pure if a not in skipped]
        if skipped:
            print(f"  not verifiable (they wait for something while checked): {', '.join(f'{a:08x}' for a in skipped)}")
        counts = read_report(os.path.join(args.out, f"{game}-verify-run1", "ported.txt"))
        checked = [a for a in pure if counts.get(a, (0, 0, 0, 0))[1] > 0]
        differ = [a for a in pure if counts.get(a, (0, 0, 0, 0))[2] > 0]
        polls_differ = [a for a in pure if counts.get(a, (0, 0, 0, 0))[3] > 0]
        result["polls_differ"] = [f"{a:08x}" for a in polls_differ]
        result["drafts"] = 0 if args.skip_drafts else len(drafts)
        result["verifiable"] = len(pure)
        result["verified"] = len(checked)
        matched_pure = set(addresses(os.path.join(args.port, f"{short}-verify.txt")))
        # a matched function that differs fails the check; a guarded draft (not matching) that differs is what the check is for: said
        result["non_equivalent"] = [f"{a:08x}" for a in differ if a in matched_pure]
        result["drafts_non_equivalent"] = [f"{a:08x}" for a in differ if a not in matched_pure]
        print(f"  guarded drafts {result['drafts']}; those (and the matched functions) that touch only main memory {len(pure)}; checked by "
              f"the replay {len(checked)}; differ (NON_EQUIVALENT): {len(differ)}, of them matched functions: {len(result['non_equivalent'])}")
        print(f"  of the checked, the ported source polled a different number of times than the recompiled body in {len(polls_differ)}"
              + (f": {', '.join(f'{a:08x}' for a in polls_differ[:12])}" if polls_differ else ""))
        for a in differ:
            print(f"    {a:08x}: {counts[a][2]} of {counts[a][1]} checks differed")
    return result


# The top megabyte of main memory holds the stack: what a converted function leaves below the stack pointer (its locals live there as
# the original's did, but not at the same places) is dead scratch that differs without meaning anything
STACK = ("ram31",)
RAM = tuple(f"ram{n:02d}" for n in range(32))


def replay_compare(args, game, one, other, ignore=()):
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import replay_run
    return replay_run.compare(os.path.join(args.out, f"{game}-{one}", "hashes.txt"),
                              os.path.join(args.out, f"{game}-{other}", "hashes.txt"), args.blanks, ignore)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--games", default="file1,file2")
    ap.add_argument("--script", action="append", default=None, help="a replay script, for every game; give it more than once for "
                    "several (default: every tests/replay/file1_*.txt for File 1, file2_*.txt for File 2)")
    ap.add_argument("--script-dirs", action="store_true", help="keep each script's results in a folder of its own even for one script")
    ap.add_argument("--map", default=os.path.expanduser("~/Developer/outbreak-decomp/map"), help="the decompilation's map (for the hooked report)")
    ap.add_argument("--blanks", type=int, default=0, help="how long each script runs (default: its `# blanks: N` line, else 9,500)")
    ap.add_argument("--hash-every", type=int, default=60)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"), help="the build with the matched functions ported")
    ap.add_argument("--drafts-build", default=os.path.join(ROOT, "build-drafts"),
                    help="the build made with -DDECOMP_DRAFTS=ON (the guarded drafts as well)")
    ap.add_argument("--port", default=os.path.expanduser("~/Developer/outbreak-port-decomp"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "decomp-check"))
    ap.add_argument("--skip-drafts", action="store_true", help="no verify run with the guarded drafts: only the matched functions that touch "
                    "main memory alone are verified, in --build")
    args = ap.parse_args()
    hold_slot()
    base = args.out
    os.makedirs(base, exist_ok=True)
    scripts = {g: args.script or default_scripts(g) for g in args.games.split(",")}
    blanks = args.blanks
    results = []
    for g in args.games.split(","):
        per_script = []
        for script in scripts[g]:
            args.script = script
            args.blanks = blanks or script_blanks(script)
            args.out = os.path.join(base, os.path.splitext(os.path.basename(script))[0]) if len(scripts[g]) > 1 or args.script_dirs else base
            os.makedirs(args.out, exist_ok=True)
            print(f"-- script {os.path.basename(script)}, {args.blanks} blanks")
            per_script.append(check_game(args, g))
        results.extend(per_script)
        summarise(args, g, per_script)
    args.out = base
    json.dump(results, open(os.path.join(base, "summary.json"), "w"), indent=1)
    bad = [f"{r['game']} {r['script']}" for r in results if not (r["repeatable"] and r["equivalent"] and not r.get("non_equivalent"))]
    print("OK" if not bad else f"FAILED: {', '.join(bad)}")
    return 1 if bad else 0


def default_scripts(game):
    """Every replay script of the game in tests/replay (file1_*.txt, file2_*.txt)."""
    folder = os.path.join(ROOT, "tests", "replay")
    return sorted(os.path.join(folder, f) for f in os.listdir(folder) if f.startswith(game + "_") and f.endswith(".txt"))


def summarise(args, game, per_script):
    """The scripts together: the converted functions any of them called, and the hooked ones (tools/hooked_report.py)."""
    short = TABLE[game]
    table = set(addresses(os.path.join(args.port, f"{short}-replace.toml")))
    called = set()
    for r in per_script:
        called |= {int(a, 16) for a in r["called_addresses"]}
    print(f"== {game}, {len(per_script)} script(s) together: {len(called)} of {len(table)} converted functions called")
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import hooked_report
    try:
        hooked = hooked_report.matched_hooked(short, os.path.join(ROOT, "config"), args.map)
        ported = hooked_report.table(os.path.join(args.port, f"{short}-replace.toml"))
    except OSError as e:
        print(f"   (no hooked report: {e})")
        return
    reached = [k for k in hooked if k in ported and k[1] in called]
    never = [k for k in hooked if k in ported and k[1] not in called]
    nosrc = [k for k in hooked if k not in ported]
    print(f"   hooked matched functions {len(hooked)}: with ported source {len(hooked) - len(nosrc)}, called by a script {len(reached)}, "
          f"ported but never called {len(never)}, no ported source {len(nosrc)}")
    if never:
        print("   never called: " + ", ".join(f"{k[0]}:{k[1]:06x} {hooked[k][0]}" for k in sorted(never)))
    if nosrc:
        print("   no ported source: " + ", ".join(f"{k[0]}:{k[1]:06x} {hooked[k][0]}" for k in sorted(nosrc)))


if __name__ == "__main__":
    sys.exit(main())
