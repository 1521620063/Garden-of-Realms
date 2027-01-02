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
from ReadOpenTimeouts import DISCIPLES, ENTITY, POSITION, read_log


FIELDS = 'Run RunId Step Seat Faction WoundedIdleHome DistinctSites Stacked LargestGroup'.split()
INTERVAL = 12000


def idle_units(body, faction, units, tag):
    seen = set()
    core = None
    idle = []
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
            require(kind in units, f'{tag} invalid unit {token}')
            base, movement = units[kind]
            upper = (base * 12 + 5) // 10 if kind in DISCIPLES else base
            require(int(hp) <= upper, f'{tag} invalid health {token}')
            if order == '-':
                idle.append((kind, int(hp), base, movement, int(x), int(y)))
    require(core is not None, f'{tag} missing core')
    return core, idle


def groups(core, idle):
    sites = Counter((x, y) for _, hp, base, _, x, y in idle
                    if hp * 10 < base * 3 and (x - core[0]) ** 2 + (y - core[1]) ** 2 < 1250 ** 2)
    return sum(sites.values()), len(sites), sum(n for n in sites.values() if n > 1), max(sites.values(), default=0)


def snapshots(path, batch, plan, units, factions, measure):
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
            if alive and faction in factions:
                require(set(seat['TechIds'].split('|')) <= {'-', faction + '_T01', faction + '_T02'},
                        f'{tag} unsupported research')
                core, idle = idle_units(body, faction, units, tag)
                yield key, path.stem, step, index, faction, *measure(core, idle)
    require(not expected, f'{path} missing {len(expected)} snapshots, use -RealmBalanceTrace')


def export_snapshots(folders, out, fields, factions, measure):
    plan = audit.schedule()
    runs, sources = audit.collect(folders, plan)
    audit.audit(runs, plan)
    require(len(set(sources.values())) == len(folders), 'ambiguous report names')
    with audit.MATRIX.with_name('Units.csv').open(encoding='utf-8-sig', newline='') as stream:
        units = {r['UnitId']: (int(r['Health']), r['Movement']) for r in csv.DictReader(stream)}
    rows = []
    for folder in folders:
        batch = {key: run for key, run in runs.items() if sources[key] == folder.name}
        rows.extend(snapshots(folder.parent / 'Logs' / (folder.name + '.log'), batch, plan, units, factions, measure))
    with out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(fields)
        writer.writerows(sorted(rows))


def export(folders, out):
    export_snapshots(folders, out, FIELDS, ('FED', 'NGT'), groups)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    export(args.reports, args.out)
