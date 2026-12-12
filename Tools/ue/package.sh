#!/bin/bash
# Package a Windows build: build + cook + stage + pak/iostore, then zip.
#   Tools/ue/package.sh <version> [Shipping|Development]
# PF_NOBUILD=1: the exe was linked already (another project holds the one-build-at-a-time lock)
# Output: D:/PIXFootball/Builds/ProperFootball_v<version>_Windows (+ .zip). Logs: Saved/Logs/package_<version>.log
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
UAT="/d/Epic Games/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat"
VERSION="${1:?version}"
CONFIG="${2:-Shipping}"
OUT="/c/PFBuild/Builds/ProperFootball_v${VERSION}_Windows"
LOG="$REPO/Saved/Logs/package_${VERSION}.log"
mkdir -p "$REPO/Saved/Logs" "$(dirname "$OUT")"
sed -i "s/^ProjectVersion=.*/ProjectVersion=$VERSION/" "$REPO/Config/DefaultGame.ini"
rm -rf "$OUT" "$OUT.staging"
ARGS=(BuildCookRun "-project=$(cygpath -w "$REPO/ProperFootball.uproject")" -noP4 -platform=Win64 "-clientconfig=$CONFIG" -utf8output -unattended
      $([ -n "${PF_NOBUILD:-}" ] && echo -skipbuild || echo -build) -nocompileeditor -cook -stage -pak -iostore -compressed -prereqs "-stagingdirectory=$(cygpath -w "$OUT.staging")" -nodebuginfo)
mkdir -p "$REPO/Saved/tmp"; export TMP="$(cygpath -w "$REPO/Saved/tmp")"; export TEMP="$TMP"; T0=$(date +%s)
while true; do
    bash "$REPO/Tools/ue/sync_buildid.sh" > /dev/null   # another project may have rebuilt the shared engine: the cook would refuse our module
    MSYS2_ARG_CONV_EXCL="*" timeout 18000 "$UAT" "${ARGS[@]}" > "$LOG" 2>&1
    RC=$?
    if [ $RC -ne 0 ] && grep -a -q -E "ConflictingInstance|conflicting instance of AutomationTool" "$LOG" && [ $(( $(date +%s) - T0 )) -lt 14400 ]; then echo "UBT busy, retrying in 60 s"; sleep 60; continue; fi
    break
done
echo "UAT exit $RC ($(( $(date +%s) - T0 )) s)"
grep -a -E "Error:|error C|BUILD FAILED|BUILD SUCCESSFUL|AutomationTool exiting" "$LOG" | tail -8
[ $RC -ne 0 ] && exit $RC
mv "$OUT.staging/Windows" "$OUT" && rm -rf "$OUT.staging"
# v0.11 modding: the guide beside the exe, and an empty Mods folder (the game reads <exe dir>/Mods) with examples it never reads
cp "$REPO/MODDING.md" "$OUT/MODDING.md"
mkdir -p "$OUT/Mods/_examples"
cp -r "$REPO/docs/mod_examples/." "$OUT/Mods/_examples/"
printf 'The easy way is EDITOR in the main menu. By hand: coupe98.json (pictures in Images\\\\), Nations\\\\, Portraits\\\\, or the club files (clubs.json, leagues.json, Badges\\, Leagues\\, Squads\\). See ..\\MODDING.md.\r\nThe _examples folder is never read: copy what you want out of it.\r\n' > "$OUT/Mods/README.txt"
# v0.19.3: the looks that wait for the owner's yes are off; this second start file turns them all on (-pfnewlook)
printf '@echo off\r\nrem The same game with every new look that is still waiting for a yes or a no.\r\nstart "" "%%~dp0ProperFootball.exe" -pfnewlook\r\n' > "$OUT/Play with the NEW LOOKS.bat"
du -sh "$OUT"
(cd "$(dirname "$OUT")" && rm -f "$(basename "$OUT").zip" && powershell.exe -NoProfile -Command "Compress-Archive -Path '$(cygpath -w "$OUT")\\*' -DestinationPath '$(cygpath -w "$OUT").zip' -CompressionLevel Optimal")
ls -la "$OUT.zip"
