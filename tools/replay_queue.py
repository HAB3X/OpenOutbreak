#!/usr/bin/env python3
"""Runs shell jobs one after another inside one hold of the shared game slot, so a series of replay checks waits for the slot once.

    replay_queue.py run [--dir DIR] [--idle SECONDS]     hold a slot and run the queued jobs; ends when none came for --idle (60) seconds
    replay_queue.py add [--dir DIR] NAME COMMAND...      queue a job (a shell command line); its output goes to DIR/NAME.out and DIR/NAME.done
                                                         holds its exit status when it ends

Start the runner with `slot.py -k game -n 3 -- replay_queue.py run` (it sets REPLAY_SLOT_HELD for its jobs). The slot is held only while
jobs keep coming: when the queue has been empty for --idle seconds the runner exits and gives it back.
"""
import argparse
import os
import subprocess
import sys
import time

DEFAULT = "/private/tmp/claude-501/decomp4/queue"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("action", choices=("run", "add"))
    ap.add_argument("--dir", default=DEFAULT)
    ap.add_argument("--idle", type=float, default=60)
    ap.add_argument("rest", nargs="*")
    args = ap.parse_args()
    os.makedirs(args.dir, exist_ok=True)
    if args.action == "add":
        name, command = args.rest[0], " ".join(args.rest[1:])
        for ext in (".out", ".done"):
            try:
                os.remove(os.path.join(args.dir, name + ext))
            except FileNotFoundError:
                pass
        tmp = os.path.join(args.dir, name + ".tmp")
        with open(tmp, "w") as f:
            f.write(command + "\n")
        os.rename(tmp, os.path.join(args.dir, name + ".job"))
        return 0
    last = time.time()
    while time.time() - last < args.idle:
        jobs = sorted(f for f in os.listdir(args.dir) if f.endswith(".job"))
        if not jobs:
            time.sleep(1)
            continue
        job = jobs[0]
        name = job[:-4]
        command = open(os.path.join(args.dir, job)).read()
        os.rename(os.path.join(args.dir, job), os.path.join(args.dir, name + ".running"))
        with open(os.path.join(args.dir, name + ".out"), "w") as out:
            status = subprocess.run(command, shell=True, stdout=out, stderr=subprocess.STDOUT,
                                    env=dict(os.environ, REPLAY_SLOT_HELD="1")).returncode
        with open(os.path.join(args.dir, name + ".done"), "w") as f:
            f.write(f"{status}\n")
        os.remove(os.path.join(args.dir, name + ".running"))
        last = time.time()
    return 0


if __name__ == "__main__":
    sys.exit(main())
