#!/usr/bin/env bash
# Local listen server + predicting client + observing client.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the directory containing Engine/}"
mkdir -p Saved/TraversalAudit
out=$(mktemp -d "$PWD/Saved/TraversalAudit/network-XXXXXX")
echo "$out"
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"
port=${TRAVERSAL_TEST_PORT:-17973}
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT
launch() {
    local name=$1 url=$2
    shift 2
    timeout -k 8s 150s "$editor" "$PWD/ZeroG.uproject" "$url" -game -NullRHI -nosound -NoSplash \
        -NoSaveConfig -unattended -nop4 -NoLiveCoding -NoSteam -multihome=127.0.0.1 \
        -TraversalNetTest -ExecCmds="t.MaxFPS 60,ZeroG.TestTraversalNetwork" \
        -ModelContextProtocolPort=$((port+1+${#pids[@]})) -abslog="$out/$name.log" "$@" >"$out/$name.out" 2>&1 &
    pids+=("$!")
}
await_server() {
    for ((i=0;i<120;i++)); do
        if grep -qi "$1" "$out/server.log" 2>/dev/null; then return 0; fi
        kill -0 "${pids[0]}" || return 1
        sleep 0.5
    done
    return 1
}
launch server '/Game/ZeroG/Maps/Main/MainMap?listen' -port="$port"
await_server "IpNetDriver listening on port $port"
launch player "127.0.0.1:$port" -PktLag=40
await_server "Join succeeded"
launch observer "127.0.0.1:$port" -TraversalObserver
for pid in "${pids[@]}"; do wait "$pid"; done
grep -q 'TRNET rejection restored state' "$out/player.log"
for role in server player observer; do
    grep TRNET "$out/$role.log"
    grep -q 'TRNET PASS' "$out/$role.log"
done
