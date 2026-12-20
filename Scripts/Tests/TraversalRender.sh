#!/usr/bin/env bash
# Capture the real MainMap character from a tracking camera at 20 samples per game second.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the directory containing Engine/}"
mkdir -p Saved/TraversalAudit
out=$(mktemp -d "$PWD/Saved/TraversalAudit/render-XXXXXX")
echo "Traversal frames: $out"
options=()
trials=({00..08})
case "${1:-all}" in
    rails) weapons=(0); options=(-MainMapRails); trials=(01 02 05 06) ;;
    all) weapons=(0 1 2) ;;
    0|1|2) weapons=("$1") ;;
    *) echo "Usage: $0 [all|0|1|2|rails]" >&2; exit 2 ;;
esac
for weapon in "${weapons[@]}"; do
    dir="$out/$weapon"
    mkdir "$dir"
    timeout -k 10s 420s "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/ZeroG.uproject" \
        /Game/ZeroG/Maps/Main/MainMap -game -RenderOffscreen -windowed -ResX=960 -ResY=540 \
        -NoVSync -NoSplash -nosound -NoSaveConfig -unattended -nop4 -NoLiveCoding -Deterministic -FPS=60 \
        "${options[@]}" -TestWeapon="$weapon" -TraversalFrames="$dir" '-ExecCmds=r.MotionBlurQuality 0,ZeroG.TestTraversalRender' \
        -abslog="$dir/game.log" >"$dir/out" 2>&1
    grep TRVIS "$dir/game.log"
    grep -q 'TRVIS PASS' "$dir/game.log"
    python3 Scripts/Tests/CheckTraversalFrames.py "$dir/game.log"
    for trial in "${trials[@]}"; do
        compgen -G "$dir/${trial}_*.png" >/dev/null || exit 1
    done
    ffmpeg -nostdin -v error -framerate 20 -pattern_type glob -i "$dir/*.png" \
        -c:v libx264 -threads 4 -crf 17 -pix_fmt yuv420p -movflags +faststart "$out/$weapon.mp4"
done
