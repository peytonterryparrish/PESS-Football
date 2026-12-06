#!/bin/bash
# v0.18 kitcards: the kit screens for pairs of nations, off screen (no window), each run's shots moved to OUT/<tag>_<a>_<b>/.
#   kitshots.sh OUT TAG "a,b c,d ..." [extra game args...]     e.g. kitshots.sh /scratch/shots fixed "belgium,mexico"
#                                                                    kitshots.sh /scratch/shots now "belgium,mexico" -pfnokits3 -pfnokitcards
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../.." && pwd)"
OUT="$1"; TAG="$2"; PAIRS="$3"; shift 3
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
for P in $PAIRS; do
  D="$OUT/${TAG}_${P/,/_}"; mkdir -p "$D"
  rm -f "$SHOTS"/menu_*.png
  PF_TIMEOUT=400 bash "$HERE/shoot.sh" "kit_${TAG}_${P/,/_}" -pfmenushots -pfmenuonly=friendly,friendly_rows,cup_pick,nation_club,edit_nation,prematch -pfkitnation="$P" "$@"
  mv "$SHOTS"/menu_*.png "$D"/ 2>/dev/null
  ls "$D" | tr '\n' ' '; echo
done
