#!/bin/bash
# v0.17 -pfgkhold candidates filmed in the match engine, off screen (no window, no input):
#   bash Tools/ue/gkhold_film.sh <out_dir> <label> [game args, e.g. -pfgkhold=b]
# Films (PFGkHold.cpp, -pfholdfilm) the catch, the hold and the walk with the ball for the keeper of each goal, from the match
# camera (A) and 2.2 times closer (B), 15 frames a second; Tools/pipeline/gkhold_gifs.py makes <out_dir>/<label>_<scene>_<A|B>.gif
# and a key-frame strip per scene. Frames: Saved/Screenshots/WindowsEditor/ghold_*.png (removed after; KEEP=1 keeps them).
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$1"; LABEL="$2"; shift 2
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
LOG="$REPO/Saved/Logs/gkhold_$LABEL.log"
mkdir -p "$REPO/Saved/Logs" "$OUT"
for try in 1 2; do
  rm -f "$SHOTS"/ghold_*.png
  echo "$LABEL $(date +%H:%M:%S) try $try"
  timeout 900 "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -unattended -nosplash -NoSound -windowed \
    -ResX=1920 -ResY=1080 "-ExecCmds=r.SetRes 1920x1080w" -pfmatch -pfwatch -pfhome=france -pfaway=brazil -pfstage=0 -pfholdfilm "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
  grep -aq "PFHOLD scene .* frames" "$LOG" && break
  echo "  nothing filmed, retrying"
done
grep -a "PFHOLD\|PF gkhold" "$LOG" | head -20
python -I "$REPO/Tools/pipeline/gkhold_gifs.py" "$SHOTS" "$LOG" "$OUT" "$LABEL"
[ -n "$KEEP" ] || rm -f "$SHOTS"/ghold_*.png
echo "film done $(date +%H:%M:%S)"
