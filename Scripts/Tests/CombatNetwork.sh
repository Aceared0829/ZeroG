#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the directory containing Engine/}"
mkdir -p Saved/CombatAudit
out=$(mktemp -d "$PWD/Saved/CombatAudit/network-XXXXXX")
echo "$out"
port=${COMBAT_TEST_PORT:-17983}
extra=()
if [[ ${1:-} == natural ]]; then extra+=(-CombatNaturalWindow); fi
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
    grep -h COMBATNET "$out"/*.log || true
}
trap cleanup EXIT
launch() {
    local role=$1 url=$2
    shift 2
    timeout -k 8s 240s "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PWD/ZeroG.uproject" "$url" \
        -game "${extra[@]}" -NullRHI -nosound -NoSplash -NoSaveConfig -unattended -nop4 -NoLiveCoding -NoSteam \
        -LogCmds="LogZeroGCombo Verbose" -multihome=127.0.0.1 -CombatNetDir="$out" -ExecCmds="t.MaxFPS 60,ZeroG.TestCombatNetwork" \
        -ModelContextProtocolPort=$((port+1+${#pids[@]})) -abslog="$out/$role.log" "$@" >"$out/$role.out" 2>&1 &
    pids+=("$!")
}
launch server '/Game/ZeroG/Maps/Main/MainMap?listen' -port="$port"
for ((i=0;i<200;i++)); do
    if grep -qi "IpNetDriver listening on port $port" "$out/server.log" 2>/dev/null; then break; fi
    kill -0 "${pids[0]}"
    sleep 0.5
done
grep -qi "IpNetDriver listening on port $port" "$out/server.log"
launch player "127.0.0.1:$port" -PktLag="${COMBAT_TEST_LAG:-20}"
for role in server player; do
    wait -n
    if grep -E 'COMBATNET FAIL|Fatal error|LogScript: Error:|Accessed None' "$out"/*.log; then exit 1; fi
done
for role in server player; do
    grep -q 'COMBATNET PASS' "$out/$role.log"
    for swing in 1 2; do
        grep -q "COMBATNET swing=$swing .*drops=$swing reports=$swing" "$out/server.log"
        grep -q "COMBATNET swing=$swing replicated=" "$out/player.log"
    done
done
for swing in 1 2; do
    key=$(sed -n "s/.*COMBATNET swing=$swing activation=\([0-9]*\) first=.*/\1/p" "$out/server.log")
    [[ "$key" =~ ^[1-9][0-9]*$ ]]
    grep -Eq "COMBATNET send swing=$swing activation=$key([^0-9]|$)" "$out/player.log"
    if [[ $swing == 1 ]]; then
        grep -Eq "Duplicate TargetData hit key=$key segment=1([^0-9]|$)" "$out/server.log"
    fi
done
