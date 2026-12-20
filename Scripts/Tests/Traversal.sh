#!/usr/bin/env bash
# Run the actual player, Enhanced Input and animation assets without changing MainMap.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the directory containing Engine/}"
mkdir -p Saved/TraversalAudit
out=$(mktemp -d "$PWD/Saved/TraversalAudit/game-XXXXXX")
echo "Traversal logs in $out"
timeout -k 10s 180s "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PWD/ZeroG.uproject" \
    /Game/ZeroG/Maps/Main/MainMap -game -NullRHI -nosound -NoSplash -NoSaveConfig -unattended \
    -nop4 -NoLiveCoding -Deterministic -FPS=60 -TraversalTest "${@}" -ExecCmds=ZeroG.TestTraversal \
    -abslog="$out/game.log" >"$out/launch.log" 2>&1
grep 'TRTEST' "$out/game.log"
grep -q 'TRTEST PASS' "$out/game.log"
