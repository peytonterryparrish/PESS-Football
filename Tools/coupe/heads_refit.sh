#!/bin/bash
# v0.18 anim-fix: the head data again with heads.py refit (the drawings whose erase left the drawn hair, or that pasted the
# head beside the body, matched again on the drawn head alone), from the repo root:
#   bash Tools/coupe/heads_refit.sh player|keeper|keeper-ship|keeper-rest
# One pass of heads_rounds.sh's "one" (finalize, the -pfgkdive2 sets, write, the -pfgkmoves sets) with the committed snap
# and drop files: no new snap rounds (the refit drawings take no snap). keeper = keeper-ship then keeper-rest: the chain of
# the four sets the game ships (keeper_{,back_}gkhold_{a,c}_gkdive2_moves2), then the other switch combinations' sets.
# Then heads_hairleft.py counts what is left. HEADS_WORKERS (default 4) caps heads.py's worker processes: each holds
# about 1.5 GB, and other work runs on this PC.
cd "$(dirname "$0")/../.." || exit 1
export HEADS_WORKERS=${HEADS_WORKERS:-4}
PAT="refit\|drawings\|double\|with its\|ops on\|Error\|Traceback"
run() { echo "-- $1 $(date +%H:%M:%S)"; shift; [ -n "$*" ] && python -I Tools/coupe/heads.py "$@" 2>&1 | grep "$PAT"; }
FIN="keeper keeper_back keeper_gkhold_a keeper_back_gkhold_a keeper_gkhold_c keeper_back_gkhold_c"
DIVE_S="keeper_gkhold_a_gkdive2 keeper_back_gkhold_a_gkdive2 keeper_gkhold_c_gkdive2 keeper_back_gkhold_c_gkdive2"
M2_S="keeper_gkhold_a_gkdive2_moves2 keeper_back_gkhold_a_gkdive2_moves2 keeper_gkhold_c_gkdive2_moves2 keeper_back_gkhold_c_gkdive2_moves2"
DIVE_R="keeper_gkdive2 keeper_back_gkdive2"
M2_R="keeper_moves2 keeper_back_moves2 keeper_gkhold_a_moves2 keeper_back_gkhold_a_moves2 keeper_gkhold_c_moves2 keeper_back_gkhold_c_moves2 keeper_gkdive2_moves2 keeper_back_gkdive2_moves2"
echo "== $1 $(date +%H:%M:%S) workers $HEADS_WORKERS"
case "$1" in
  player) run finalize finalize player; run write write player; R="player";;
  keeper-ship) run finalize finalize $FIN; run write write $FIN; run dive all $DIVE_S; run moves2 all $M2_S; R="$FIN $DIVE_S $M2_S";;
  keeper-rest) run dive all $DIVE_R; run moves2 all $M2_R; R="$DIVE_R $M2_R";;
  keeper) bash "$0" keeper-ship; bash "$0" keeper-rest; exit 0;;
esac
python -I Tools/coupe/heads_hairleft.py --roles "$(echo $R | tr ' ' ',')"
echo "done $1 $(date +%H:%M:%S)"
