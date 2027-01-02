"""Export idle ground defenders at OPEN guard posts using -RealmBalanceTrace.

Each sample counts U03 through U08 at or above 30% of base health on the
28 posts and in the full 42 m circle. The log omits cultivation rank.
Coordinates are rounded to whole centimetres.
"""
import argparse
from collections import Counter
from pathlib import Path

from CheckBalance import CIVS
from ReadOpenRetreats import export_snapshots


FIELDS = ('Run RunId Step Seat Faction Guards DistinctSites Stacked StackedGroups LargestGroup '
          'DefenseUnits DefenseStacked').split()


def groups(core, idle):
    cx, cy = core
    inward = -1 if cy > 0 else 1
    defense = Counter((x - cx, (y - cy) * inward) for kind, hp, base, movement, x, y in idle
                      if 'U03' <= kind[4:] <= 'U08' and movement != '空' and hp * 10 >= base * 3
                      and (x - cx) ** 2 + (y - cy) ** 2 <= 4200 ** 2)
    sites = [n for (x, y), n in defense.items()
             if x in range(-1050, 1051, 350) and y in (3200, 3450, 3700, 3950)]
    stacks = [n for n in sites if n > 1]
    return (sum(sites), len(sites), sum(stacks), len(stacks), max(sites, default=0),
            sum(defense.values()), sum(n for n in defense.values() if n > 1))


def export(folders, out):
    export_snapshots(folders, out, FIELDS, CIVS, groups)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    export(args.reports, args.out)
