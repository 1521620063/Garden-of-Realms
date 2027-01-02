"""Compare validated OPEN rotations without treating a controller seat as a spawn."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path

import CheckBalance as audit


def compare(runs):
    """Use seat records for controller attribution. A draw or missing leg is not a win."""
    rows = audit.duel_mirrors(runs)
    for row in rows:
        row.update(Controller='-', NoCoreHitA='-', NoCoreHitB='-')
        if row['Pattern'] in ('Draw', 'Timeout', 'Incomplete'):
            continue
        seats = [runs[row[key]][1] for key in ('RunAB', 'RunBA')]
        a, b = [next(s['Seat'] for s in side if s['Status'] == 'Winner') for side in seats]
        row['Controller'] = f'Seat:{a}' if a == b else 'Split'
        for faction, column in zip(row['Pair'].split('/'), ('NoCoreHitA', 'NoCoreHitB'), strict=True):
            row[column] = sum(int(s['FirstCoreHit']) == 0 for side in seats for s in side if s['Faction'] == faction)
    return rows


def select_extras(runs, plan, seed):
    """One representative per complete failed group. The UE driver expands the other starts."""
    if not 11 <= seed <= 2147483647:
        raise ValueError('Use a fresh seed above the duel baseline')
    flagged_pairs = set(audit.audit(runs, plan)['reviewPairs'])
    groups = defaultdict(list)
    for key, order in plan.items():
        group = tuple(c for c in audit.CIVS if c in order)
        groups[group].append(key)
    requests = []
    for group, keys in groups.items():
        if not all(k in runs for k in keys):
            continue
        if len(group) == 2:
            flagged = '/'.join(group) in flagged_pairs
        else:
            flagged = any(runs[k][0]['Result'] == 'Timeout' for k in keys)
        if flagged:
            case = min(key.split('.')[0] for key in keys)
            requests.append(f'{case}.{seed}')
    return requests


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--seed', type=int, default=11)
    args = parser.parse_args()
    plan = audit.schedule()
    runs, _ = audit.collect(args.reports, plan)
    summary = audit.audit(runs, plan)
    rows = compare(runs)
    extra = select_extras(runs, plan, args.seed)
    if extra:
        audit.schedule('+'.join(extra))
    args.out.mkdir(parents=True, exist_ok=False)
    with (args.out / 'ControllerMirrors.csv').open('w', encoding='utf-8', newline='') as f:
        columns = 'Pair Seed RunAB WinnerAB RunBA WinnerBA Pattern Controller NoCoreHitA NoCoreHitB'.split()
        writer = csv.DictWriter(f, fieldnames=columns, lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
    print(f"Observed {len(runs)} of {len(plan)} games, {len(rows)} mirror groups, {summary['timeouts']} timeouts")
    if summary['missing']:
        print('Incomplete baseline. No additional batch issued.')
        return 1
    if extra:
        print('"-RealmBalanceExtra=' + '+'.join(extra) + '"')
    return int(bool(extra))


if __name__ == '__main__':
    raise SystemExit(main())
