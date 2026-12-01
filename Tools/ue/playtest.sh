#!/bin/bash
# v0.10.3 long play test: AI v AI matches back to back (watch mode) with recorded bursts, one run per pair of clubs.
#   bash Tools/ue/playtest.sh <out_dir> <minutes_per_run> <pair> [<pair> ...]     pair = home:away club slugs
# v0.10.5: a pair ending in "+pad" is played with the scripted pad (-pfautopad) on the home side instead of AI v AI,
# so the human side's feel (speed against the AI) gets tested too.
# Per run: <out_dir>/<n>_<home>_<away>/ gets clip_*.gif (2 s bursts, half size), full-size first frames still_*.png
# (for close sprite checks) and the PF log lines (warnings, errors, sim stats). The raw PNG bursts are deleted.
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$1"; MIN="$2"; shift 2
SHOTS="$REPO/Saved/Screenshots/WindowsEditor"
n=0
for pair in "$@"; do
  n=$((n+1)); MODE=-pfwatch; case "$pair" in *+pad) MODE=-pfautopad; pair="${pair%+pad}";; esac; H="${pair%%:*}"; A="${pair##*:}"; D="$OUT/$(printf %02d $n)_${H}_${A}"
  mkdir -p "$D"; rm -f "$SHOTS"/rec_*.png
  echo "run $n $H v $A $(date +%H:%M)"
  for try in 1 2; do
    PF_TIMEOUT=$((MIN*60+120)) bash "$REPO/Tools/ue/run_game.sh" -pfmatch $MODE -pfhome="$H" -pfaway="$A" -pfrecord=25 -pfquitat=$((MIN*60)) $PF_EXTRA > /dev/null
    # v0.10.3: the editor now and then hangs at start-up (5 log lines, nothing recorded) while other heavy jobs run: try once more
    ls "$SHOTS"/rec_*.png > /dev/null 2>&1 && break
    echo "  run $n recorded nothing (start-up hang), retrying"
  done
  grep -a "LogPF\|PFCAM\|Warning\|Error" "$REPO/Saved/Logs/game.log" | grep -v "ZenServer\|stadium3d layer" > "$D/log.txt"
  for f in "$SHOTS"/rec_*_00.png; do [ -e "$f" ] && cp "$f" "$D/still_$(basename "$f" | cut -d_ -f2).png"; done
  python -I "$REPO/Tools/pipeline/rec_gifs.py" "$D" > /dev/null 2>&1
  rm -f "$SHOTS"/rec_*.png
  echo "  done: $(ls "$D"/clip_*.gif 2>/dev/null | wc -l) clips"
done
echo "playtest finished $(date +%H:%M)"
