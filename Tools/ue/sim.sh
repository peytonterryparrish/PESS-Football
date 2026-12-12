#!/bin/bash
# AI v AI matches through the real engine, no drawing: sim.sh <name> <matches> [switches], e.g. sim.sh old 60 -pfnobrain19
# Log: Saved/Logs/sim_<name>.log; prints the summary lines. Several can run at once (each has its own log and -userdir).
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; NAME="$1"; N="$2"; shift 2
bash "$REPO/Tools/ue/sync_buildid.sh" > /dev/null   # another project's build can change the engine's id
LOG="$REPO/Saved/Logs/sim_$NAME.log"; mkdir -p "$REPO/Saved/Logs" "$REPO/Saved/SimUser/$NAME"
mkdir -p "$REPO/Saved/tmp"; export TMP="$(cygpath -w "$REPO/Saved/tmp")"; export TEMP="$TMP"   # its own Build.bat lock: the editor's start-up check waited for other projects' builds
timeout ${PF_TIMEOUT:-1500} "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -nullrhi -Multiprocess -unattended -nosplash -NoSound -userdir="$(cygpath -w "$REPO/Saved/SimUser/$NAME")" -pfsimtest=$N "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
echo "== $NAME exit $?"
grep -a "PFDEF\|PFSIM total\|PFSIM home\|PFSIM diag\|PFATTACK sim\|PFSIM passes\|PFSIM laws\|PFSIM goals by\|PFSIM bugpass\|PFSIM keepers\|Fatal\|Assertion" "$LOG" | sed 's/^.*LogPF: Display: //' 
