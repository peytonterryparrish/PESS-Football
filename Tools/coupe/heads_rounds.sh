#!/bin/bash
# v0.17 heads_keepers: the D2 rounds that made the committed head data, from the repo root:
#   bash Tools/coupe/heads_rounds.sh player|keeper [snap rounds, default 3] [fresh]
# Each round: heads.py finalize (+ the -pfgkdive2 sets: all) + write, then heads_checks.py --snap (the neck points move
# back by the measured offsets, ArtWork/heads/heads_snap_<role>.json); the last round --drop (takes that still fail keep
# the drawn head, heads_drop_<role>.json); then the final finalize + write. The drop lists start empty each run; the
# snap files are kept (they add up) unless "fresh". The keeper's checks run in 4 processes at once.
cd "$(dirname "$0")/../.." || exit 1
WHO=$1; NS=${2:-3}; FRESH=$3
if [ "$WHO" = player ]; then
  FIN="player"; DIVE=""; GROUPS_="player"
else
  FIN="keeper keeper_back keeper_gkhold_a keeper_back_gkhold_a keeper_gkhold_c keeper_back_gkhold_c"
  DIVE="keeper_gkdive2 keeper_back_gkdive2 keeper_gkhold_a_gkdive2 keeper_back_gkhold_a_gkdive2 keeper_gkhold_c_gkdive2 keeper_back_gkhold_c_gkdive2"
  GROUPS_="keeper,keeper_back,keeper_gkhold_a,keeper_back_gkhold_a,keeper_gkhold_c,keeper_back_gkhold_c keeper_gkdive2,keeper_back_gkdive2 keeper_gkhold_a_gkdive2,keeper_back_gkhold_a_gkdive2 keeper_gkhold_c_gkdive2,keeper_back_gkhold_c_gkdive2"
fi
OUT="Saved/heads_rounds"; mkdir -p "$OUT"
for r in $FIN $DIVE; do rm -f ArtWork/heads/heads_drop_$r.json; [ "$FRESH" = fresh ] && rm -f ArtWork/heads/heads_snap_$r.json; done
one() {
  python -I Tools/coupe/heads.py finalize $FIN 2>&1 | grep "drawings\|moved"
  [ -n "$DIVE" ] && python -I Tools/coupe/heads.py all $DIVE 2>&1 | grep "drawings\|moved"
  python -I Tools/coupe/heads.py write $FIN 2>&1 | grep "ops on"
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
