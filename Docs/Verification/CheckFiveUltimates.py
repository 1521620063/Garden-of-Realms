"""Validate the -RealmFiveUltimatesPIE log for the five-seat BAY test scenario."""
import argparse
import re
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify_mixed(records, start):
    casts = records(r"terrain cast step=(\d+) source=(\d+) ability=(\w+) point=.*? result=(\d+)")
    require([r[2] for r in casts] == ["ARC_A03", "ARC_A04", "ARC_A08"]
            and len({r[1] for r in casts}) == 3 and len({r[0] for r in casts}) == 1
            and all(r[3] == "0" for r in casts) and 79 <= int(casts[0][0]) - start <= 87
            and records(r"terrain paid=(\d+)") == ["9"], "Incorrect terrain orders or cost")
    require(not records("terrain strike"), "Injected terrain strike in live siege")
    peers = records(r"mixed siege phase=(\d+) elapsed=([\d.]+) peers=\[([\d, ]+)\] alive=(\d+)")
    expected = [(1.2, 4, 3, 0, 100), (4, 4, 3, 0, 100), (5, 4, 3, 0, 123), (6.5, 4, 3, 23, 123),
                (9, 2, 1, 0, 100), (11.5, 1, 0, 0, 100), (12.35, 0, 0, 0, 100), (14, 0, 0, 0, 100)]
    require(len(peers) == len(expected), "Incomplete peer samples")
    for i, ((phase, elapsed, pair, alive), (due, *values)) in enumerate(zip(peers, expected)):
        require(int(phase) == i + 7 and due <= float(elapsed) <= due + 0.35
                and list(map(int, pair.split(","))) == values and int(alive) == (5 if i < 4 else 4),
                f"Unexpected peer sample at phase {phase}")


def verify(log, third_party=False, siege=False, finish=False, mixed_siege=False):
    siege = siege or finish or mixed_siege
    third_party = third_party or siege
    def records(pattern):
        return re.findall(r"GARDEN " + pattern, log)

    orders = records(r"warning (\w+)_B12 result=(\d+) skill=(\w+)_A17 step=(\d+) source=(\d+)")
    codes = {"EMR", "FED", "ARC", "TAI", "NGT"}
    require(len(orders) == 5 and {r[0] for r in orders} == codes, "Expected five different ultimates")
    require(all(code == skill and result == "0" for code, result, skill, _, _ in orders), "Order rejected or mismatched")
    require(len({r[3] for r in orders}) == 1 and len({r[4] for r in orders}) == 5, "Cast step or source mismatch")
    start = int(orders[0][3])
    strikes = records(r"intercept seat=4 target=(\d+) due=(\d+) queued=1")
    losses = records(r"eliminated step=(\d+) seat=2 lost=(\d+) remaining=0 alive=4")
    lost_at = 169 if siege else 160
    if siege:
        require(not strikes, "Direct impact injection in live siege")
        orders = records(r"siege order step=(\d+) seat=4 target=(\d+) units=7 result=0 health=6500")
        require(len(orders) == 1 and int(orders[0][0]) == start, "Missing accepted siege order against a full core")
        volleys = records(r"siege volley step=(\d+) target=(\d+) hits=(\d+) health=(\d+)")
        require(len(volleys) == 3 and all(t == orders[0][1] for _, t, _, _ in volleys),
                "Expected three volleys against the selected core")
        require([(int(step) - start, int(hits)) for step, _, hits, _ in volleys] == [(1, 7), (85, 7), (169, 7)],
                "Missing shot or incorrect reload interval")
        require([int(hp) for _, _, _, hp in volleys] == [4365, 2142, 0], "Siege damage or corrosion mismatch")
    elif third_party:
        require(len(strikes) == 1 and int(strikes[0][0]) > 0 and int(strikes[0][1]) == start + 160,
                "Missing third-party core strike at the first impact")
    if third_party:
        require(losses and all(int(lost) == start + lost_at for _, lost in losses), "Incorrect elimination step")
    else:
        require(not strikes and not losses, "Unexpected third-party elimination")
    jobs = records(r"reform death=(\d+) cost=(\d+) duration=(\d+) accelerated=(\d+)")
    require(len(jobs) == 5 and len({r[0] for r in jobs}) == 5, "Expected five distinct soul records")
    require(all(r[1:] == ("54", "50", "1") for r in jobs), "Incorrect accelerated price or duration")
    units = records(r"reformed step=(\d+) new=(\d+)")
    if mixed_siege:
        verify_mixed(records, start)
        # The AI also trains this unit during the 180-second charge.
        units = [row for row in units if int(row[0]) > start]
    require(len({r[1] for r in units}) == 5 and [int(r[0]) - start for r in units] == [50, 100, 150, 200, 250],
            "Expected five sequential deployments at 50-step intervals")
    views = records(r"view step=(\d+) seat=(\d+) attacks=(\d+) healing=(\d+) wards=(\d+) scout=(\d+) "
                    r"jobs=(\d+) stored=(\d+) core=(\d+) funds=(\d+)")
    samples = {}
    for row in views:
        step, seat, attacks, heal, wards, scout, queued, stored, core, funds = map(int, row)
        age = step - start
        require(age >= 0 and seat in range(5), "Unexpected step or seat")
        sample = samples.setdefault(age, {})
        require(seat not in sample, "Duplicate seat snapshot")
        sample[seat] = (core, funds, scout)
        expected = sum(age < end for end in (160, 220, lost_at if third_party else 240))
        require(attacks == expected, f"Incorrect public warnings for seat {seat} at {age}")
        require(heal == int(seat == 0 and age < 240), "Private healing zone mismatch")
        require(bool(wards) == (seat == 0 and 0 < age <= 240), "Private ward mismatch")
        require(stored == int(seat == 4), "Wrong number of unqueued records")
        require(queued == (max(0, 5 - age // 50) if seat == 4 else 0), "Reformation queue mismatch")
        if seat == 0:
            meteors = 1 if third_party else 5
            damage = (1625 if age >= 160 else 0) + 320 * min(meteors, max(0, (age - 140) // 20))
            damage += 380 * min(4, max(0, (age - 140) // 20))
            require(core == 6500 - damage, f"Core damage mismatch at {age}")
        elif siege and seat == 2:
            # Each siege hit rounds 174 x 1.75 up to 305. Corrosion refreshes once per target.
            hits = int(age >= 1) + int(age >= 85)
            ticks = min(6, max(0, (age - 1) // 20))
            require(core == 6500 - hits * 7 * 305 - ticks * 22, f"Incorrect siege damage at {age}")
        elif mixed_siege and seat == 1 and age > 80:
            # Elemental casters are in attack range of the visitor's base.
            require(0 < core <= 6500, "Visitor lost its core")
        else:
            require(core == 6500, "Unexpected damage to another core")
    require(0 in samples and max(samples) >= 250, "Incomplete observation window")
    for age, sample in samples.items():
        alive = {0, 1, 3, 4} if third_party and age >= lost_at else set(range(5))
        require(set(sample) == alive, f"Wrong surviving seats at {age}")
    if third_party:
        require(sorted(int(step) - start for step, _ in losses) == sorted(age for age in samples if age >= lost_at),
                "Missing cleanup confirmation")
    for low, high in [(20, 60), (160, 220), (220, 240), (241, 250)]:
        require(any(low <= age < high for age in samples), f"Missing observation between {low} and {high}")
    require(samples[0][0][2] == 55 and any(s[0][2] == 125 for s in samples.values()), "Scout did not recover")
    last = samples[max(samples)]
    if mixed_siege:
        require(len(samples) == 9, "Expected launch and eight mixed siege observations")
    else:
        # Only idle preview seats receive the same base income.
        require(last[1][1] - last[4][1] - (samples[0][1][1] - samples[0][4][1]) == 270, "Incorrect total debit")
    counts = "4/2/1/0" if third_party else "4/3/2/0"
    if finish:
        attacks = records(r"finish order step=(\d+) seat=4 victim=(\d+) target=(\d+) units=7 result=0 health=(\d+)")
        require(len(attacks) == 3 and len({row[2] for row in attacks}) == 3, "Expected three distinct final targets")
        final_start = start + max(samples)
        require(all(int(row[0]) == final_start for row in attacks), "Final attacks were not simultaneous")
        require({int(v): int(h) for _, v, _, h in attacks} == {0: 3035, 1: 6500, 3: 6500},
                "Wrong surviving cores or health before the final attacks")
        observer = records(r"observer eliminated=(\d+) alive=(\d+) result=(\d+) selected=(\d+)")
        require(observer == [("1", "3", "0", "0")], "Early casualty retained command or got a premature result")
        end = final_start + 169
        summaries = records(r"outcome step=(\d+) winner=(\d+) alive=(\d+) active=(\d+)")
        require(summaries == [(str(end), "4", "1", "0")] * 2, "Wrong winner or simulation did not freeze")
        reports = records(r"report seat=(\d+) time=(\d+) drew=(\d+) lost=(\d+) destroyed=(\d+) produced=(\d+)")
        require(len(reports) == 5 and len({row[0] for row in reports}) == 5, "Missing or duplicate battle report")
        times = [final_start + 85, end, start + lost_at, end, end]
        for row in reports:
            seat, played, drew, lost, destroyed, produced = map(int, row)
            require(seat in range(5) and played == times[seat] and not drew, "Incorrect survival time or false draw")
            require(lost == int(seat != 4) and destroyed == (4 if seat == 4 else 0), "Cleanup counted as combat damage")
            require(produced == (5 if seat == 4 else 0), "Incorrect training count")
        require(len(records("PIE passed, five-seat siege result")) == 1, "Missing local result panel")
    else:
        require(len(records("PIE passed, five seats local areas " + counts)) == 1, "Missing warning sequence")
    require("LogPython: Error" not in log,
            "PIE did not finish cleanly")
    cost = "5 jobs priced at 54" if mixed_siege else "270 crystals"
    return f"Step {start}, {len(views)} snapshots, 5 deployments, {cost}, core {last[0][0]}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--third-party", action="store_true", help="Expect -RealmThirdPartyPIE elimination")
    mode.add_argument("--siege", action="store_true", help="Expect -RealmSiegeInterceptPIE weapon fire")
    mode.add_argument("--mixed-siege", action="store_true", help="Verify two local players, terrain and siege")
    mode.add_argument("--finish", action="store_true", help="Verify -RealmSiegeFinishPIE through the result panel")
    args = parser.parse_args()
    try:
        print(verify(args.log.read_text(encoding="utf-8-sig"), args.third_party, args.siege, args.finish, args.mixed_siege))
    except ValueError as error:
        parser.error(str(error))
