"""Check and print the PAL CIA timing report from the sound disk."""
import argparse
import re
from pathlib import Path

import convert

E_CLOCK_TO_CYCLES = 10
MEAN_LIMIT = 4250
WORST_LIMIT = 11349


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    text = args.report.read_text(encoding="utf-8")
    rows = [tuple(map(int, row)) for row in re.findall(r"^sound (\d+) (\d+) (\d+) (\d+)$", text, re.M)]
    tunes, _ = convert.inputs()
    assert len(rows) == len(tunes) and "of the Amiga in" in text, text
    calibration = re.search(r"^timer calibration (\d+)$", text, re.M)
    if not calibration or not 990 <= int(calibration[1]) <= 1040:
        raise SystemExit("unexpected CIA-A count for 10,004 cycles: " + (calibration[1] if calibration else "missing"))
    failures = []
    for expected, ((name, tune), (index, frames, total, worst)) in enumerate(zip(tunes, rows)):
        count = tune.speed * tune.rows * len(tune.play) + (60 if tune.once else tune.speed * tune.rows)
        assert index == expected and frames == count and 0 < total <= worst * frames, (name, rows)
        mean = total * E_CLOCK_TO_CYCLES / frames
        maximum = worst * E_CLOCK_TO_CYCLES
        print(f"{name:16s} {frames:5d} frames  {mean:7.1f} mean  {maximum:5d} worst")
        if mean > MEAN_LIMIT or maximum > WORST_LIMIT:
            failures.append(name)
    if failures:
        raise SystemExit("cycle budget exceeded: " + ", ".join(failures))


if __name__ == "__main__":
    main()
