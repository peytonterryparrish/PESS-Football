#!/bin/bash
# v0.17 gkdive2 films, off screen (no window, no input): every distinct keeper dive (front and back sets) to both sides,
# camera B, in parts; each part goes straight to WebP (Tools/pipeline/gkdive2_films.py) and its frames are deleted.
#   bash Tools/ue/gkdive2_film.sh <out_dir> <label> <first_scene> <last_scene> [per_run] [extra game args]
#   label "now": today's dives;  label "d2": add -pfgkdive2 in the extra args
# Then: python -I Tools/pipeline/gkdive2_films.py --sheet <out_dir>
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$1"; LABEL="$2"; FROM="$3"; TO="$4"; PER="${5:-16}"; shift 5 2>/dev/null || shift $#
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
mkdir -p "$REPO/Saved/Logs" "$OUT"
s=$FROM
while [ "$s" -le "$TO" ]; do
  n=$PER; [ $((s + n - 1)) -gt "$TO" ] && n=$((TO - s + 1))
  LOG="$REPO/Saved/Logs/gkdive2_${LABEL}_$(printf %04d $s).log"
  for try in 1 2; do
    rm -f "$SHOTS"/gkr_*.png
    echo "$LABEL scenes $s..$((s + n - 1)) $(date +%H:%M:%S) try $try"
    timeout $((240 + n * 60)) "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -ResX=1920 -ResY=1080 -unattended -nosplash -NoSound \
      -pfmatch -pfwatch -pfgkreel -pfgkreelonly=dive -pfgkreeldistinct -pfgkreelboth -pfgkreelfrom=$s -pfgkreelcount=$n "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
    grep -aq "PFGKREEL scene .* frames" "$LOG" && break
    echo "  nothing filmed, retrying"
  done
  rm -f "$SHOTS"/gkr_*_A_*.png
  python -I "$REPO/Tools/pipeline/gkdive2_films.py" "$SHOTS" "$LOG" "$OUT" "$LABEL"
  [ -n "$KEEP" ] || rm -f "$SHOTS"/gkr_*.png
  s=$((s + n))
done
echo "films done $LABEL $(date +%H:%M:%S)"
