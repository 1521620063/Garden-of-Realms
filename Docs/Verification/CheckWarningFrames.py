"""Check five-seat PIE warning continuity and report Slate callback intervals."""
import argparse
import re
from pathlib import Path

from CheckFiveUltimates import require, verify


def summarize(intervals):
    require(bool(intervals), "Empty sampling window")
    count = len(intervals)
    slow = sorted(intervals, reverse=True)[:(count + 99) // 100]
    return (f"n={count} mean_fps={count * 1e9 / sum(intervals):.2f} "
            f"low_1pct={len(slow) * 1e9 / sum(slow):.2f} "
            f"max_ms={slow[0] / 1e6:.2f} over_33ms={sum(x > 1e9 / 30 for x in intervals)}")


def read_samples(log):
    counts = re.findall(r"GARDEN warning samples (\d+)", log)
    require(len(counts) == 1, "Missing or duplicate measurement")
    frames = []
    for first, payload in re.findall(r"GARDEN warning frames (\d+) ([^\r\n]+)", log):
        require(int(first) == len(frames) + 1, "Missing or repeated frame batch")
        for row in payload.split():
            duration, elapsed, areas = map(int, row.split(","))
            require(duration > 0 and 0 <= areas <= 4, "Invalid frame sample")
            require(elapsed >= (frames[-1][1] if frames else 0), "Game time went backwards")
            frames.append((duration, elapsed, areas))
    require(frames and len(frames) == int(counts[0]), "Incomplete frame log")
    require(frames[0][1] <= 200_000 and frames[-1][1] >= 14_000_000, "Incomplete cast window")
    return frames


def report(log, third_party=False, siege=False, finish=False):
    outcome = verify(log, third_party, siege, finish)
    frames = read_samples(log)
    # The view refresh follows combat. Allow one simulation step on either side of a transition.
    meteor_end = 8_450_000 if siege or finish else 8_000_000 if third_party else 12_000_000
    ends = (8_000_000, meteor_end, 11_000_000, 12_000_000)
    groups = {"all": [], "warning": [], "impact": [], "cleanup": []}
    for index, (duration, elapsed, areas) in enumerate(frames, 1):
        if elapsed > 50_000:
            minimum = sum(elapsed + 50_000 < end for end in ends)
            maximum = sum(elapsed - 50_000 <= end for end in ends)
            require(minimum <= areas <= maximum,
                    f"Unexpected warning count {areas} on frame {index} at {elapsed} us")
        phase = "warning" if elapsed < 8_000_000 else "impact" if elapsed < 12_000_000 else "cleanup"
        groups[phase].append(duration)
        groups["all"].append(duration)
    return [outcome] + [f"{label} {summarize(values)}" for label, values in groups.items()]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--third-party", action="store_true")
    mode.add_argument("--siege", action="store_true")
    mode.add_argument("--finish", action="store_true")
    args = parser.parse_args()
    try:
        for line in report(args.log.read_text(encoding="utf-8-sig"), args.third_party, args.siege, args.finish):
            print(line)
    except ValueError as error:
        parser.error(str(error))
