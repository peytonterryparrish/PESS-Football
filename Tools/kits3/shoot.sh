#!/bin/bash
# v0.18 kits: a rendered off-screen run (no window): shoot.sh <name> <game args...>. Log: Saved/Logs/shoot_<name>.log.
# Screenshots land in Saved/Screenshots/WindowsEditor (menu shots, kit shots, match shots).
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
NAME="$1"; shift
LOG="$REPO/Saved/Logs/shoot_$NAME.log"
mkdir -p "$REPO/Saved/Logs"
timeout ${PF_TIMEOUT:-900} "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -ResX=1920 -ResY=1080 -unattended -nosplash -NoSound "$@" -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1
echo "$NAME exit $?"
grep -a "Fatal\|PF kits\|PFKITSHOT" "$LOG" | tail -8
