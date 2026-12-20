#!/usr/bin/env bash
# Exercise Enhanced Input, GAS, montage windows, weapon traces and cooldowns on MainMap.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the Unreal Engine root containing Engine/}"
mode=()
case "${1:-melee}" in
    melee) ;;
    range) mode=(-WudangRange) ;;
    chain) mode=(-WudangChain) ;;
    swap) mode=(-GreatSwordSwitchTest) ;;
    swap-range) mode=(-GreatSwordSwitchTest -WudangRange) ;;
    *) printf 'Usage: %s [melee|range|chain|swap|swap-range]\n' "$0" >&2; exit 2 ;;
esac
mkdir -p Saved/WudangAudit
out=$(mktemp -d "$PWD/Saved/WudangAudit/keys-XXXXXX")
echo "Wudang test logs: $out"
timeout -k 10s 180s "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/ZeroG.uproject" \
    /Game/ZeroG/Maps/Main/MainMap -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 \
    -NoVSync -NoSplash -NoSaveConfig -unattended -nop4 -NoLiveCoding -Deterministic -FPS=60 \
    -WudangTest "${mode[@]}" -ExecCmds=ZeroG.TestWudang -abslog="$out/game.log" >"$out/launch.log" 2>&1
grep 'WUTEST' "$out/game.log"
if [[ ${1:-melee} == swap || ${1:-melee} == swap-range ]]; then
    grep -q 'WUTEST SWAP PASS damage=2' "$out/game.log"
    exit 0
fi
if [[ ${1:-melee} == chain ]]; then
    grep -q 'WUTEST CHAIN PASS launches=4 damage=4' "$out/game.log"
else
    grep -q 'WUTEST PASS hits=4' "$out/game.log"
fi
for move in Switch Q1 Q2 Special; do
    grep -q "WUTEST damage AM_WuDang_$move " "$out/game.log"
done
