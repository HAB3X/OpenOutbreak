#!/bin/sh
# Runs a game from the build with your disc image: ./run.sh file1|file2|file3 [options]. The disc is FILE1_DISC / FILE2_DISC, or
# local.json's "file1" / "file2" path. File 3 (docs/file3-build.md) plays File 2's disc with File 1's scenarios added: its data
# (build/file3.patch, a few hundred MB made from both discs) is built on the first run.
GAME="$1"; shift
case "$GAME" in file1|file2|file3) ;; *) echo "usage: $0 file1|file2|file3 [options]" >&2; exit 2 ;; esac
HERE="$(dirname "$0")"
DISCGAME="$GAME"; [ "$GAME" = file3 ] && DISCGAME=file2
VAR=$(echo "$DISCGAME" | tr a-z A-Z)_DISC
DISC="$(eval echo \"\$$VAR\")"
[ -n "$DISC" ] || DISC="$(python3 -c "import json;print(json.load(open('$HERE/local.json'))['$DISCGAME'])" 2>/dev/null)"
APP="$HERE/build/biohazard-$GAME"
if [ "$GAME" = file3 ]; then
  # English for both games, then File 1's scenarios in File 2's disc (made once; delete build/file3.patch to make it again)
  for G in file1 file2; do
    [ -f "$HERE/build/english-$G.patch" ] || python3 "$HERE/tools/bh_build_patch.py" "$G" "$HERE/build/english-$G.patch" || exit 1
  done
  [ -f "$HERE/build/file3.patch" ] || python3 "$HERE/tools/bh_file3_data.py" "$HERE/build/file3.patch" --english || exit 1
  exec "$APP" --disc "$DISC" --patch "$HERE/build/english-file2.patch" --patch "$HERE/build/file3.patch" "$@"
fi
# Rooms edited with tools/bh_rdt_edit.py (work/rooms-GAME.patch) are laid over the disc when the file exists
ROOMS="$HERE/work/rooms-$GAME.patch"
[ -f "$ROOMS" ] && set -- --patch "$ROOMS" "$@"
# English: ./run.sh file2 --english builds build/english-file2.patch from your disc and the translations, then plays with it
case " $* " in *" --english "*)
  set -- $(echo "$@" | sed 's/--english//')
  python3 "$HERE/tools/bh_build_patch.py" "$GAME" "$HERE/build/english-$GAME.patch" || exit 1
  exec "$APP" --disc "$DISC" --patch "$HERE/build/english-$GAME.patch" "$@" ;;
esac
exec "$APP" --disc "$DISC" "$@"
