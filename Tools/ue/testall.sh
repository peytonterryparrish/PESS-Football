#!/bin/bash
# Every self-test at once (each with its own -userdir and log), then one table: testall.sh [extra switches]
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$REPO"; bash Tools/ue/sync_buildid.sh > /dev/null
mkdir -p "$REPO/Saved/tmp"; export TMP="$(cygpath -w "$REPO/Saved/tmp")"; export TEMP="$TMP"   # its own Build.bat lock: the editor's start-up check waited for other projects' builds
EXE="/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe"; PRJ="$(cygpath -w "$REPO/ProperFootball.uproject")"
one() { # name, drawing 0/1, switches
  local N=$1 R=$2; shift 2; local L="$REPO/Saved/Logs/selftest_$N.log" U="$REPO/Saved/SimUser/t_$N"; rm -f "$L"; mkdir -p "$U"
  local G="-nullrhi"; [ $R = 1 ] && G="-RenderOffScreen -ResX=1920 -ResY=1080 -ForceRes"
  timeout 1500 "$EXE" "$PRJ" -game $G -Multiprocess -unattended -nosplash -NoSound -userdir="$(cygpath -w "$U")" "$@" -abslog="$(cygpath -w "$L")" > /dev/null 2>&1; echo $? > "$L.exit"; }
mkdir -p Saved/SimUser/t_edits; rm -rf Saved/SimUser/t_edits/*
one anim 0 -pfanimtest "$@" & one round 0 -pfroundtest "$@" & one nation 0 -pfnationtest "$@" & one chem 0 -pfchemtest "$@" &
one ball 0 -pfballtest "$@" & one cup 0 -pfcuptest "$@" & one edit 0 -pfedittest "-pfedits=$(cygpath -w "$REPO/Saved/SimUser/t_edits")" "$@" & wait
one sticker 0 -pfstickertest "$@" & one team 1 -pfteamtest "$@" & one feel 0 -pffeeltest "$@" & one pass 0 -pfpasstest "$@" &
one setpiece 0 -pfsetpiecetest "$@" & one attack 0 -pfattacktest "$@" & one sync 0 -pfsynctest "$@" & one hands 0 -pfhandsofftest "$@" & [ -f Source/ProperFootball/Private/PFTactics.cpp ] && one tactics 0 -pftacticstest "$@" & wait
for n in anim round nation chem ball cup edit sticker team feel pass setpiece attack sync hands tactics; do L=Saved/Logs/selftest_$n.log; [ -f $L ] || continue
  printf "%-9s exit %s  FAIL lines %s  fatal %s  | %s\n" $n "$(cat $L.exit 2>/dev/null)" "$(grep -a -c 'LogPF.*FAIL' $L)" "$(grep -a -c 'Fatal error\|Assertion failed\|appError' $L)" "$(grep -a 'LogPF.*\(self test\|failed\)' $L | tail -1 | sed 's/^.*Display: //' | cut -c1-150)"; done
