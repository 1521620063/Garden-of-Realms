"""Export FED and NGT low-health groups from OPEN reports run with -RealmBalanceTrace.

Coordinates are logged whole centimetres. Empty orders allow automatic fire.
Each sampling step counts units independently, including prior survivors.
"""
import argparse
from collections import Counter
import csv
from pathlib import Path

import CheckBalance as audit
from CheckBalance import require
from ReadOpenTimeouts import ENTITY, POSITION, read_log


FIELDS = 'Run RunId Step Seat Faction WoundedIdleHome DistinctSites Stacked LargestGroup'.split()
INTERVAL = 12000


def groups(body, faction, health, tag):
    seen = set()
    core = None
    wounded = []
    for token in body.split('|'):
        match = ENTITY.fullmatch(token)
        require(match, f'{tag} malformed entity {token}')
        ident, kind, hp, x, y, order = match.groups()
        require(ident not in seen and kind.startswith(faction + '_'), f'{tag} duplicate or foreign entity {token}')
        seen.add(ident)
        if kind.endswith('_B01'):
            require(core is None, f'{tag} duplicate core')
            core = int(x), int(y)
        elif kind[4] == 'U':
            require(kind in health and int(hp) <= health[kind], f'{tag} invalid unit or health {token}')
            if order == '-' and int(hp) * 10 < health[kind] * 3:
                wounded.append((int(x), int(y)))
    require(core is not None, f'{tag} missing core')
    sites = Counter((x, y) for x, y in wounded if (x - core[0]) ** 2 + (y - core[1]) ** 2 < 1250 ** 2)
    return sum(sites.values()), len(sites), sum(n for n in sites.values() if n > 1), max(sites.values(), default=0)


def snapshots(path, batch, plan, health):
    # Validate report messages, keys, bounds and snapshot syntax before consuming intermediate steps.
    read_log(path, batch, plan)
    expected = {(key, step, seat['Seat']) for key, (game, seats) in batch.items()
                for step in range(INTERVAL, int(game['Steps']) + 1, INTERVAL) for seat in seats}
    with path.open(encoding='utf-8-sig') as stream:
        for line in stream:
            if 'LogTemp: Display: Q03 positions ' not in line:
                continue
            key, step, index, body = POSITION.fullmatch(line.partition('LogTemp: Display: ')[2].strip()).groups()
            step = int(step)
            tag = f'{key} step {step} seat {index}'
            require((key, step, index) in expected, f'{tag} duplicate or off cadence')
            expected.remove((key, step, index))
            seat = batch[key][1][int(index)]
            alive = step < int(seat['TimePlayed']) or seat['Status'] in ('Winner', 'Alive')
            require(bool(body) == alive, f'{tag} snapshot disagrees with elimination')
            faction = seat['Faction']
            if alive and faction in ('FED', 'NGT'):
                require(set(seat['TechIds'].split('|')) <= {'-', faction + '_T01', faction + '_T02'},
                        f'{tag} unsupported research')
                yield key, path.stem, step, index, faction, *groups(body, faction, health, tag)
    require(not expected, f'{path} missing {len(expected)} snapshots, use -RealmBalanceTrace')


def export(folders, out):
    plan = audit.schedule()
    runs, sources = audit.collect(folders, plan)
    audit.audit(runs, plan)
    require(len(set(sources.values())) == len(folders), 'ambiguous report names')
    with audit.MATRIX.with_name('Units.csv').open(encoding='utf-8-sig', newline='') as stream:
        health = {r['UnitId']: int(r['Health']) for r in csv.DictReader(stream)}
    rows = []
    for folder in folders:
        batch = {key: run for key, run in runs.items() if sources[key] == folder.name}
        rows.extend(snapshots(folder.parent / 'Logs' / (folder.name + '.log'), batch, plan, health))
    with out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(FIELDS)
        writer.writerows(sorted(rows))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    export(args.reports, args.out)
