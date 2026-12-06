#!/bin/bash
# v0.17 heads_keepers: the D2 rounds that made the committed head data, from the repo root:
#   bash Tools/coupe/heads_rounds.sh player|keeper [snap rounds, default 3] [fresh]
# Each round: heads.py finalize (+ the -pfgkdive2 sets: all) + write, then heads_checks.py --snap (the neck points move
# back by the measured offsets, ArtWork/heads/heads_snap_<role>.json); the last round --drop (takes that still fail keep
# the drawn head, heads_drop_<role>.json); then the final finalize + write. The drop lists start empty each run; the
# snap files are kept (they add up) unless "fresh". The keeper's checks run in 6 processes at once.
# v0.17 integration: the keeper's run also does the -pfgkmoves sets (<role>_moves2, after their roles: heads.py all, which
# finalizes their new drawings and takes their role's anchors for the rest; run heads.py anchors on them once first).
cd "$(dirname "$0")/../.." || exit 1
WHO=$1; NS=${2:-3}; FRESH=$3
if [ "$WHO" = player ]; then
  FIN="player"; DIVE=""; M2=""; GROUPS_="player"
else
  FIN="keeper keeper_back keeper_gkhold_a keeper_back_gkhold_a keeper_gkhold_c keeper_back_gkhold_c"
  DIVE="keeper_gkdive2 keeper_back_gkdive2 keeper_gkhold_a_gkdive2 keeper_back_gkhold_a_gkdive2 keeper_gkhold_c_gkdive2 keeper_back_gkhold_c_gkdive2"
  M2="keeper_moves2 keeper_back_moves2 keeper_gkhold_a_moves2 keeper_back_gkhold_a_moves2 keeper_gkhold_c_moves2 keeper_back_gkhold_c_moves2 keeper_gkdive2_moves2 keeper_back_gkdive2_moves2 keeper_gkhold_a_gkdive2_moves2 keeper_back_gkhold_a_gkdive2_moves2 keeper_gkhold_c_gkdive2_moves2 keeper_back_gkhold_c_gkdive2_moves2"
  GROUPS_="keeper,keeper_back,keeper_gkhold_a,keeper_back_gkhold_a,keeper_gkhold_c,keeper_back_gkhold_c keeper_gkdive2,keeper_back_gkdive2 keeper_gkhold_a_gkdive2,keeper_back_gkhold_a_gkdive2 keeper_gkhold_c_gkdive2,keeper_back_gkhold_c_gkdive2 keeper_moves2,keeper_gkhold_a_moves2,keeper_gkhold_c_moves2,keeper_gkdive2_moves2,keeper_gkhold_a_gkdive2_moves2,keeper_gkhold_c_gkdive2_moves2 keeper_back_moves2,keeper_back_gkhold_a_moves2,keeper_back_gkhold_c_moves2,keeper_back_gkdive2_moves2,keeper_back_gkhold_a_gkdive2_moves2,keeper_back_gkhold_c_gkdive2_moves2"
fi
OUT="Saved/heads_rounds"; mkdir -p "$OUT"
for r in $FIN $DIVE $M2; do rm -f ArtWork/heads/heads_drop_$r.json; [ "$FRESH" = fresh ] && rm -f ArtWork/heads/heads_snap_$r.json; done
one() {
  python -I Tools/coupe/heads.py finalize $FIN 2>&1 | grep "drawings\|moved\|double"
  [ -n "$DIVE" ] && python -I Tools/coupe/heads.py all $DIVE 2>&1 | grep "drawings\|moved\|double"
  python -I Tools/coupe/heads.py write $FIN 2>&1 | grep "ops on"
  [ -n "$M2" ] && python -I Tools/coupe/heads.py all $M2 2>&1 | grep "drawings\|moved\|double\|with its"
}
R=0
while [ $R -le $NS ]; do
  echo "== $WHO round $R $(date +%H:%M:%S)"
  one
  FLAG="--snap"; [ $R = $NS ] && FLAG="--drop"
  i=1
  for g in $GROUPS_; do
    python -I Tools/coupe/heads_checks.py --roles $g $FLAG --out $OUT/${WHO}_r${R}_g$i.json > $OUT/${WHO}_r${R}_g$i.log 2>&1 &
    i=$((i + 1))
  done
  wait
  cat $OUT/${WHO}_r${R}_g*.log | grep "snap:\|drop:"
  R=$((R + 1))
done
echo "== $WHO last $(date +%H:%M:%S)"
one
echo "done $WHO $(date +%H:%M:%S)"
