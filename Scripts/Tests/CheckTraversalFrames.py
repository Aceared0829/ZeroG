"""Check sampled capsule and retargeted pelvis against the +X traversal test lanes."""
import re
import sys
from pathlib import Path


def check(log_path):
    log = log_path.read_text(errors='replace')
    for index in range(9):
        records = re.findall(rf'TRPOSE {index} (.+)', log)
        samples = [list(map(float, row.split())) for row in records]
        if len(samples) < 10 or f'TRVIS {index} landed=1' not in log:
            raise ValueError(f'Trial {index} did not finish or has too few samples')
        worst = []
        for channel in (1, 3):
            peak = samples[0][channel]
            reverse = 0
            for sample in samples:
                peak = max(peak, sample[channel])
                reverse = max(reverse, peak - sample[channel])
            worst.append(reverse)
        print(f'Trial {index} max reverse displacement (cm) capsule={worst[0]:.2f} pelvis={worst[1]:.2f}')
        # Allow the body to shift back briefly during hand planting. Large reversals
        # mean the montage ran past the ledge before the first warp window.
        if max(worst) > 12:
            raise ValueError(f'Trial {index} pulled back by more than 12 cm')
    if 'TRVIS PASS' not in log:
        raise ValueError('Missing traversal success marker')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
