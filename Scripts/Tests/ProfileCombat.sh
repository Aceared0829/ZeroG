#!/usr/bin/env bash
# Profile the standalone editor game with a real GPU, including animation and GAS.
set -euo pipefail

cd "$(dirname "$0")/../.."
: "${UE_ROOT:?Set UE_ROOT to the Unreal Engine root containing Engine/}"
bin="$UE_ROOT/Engine/Binaries/Linux"
for app in UnrealEditor UnrealInsights; do
    [[ -x "$bin/$app" ]] || { echo "Missing $bin/$app" >&2; exit 1; }
done

case "${1:-project}" in
    project) commands="" ;;
    reference)
        # Stock Epic settings before the MainMap tuning. Process-local only.
        commands="r.TSR.History.ScreenPercentage 200,r.Lumen.ScreenProbeGather.DownsampleFactor 16,"
        commands+="r.Lumen.ScreenProbeGather.ShortRangeAO.DownsampleFactor 1,r.Lumen.TranslucencyVolume.GridPixelSize 32,"
        commands+="r.Lumen.Reflections.DownsampleFactor 1,r.TranslucencyLightingVolume.Dim 64,r.VolumetricCloud.DistanceToSampleMaxCount 15,"
        ;;
    *) echo "Usage: $0 [project|reference]" >&2; exit 2 ;;
esac

mkdir -p Saved/InsightsAudit
out=$(mktemp -d "$PWD/Saved/InsightsAudit/${1:-project}-XXXXXX")
echo "Profile directory: $out"
timeout -k 10s 180s "$bin/UnrealEditor" "$PWD/ZeroG.uproject" /Game/ZeroG/Maps/Main/MainMap \
    -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -NoVSync -NoSplash -NoSaveConfig \
    -unattended -nop4 -NoLiveCoding -NoScreenMessages -Deterministic -FPS=90 -ZeroGProfile \
    -trace=cpu,frame,gpu,region,bookmark,counters -tracefile="$out/combat.utrace" \
    -ExecCmds="${commands}ZeroG.ProfileCombat" -abslog="$out/game.log" >"$out/launch.log" 2>&1
grep -E 'ZeroGProfile phase=5 .*attacks=[1-9]' "$out/game.log"
grep -q 'ZeroGProfile viewport=X=1920.000 Y=1080.000' "$out/game.log"

cat > "$out/export.rsp" <<RSP
TimingInsights.ExportThreads "$out/threads.csv"
TimingInsights.ExportTimingEvents "$out/{region}-frames.csv" -region=ZG* -threads=*Frames -columns=ThreadName,TimerName,StartTime,EndTime,Duration,Depth
TimingInsights.ExportTimingEvents "$out/{region}-gpu.csv" -region=ZG* -threads=GPU* -columns=ThreadName,TimerName,StartTime,EndTime,Duration,Depth
TimingInsights.ExportTimerStatistics "$out/{region}-gt.csv" -region=ZG* -threads=GameThread
TimingInsights.ExportTimerStatistics "$out/{region}-rt.csv" -region=ZG* -threads=RenderThread*,RHIThread*
TimingInsights.ExportTimerStatistics "$out/{region}-workers.csv" -region=ZG* -threads=*Worker*
RSP

timeout -k 10s 180s "$bin/UnrealInsights" -OpenTraceFile="$out/combat.utrace" -NoUI -AutoQuit \
    -unattended -nosplash -abslog="$out/insights.log" -ExecOnAnalysisCompleteCmd="@=$out/export.rsp" \
    >"$out/export.log" 2>&1
python3 Scripts/Tests/SummarizeCombatTrace.py "$out" | tee "$out/summary.csv"
