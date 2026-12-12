#!/bin/bash
# Headless self test (no window, no rendering): selftest.sh <name> <game args...>, e.g. selftest.sh anim -pfanimtest -pfgkhold
# Log: Saved/Logs/selftest_<name>.log; prints the self-test result lines.
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
NAME="$1"; shift
bash "$REPO/Tools/ue/sync_buildid.sh" > /dev/null
LOG="$REPO/Saved/Logs/selftest_$NAME.log"
mkdir -p "$REPO/Saved/Logs"
mkdir -p "$REPO/Saved/tmp"; export TMP="$(cygpath -w "$REPO/Saved/tmp")"; export TEMP="$TMP"   # its own Build.bat lock: the editor's start-up check waited for other projects' builds
timeout ${PF_TIMEOUT:-1500} "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -nullrhi -Multiprocess -unattended -nosplash -NoSound "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
echo "$NAME exit $?"
grep -a "self test\|failed\|FAIL\|PF gkhold\|Fatal" "$LOG" | grep -v ZenServer | tail -15
