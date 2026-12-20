"""Summarize complete game frames exported by Unreal Insights. No third-party dependencies."""
import csv
from pathlib import Path
from statistics import mean, median, quantiles
import sys


def durations(file, thread, timer=None):
    with file.open(encoding="utf-8-sig", newline="") as stream:
        return [float(row["Duration"]) * 1000 for row in csv.DictReader(stream)
                if row["ThreadName"] == thread and (timer is None or row["TimerName"] == timer)]


def summarize(directory, phase):
    # The exporter includes frames that overlap a boundary. Drop the first and last
    # so moving the player between the run and combat sections cannot bias either.
    times = durations(directory / f"{phase}-frames.csv", "Game Frames")[1:-1]
    gpu = durations(directory / f"{phase}-gpu.csv", "GPU0-Graphics0", "Frame")[1:-1]
    if len(times) < 100 or len(gpu) < 100 or min(times) <= 0:
        raise ValueError(f"Incomplete frame or GPU data in {directory} / {phase}")
    pct = quantiles(times, n=100, method="inclusive")
    return (directory.name, phase, len(times), round(1000 / mean(times), 2),
            *(round(n, 3) for n in (mean(times), median(times), pct[94], pct[98], mean(gpu))))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Pass one or more Insights export directories")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("run", "phase", "frames", "fps", "mean_ms", "p50_ms", "p95_ms", "p99_ms", "gpu_graphics_ms"))
    for folder in sys.argv[1:]:
        for region in ("ZGIdle", "ZGMove", "ZGCombat"):
            writer.writerow(summarize(Path(folder), region))
