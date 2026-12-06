#!/bin/bash
# v0.18 anim-new board films (off screen, never a window): one reel run, its frames moved to <out>.
#   bash Tools/coupe/anim18_film.sh <out_dir> <reel args...>
# e.g. dribble:  bash Tools/coupe/anim18_film.sh Saved/anim18/drib_a -pfreel -pfreeldirs -pfdribble2=a
#      throw:    bash Tools/coupe/anim18_film.sh Saved/anim18/throw_a -pfgkreelonly=gk_throw -pfgkthrow2=a
#      get-up:   bash Tools/coupe/anim18_film.sh Saved/anim18/getball_a -pfgkreelheld -pfgkgetball=a
# Always: the close camera at 4x (-pfreelzoomb=4) and camera C (the match camera's zoom on the same spot, -pfreelcamc),
# Brazil at home to Italy (kits recoloured, heads and looks on). Then Tools/coupe/anim18_board.py makes the side-by-sides.
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$1"; shift
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
mkdir -p "$REPO/Saved/Logs" "$OUT" "$SHOTS"
LOG="$REPO/Saved/Logs/anim18_film_$(basename "$OUT").log"
for try in 1 2; do
  rm -f "$SHOTS"/gkr_*.png
  echo "$(basename "$OUT") $(date +%H:%M:%S) try $try"
  timeout 1800 "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -ResX=1920 -ResY=1080 -unattended -nosplash -NoSound \
    -pfmatch -pfwatch -pfgkreel -pfreelzoomb=4 -pfreelcamc -pfhome=brazil -pfaway=italy "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
  grep -aq "PFGKREEL scene .* frames" "$LOG" && break
  echo "  nothing filmed, retrying"
done
rm -f "$OUT"/gkr_*.png
mv "$SHOTS"/gkr_*.png "$OUT"/ 2>/dev/null
cp "$LOG" "$OUT/reel.log"
echo "$(basename "$OUT") done $(date +%H:%M:%S): $(ls "$OUT" | grep -c png) frames, $(grep -ac 'PFGKREEL scene .* frames' "$LOG") scenes"
