"""Aggregate repeated benchmark output: min per metric for before/after."""
import re
import sys

LINE = re.compile(r"^(.+?)\s*:\s*([0-9.]+)\s*ms\s*$")


def mins(path):
    best = {}
    with open(path) as f:
        for line in f:
            m = LINE.match(line.strip())
            if not m:
                continue
            label, value = m.group(1), float(m.group(2))
            if label not in best or value < best[label]:
                best[label] = value
    return best


def main():
    before, after = mins(sys.argv[1]), mins(sys.argv[2])
    print(f"{'benchmark':<26}{'before':>10}{'after':>10}{'delta':>10}")
    for label in before:
        if label not in after:
            continue
        b, a = before[label], after[label]
        print(f"{label:<26}{b:>10.4f}{a:>10.4f}{(a - b) / b * 100:>+9.1f}%")


main()
