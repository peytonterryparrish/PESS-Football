#!/bin/bash
# An off-screen match recording: film.sh <out_dir> <home> <away> <seconds> [switches]; default mode AI v AI (-pfwatch), add -pfautopad
# for the scripted pad. Every REC seconds (default 12) a 2 s burst of frames at ~12 fps. Own -userdir, so several can run at once.
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; OUT="$1"; H="$2"; A="$3"; S="$4"; shift 4
mkdir -p "$OUT"; U="$REPO/Saved/SimUser/film_$$"; mkdir -p "$U"; MODE=-pfwatch; case " $* " in *" -pfautopad "*) MODE="";; esac
bash "$REPO/Tools/ue/sync_buildid.sh" > /dev/null
mkdir -p "$REPO/Saved/tmp"; export TMP="$(cygpath -w "$REPO/Saved/tmp")"; export TEMP="$TMP"   # its own Build.bat lock: the editor's start-up check waited for other projects' builds
timeout $((S*3+240)) "/d/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$REPO/ProperFootball.uproject")" -game -RenderOffScreen -ResX=${RX:-1920} -ResY=${RY:-1080} -ForceRes -Multiprocess -unattended -nosplash -NoSound -userdir="$(cygpath -w "$U")" -pfmatch $MODE -pfhome=$H -pfaway=$A -pfrecord=${REC:-12} -pfquitat=$S "$@" -abslog="$(cygpath -w "$(realpath "$OUT")/run.log")" > /dev/null 2>&1
echo "film exit $?"; find "$U" -name '*.png' -exec mv {} "$OUT/" \; ; rm -rf "$U"; ls "$OUT" | wc -l
