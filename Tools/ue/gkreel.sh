#!/bin/bash
# v0.17 keeper (and outfield) take reels, off screen: films the scenes in parts and turns each part into GIFs at once
# (the 1280x720 frames are ~1.2 MB each, so the PNGs never pile up).
#   bash Tools/ue/gkreel.sh <out_dir> <first_scene> <last_scene> [per_run] [extra game args, e.g. -pfgkside or -pfreel]
# KEEP=1 keeps the last part's frames. Frames: Saved/Screenshots/WindowsEditor/gkr_<scene>_<A|B>_<frame>.png; logs: Saved/Logs/gkreel_<first>.log (PFGKREEL lines).
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$1"; FROM="$2"; TO="$3"; PER="${4:-24}"; shift 4 2>/dev/null || shift $#
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
mkdir -p "$REPO/Saved/Logs" "$OUT"
s=$FROM
while [ "$s" -le "$TO" ]; do
  n=$PER; [ $((s + n - 1)) -gt "$TO" ] && n=$((TO - s + 1))
  LOG="$REPO/Saved/Logs/gkreel_$(printf %04d $s)$(echo "$*" | tr -d ' -=' | cut -c1-20).log"
  for try in 1 2; do
    rm -f "$SHOTS"/gkr_*.png
    echo "scenes $s..$((s + n - 1)) $(date +%H:%M:%S) try $try"
    timeout $((240 + n * 60)) "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -ResX=1920 -ResY=1080 -unattended -nosplash -NoSound \
      -pfmatch -pfwatch -pfgkreel -pfgkreelfrom=$s -pfgkreelcount=$n "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
    grep -aq "PFGKREEL scene .* frames" "$LOG" && break
    echo "  nothing filmed, retrying"
  done
  python -I "$REPO/Tools/pipeline/gkreel_gifs.py" "$SHOTS" "$LOG" "$OUT" "$*"
  [ -n "$KEEP" ] || rm -f "$SHOTS"/gkr_*.png
  s=$((s + n))
done
echo "reel done $(date +%H:%M:%S)"
