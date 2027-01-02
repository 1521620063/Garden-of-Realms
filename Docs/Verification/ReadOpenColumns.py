"""Export siege columns in OPEN timeouts traced with -RealmBalanceTrace.

Count U08s at or above 30% of base health, including those with orders.
Distances use whole logged centimetres and base range. Each gun counts
once per criterion, regardless of the number of nearby escorts or cores.
"""
import argparse
import csv
from math import dist
from pathlib import Path

from CheckBalance import LIMIT, MATRIX, require
from ReadOpenRetreats import INTERVAL
from ReadOpenTimeouts import POSITION, load_buildings, read_entities, read_timeouts


FIELDS = ('Run Report Step Seat Faction Alive CoreHP ReadyU06 ReadyU08 Away NearU06 '
          'NearEscort InCoreRange ClosestCoreCm').split()
STEPS = range(24000, LIMIT + 1, INTERVAL)


def formation(body, faction, units, buildings, seen, tag):
    core, troops, _ = read_entities(body, faction, units, buildings, seen, tag)
    guns, heavies, escorts = [], [], []
    for kind, hp, x, y, _ in troops:
        base, reach = units[kind]
        if hp * 10 < base * 3:
            continue
        if kind.endswith('_U08'):
            guns.append(((x, y), reach))
        elif kind[4:] in ('U02', 'U03', 'U04', 'U06', 'U07'):
            escorts.append((x, y))
            if kind.endswith('_U06'):
                heavies.append((x, y))
    return core[:2], core[2], guns, heavies, escorts


def columns(path, batch, units):
    expected = {(key, step, seat['Seat']) for key, seats in batch.items() for step in STEPS for seat in seats}
    buildings = load_buildings()
    samples = {}
    seen = {}
    with path.open(encoding='utf-8-sig') as stream:
        for line in stream:
            if 'LogTemp: Display: Q03 positions ' not in line:
                continue
            key, step, index, body = POSITION.fullmatch(line.partition('LogTemp: Display: ')[2].strip()).groups()
            step = int(step)
            if key not in batch or step not in STEPS:
                continue
            tag = f'{key} step {step} seat {index}'
            require((key, step, index) in expected, f'{tag} duplicate snapshot')
            expected.remove((key, step, index))
            seat = batch[key][int(index)]
            alive = seat['Status'] == 'Alive' or step < int(seat['TimePlayed'])
            require(bool(body) == alive, f'{tag} snapshot disagrees with elimination')
            if alive:
                faction = seat['Faction']
                require(set(seat['TechIds'].split('|')) <= {'-', faction + '_T01', faction + '_T02'},
                        f'{tag} unsupported research')
                group = samples.setdefault((key, step), {})
                group[index] = formation(body, faction, units, buildings, seen.setdefault((key, step), set()), tag)
    require(not expected, f'{path} missing {len(expected)} snapshots, use -RealmBalanceTrace')
    for (key, step), group in samples.items():
        for index, (core, hp, guns, heavies, escorts) in group.items():
            enemies = [other[0] for i, other in group.items() if i != index]
            nearest = [min(dist(p, q) for q in enemies) for p, _ in guns]
            yield (key, path.stem, step, index, batch[key][int(index)]['Faction'], len(group), hp,
                   len(heavies), len(guns), sum(dist(p, core) > 9000 for p, _ in guns),
                   sum(any(dist(p, q) <= 4000 for q in heavies) for p, _ in guns),
                   sum(any(dist(p, q) <= 4000 for q in escorts) for p, _ in guns),
                   sum(d <= reach for d, (_, reach) in zip(nearest, guns, strict=True)),
                   round(min(nearest)) if nearest else '-')


def export(folders, out):
    runs, sources, _, _ = read_timeouts(folders, wounded_bounds=True)
    with MATRIX.with_name('Units.csv').open(encoding='utf-8-sig', newline='') as stream:
        units = {r['UnitId']: (int(r['Health']), float(r['RangeM']) * 100) for r in csv.DictReader(stream)}
    rows = []
    for folder in folders:
        batch = {key: seats for key, (game, seats) in runs.items()
                 if game['Result'] == 'Timeout' and sources[key] == folder.name}
        if batch:
            rows.extend(columns(folder.parent / 'Logs' / (folder.name + '.log'), batch, units))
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
