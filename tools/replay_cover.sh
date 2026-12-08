#!/bin/sh
# Runs replay scripts of one game with the recompiled code (every converted function counted: PS2_PORTED_REPORT), at the script's
# own length, and prints which hooked functions each reached (tools/hooked_report.py).
#   replay_cover.sh file1|file2 BLANKS SCRIPT [SCRIPT ...]      output in $COVER_OUT (default /private/tmp/claude-501/decomp4/cover)
set -e
game=$1; blanks=$2; shift 2
here=$(cd "$(dirname "$0")/.." && pwd); out=${COVER_OUT:-/private/tmp/claude-501/decomp4/cover}; short=f${game#file}
reports=""
for s in "$@"; do
  tag=$(basename "$s" .txt)
  REPLAY_SLOT_HELD=${REPLAY_SLOT_HELD:-} python3 "$here/tools/replay_run.py" $game --script "$s" --blanks $blanks --build "${BUILD:-$here/build}" --out "$out" --tag "$tag-" --runs 1 --mode recompiled --ported-report | tail -2 | head -1
  reports="$reports $out/$game-$tag-run1/ported.txt"
done
python3 "$here/tools/hooked_report.py" $short $reports --port "${PORT:-$HOME/Developer/outbreak-port-decomp4}"
