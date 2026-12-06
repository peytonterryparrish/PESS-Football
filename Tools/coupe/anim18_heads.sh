#!/bin/bash
# v0.18 anim-new: the head data of the anim18 twins (Tools/coupe/anim18_atlas.py), the rounds of heads_rounds.sh on them:
#   bash Tools/coupe/anim18_heads.sh <twin> ...   (run heads.py anchors <twin> once first)
# Each round heads.py all (the twin's own drawings are finalized, its role's keep their anchors), then heads_checks.py
# --snap (the last round --drop); then the final heads.py all. One set per process at a time (the atlases are large).
# NS=<rounds> (default 3).
cd "$(dirname "$0")/../.." || exit 1
NS=${NS:-3}; OUT="Saved/heads_rounds"; mkdir -p "$OUT"
T="$*"
SHOW="drawings\|moved\|double\|with its\|ops on\|Error"
for r in $T; do rm -f "ArtWork/heads/heads_drop_$r.json" "ArtWork/heads/heads_snap_$r.json"; done
R=0
while [ $R -le "$NS" ]; do
  echo "== round $R $(date +%H:%M:%S)"
  for r in $T; do python -I Tools/coupe/heads.py all "$r" 2>&1 | grep "$SHOW"; done
  FLAG="--snap"; [ $R = "$NS" ] && FLAG="--drop"
  for r in $T; do
    python -I Tools/coupe/heads_checks.py --roles "$r" $FLAG --out "$OUT/anim18_${r}_r$R.json" > "$OUT/anim18_${r}_r$R.log" 2>&1
    grep "snap:\|drop:\|Error" "$OUT/anim18_${r}_r$R.log" | sed "s/^/$r /"
  done
  R=$((R + 1))
done
echo "== last $(date +%H:%M:%S)"
for r in $T; do python -I Tools/coupe/heads.py all "$r" 2>&1 | grep "$SHOW"; done
echo "done $(date +%H:%M:%S)"
