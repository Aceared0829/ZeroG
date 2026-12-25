"""Check displacement along the approach axis, including the gameplay camera on MainMap."""
import re
import sys
from pathlib import Path


def check(log_path):
    log = log_path.read_text(errors='replace')
    rails = 'TRRAIL ' in log
    prefix = 'TRRAIL' if rails else 'TRPOSE'
    for index in range(8 if rails else 9):
        records = re.findall(rf'{prefix} {index} (.+)', log)
        samples = [list(map(float, row.split())) for row in records]
        if len(samples) < 10 or f'TRVIS {index} landed=1' not in log:
            raise ValueError(f'Trial {index} did not finish or has too few samples')
        worst = []
        if rails:
            if index % 4 and not re.search(rf'TRVIS {index} begin .*Catch_Hurdle', log):
                raise ValueError(f'Trial {index} did not exercise the airborne catch')
            if any(b[0] != a[0] + 1 for a, b in zip(samples, samples[1:])):
                raise ValueError(f'Trial {index} has missing frames')
        for channel in ((1, 3, 5) if rails else (1, 3)):
            peak = samples[0][channel]
            reverse = 0
            for sample in samples:
                peak = max(peak, sample[channel])
                reverse = max(reverse, peak - sample[channel])
            worst.append(reverse)
        view = f' camera={worst[2]:.2f}' if rails else ''
        print(f'Trial {index} max reverse displacement (cm) capsule={worst[0]:.2f} pelvis={worst[1]:.2f}{view}')
        if rails:
            # Catch poses rock the hips back as the hands lift the body. Measure
            # the actual travel and view separately from this local animation.
            if worst[0] > 2 or worst[2] > 2:
                raise ValueError(f'Trial {index} reversed capsule or camera by more than 2 cm')
            if worst[1] > 20 or any(a[3] - b[3] > 3 for a, b in zip(samples, samples[1:])):
                raise ValueError(f'Trial {index} has excessive pelvis reversal')
        elif max(worst) > 12:
            raise ValueError(f'Trial {index} pulled back by more than 12 cm')
    if 'TRVIS PASS' not in log:
        raise ValueError('Missing traversal success marker')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
