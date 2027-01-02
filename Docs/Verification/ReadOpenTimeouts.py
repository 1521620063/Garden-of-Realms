"""Read final OPEN timeout snapshots from baseline or replay reports and sibling Logs.

Only age two with opening logistics research is supported. Distances use the
logged whole centimetres. Empty queues allow automatic fire. ReadyU08 measures
health alone. Population excludes production reservations.
"""
import argparse
import csv
import hashlib
from pathlib import Path
import re

import CheckBalance as audit
from CheckBalance import require


FIELDS = 'Run RunId Seat Spawn Faction CoreHP Units Population WoundedIdleHome ReadyU08 B06 B07 Balance LastHit'.split()
BOUNDED_FIELDS = ' '.join(FIELDS).replace('WoundedIdleHome', 'WoundedIdleHomeMin WoundedIdleHomeMax').split()
REPLAY_FIELDS = 'Run Baseline Replay Result Steps SameExceptSeconds BaselineSHA256 ReplaySHA256'.split()
DISCIPLES = {'TAI_U03', 'TAI_U04', 'TAI_U05', 'TAI_U06', 'TAI_U07', 'TAI_U10', 'TAI_U12'}
POSITION = re.compile(r'Q03 positions (\S+) step=([1-9]\d*) seat=(0|[1-9]\d*)(?: (.+))?')
ENTITY = re.compile(r'([1-9]\d*):([A-Z]{3}_[BU]\d\d):([1-9]\d*):(-?\d+):(-?\d+):(-|\d+:\d+:-?\d+:-?\d+)')


def read_log(path, batch, plan):
    messages = []
    positions = {}
    with path.open(encoding='utf-8-sig') as stream:
        for line in stream:
            if 'LogAutomationController: Q03 ' in line:
                messages.append(line.partition('LogAutomationController: ')[2].strip())
            if 'LogTemp: Display: Q03 positions ' not in line:
                continue
            match = POSITION.fullmatch(line.partition('LogTemp: Display: ')[2].strip())
            require(match, f'{path} malformed snapshot')
            key, step, seat, body = match.groups()
            require(key in batch and int(step) <= int(batch[key][0]['Steps']) and int(seat) < len(batch[key][1]),
                    f'{path} unexpected {key} step {step} seat {seat}')
            if int(step) == audit.LIMIT:
                require((key, seat) not in positions, f'{path} duplicate {key} seat {seat}')
                positions[key, seat] = body or ''
    require(audit.parse(messages, plan) == batch, f'{path} report mismatch')
    return positions


def load_buildings():
    with audit.MATRIX.with_name('Buildings.csv').open(encoding='utf-8-sig', newline='') as stream:
        return {r['BuildingId'] for r in csv.DictReader(stream)}


def max_health(kind, base):
    # RealmCultivation::IsDisciple allows up to two ranks. The log omits rank.
    return (base * 12 + 5) // 10 if kind in DISCIPLES else base


def read_entities(body, faction, units, building_ids, seen, tag):
    """Validate a live seat. Share seen between seats of the same sampled step."""
    buildings = set()
    troops = []
    core = None
    for token in body.split('|'):
        match = ENTITY.fullmatch(token)
        require(match, f'{tag} malformed entity {token}')
        ident, kind, hp, x, y, order = match.groups()
        require(ident not in seen and kind.startswith(faction + '_'), f'{tag} duplicate or foreign entity {token}')
        seen.add(ident)
        if kind.endswith('_B01'):
            require(core is None, f'{tag} duplicate core')
            core = int(x), int(y), int(hp)
        elif kind[4] == 'B':
            require(kind in building_ids, f'{tag} unknown building {kind}')
            buildings.add(kind)
        else:
            require(kind in units, f'{tag} unknown unit {kind}')
            require(int(hp) <= max_health(kind, units[kind][0]), f'{tag} impossible health {kind}')
            troops.append((kind, int(hp), int(x), int(y), order))
    require(core is not None, f'{tag} missing core')
    return core, troops, buildings


def summarize(seat, body, units, building_ids, seen, *, wounded_bounds=False):
    faction = seat['Faction']
    tag = f"{seat['Run']} seat {seat['Seat']}"
    require(seat['Age'] == '2' and set(seat['TechIds'].split('|')) <= {'-', faction + '_T01', faction + '_T02'},
            f'{tag} unsupported age or research')
    core, troops, buildings = read_entities(body, faction, units, building_ids, seen, tag)
    require(core[2] == int(seat['CoreHP']), f'{tag} core mismatch')
    require(len(troops) == 3 + int(seat['Produced']) - int(seat['UnitsLost']), f'{tag} inconsistent unit count')
    population = wounded = possible = guns = 0
    for kind, hp, x, y, order in troops:
        base, slots = units[kind]
        population += slots
        upper = max_health(kind, base)
        if order == '-' and (x - core[0]) ** 2 + (y - core[1]) ** 2 < 1250 ** 2:
            require(wounded_bounds or not 3 * base <= 10 * hp < 3 * upper, f'{tag} missing rank changes threshold for {kind}')
            wounded += 10 * hp < 3 * base
            possible += 10 * hp < 3 * upper
        guns += kind.endswith('_U08') and 10 * hp >= 3 * base
    counts = (dict(WoundedIdleHomeMin=wounded, WoundedIdleHomeMax=possible) if wounded_bounds
              else dict(WoundedIdleHome=wounded))
    return dict(Units=len(troops), Population=population, ReadyU08=guns,
                B06=int(faction + '_B06' in buildings), B07=int(faction + '_B07' in buildings), **counts)


def read_timeouts(folders, *, wounded_bounds):
    plan = audit.schedule()
    runs, sources = audit.collect(folders, plan)
    audit.audit(runs, plan)
    require(len(set(sources.values())) == len(folders), 'ambiguous report names')
    with audit.MATRIX.with_name('Units.csv').open(encoding='utf-8-sig', newline='') as stream:
        units = {r['UnitId']: (int(r['Health']), int(r['Population'])) for r in csv.DictReader(stream)}
    building_ids = load_buildings()
    rows = []
    finals = {}
    for folder in folders:
        batch = {k: runs[k] for k in runs if sources[k] == folder.name}
        positions = read_log(folder.parent / 'Logs' / (folder.name + '.log'), batch, plan)
        for key, (game, seats) in batch.items():
            if game['Result'] != 'Timeout':
                continue
            seen = set()
            for seat in seats:
                body = positions.get((key, seat['Seat']))
                require(body is not None and bool(body) == (seat['Status'] == 'Alive'),
                        f"{key} missing or inconsistent final snapshot for seat {seat['Seat']}")
                finals[key, seat['Seat']] = body
                if body:
                    row = {k: seat[k] for k in FIELDS if k in seat}
                    snapshot = summarize(seat, body, units, building_ids, seen, wounded_bounds=wounded_bounds)
                    rows.append(dict(row, RunId=folder.name, **snapshot))
    return runs, sources, finals, rows


def export(folders, out, *, wounded_bounds=False):
    _, _, _, rows = read_timeouts(folders, wounded_bounds=wounded_bounds)
    with out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=BOUNDED_FIELDS if wounded_bounds else FIELDS, lineterminator='\n')
        writer.writeheader()
        writer.writerows(sorted(rows, key=lambda r: (r['Run'], r['Seat'])))


def verify_replays(baseline, replays, out):
    """Require exactly one independent repeat per timeout in the supplied baseline."""
    folders = [*baseline, *replays]
    require(len({p.name.casefold() for p in folders}) == len(folders), 'ambiguous or reused report names')

    def fingerprints():
        return {p.name: (hashlib.sha256((p / 'index.json').read_bytes()).hexdigest(),
                         hashlib.sha256((p.parent / 'Logs' / (p.name + '.log')).read_bytes()).digest())
                for p in folders}

    hashes = fingerprints()
    runs, sources, finals, _ = read_timeouts(baseline, wounded_bounds=True)
    repeats, again, snapshots, _ = read_timeouts(replays, wounded_bounds=True)
    keys = {key for key, (game, _) in runs.items() if game['Result'] == 'Timeout'}
    require(keys and keys == repeats.keys(), 'replay keys must match baseline timeouts')
    rows = []
    for key in sorted(keys):
        game, seats = runs[key]
        repeat, roster = repeats[key]
        for field in audit.GAME:
            if field != 'Seconds':
                require(game[field] == repeat[field], f'{key} replay changed {field}')
        for seat, other in zip(seats, roster, strict=True):
            index = seat['Seat']
            require(seat == other, f'{key} changed seat {index}')
            require(finals[key, index] == snapshots[key, index], f'{key} changed final snapshot for seat {index}')
        rows.append([key, sources[key], again[key], game['Result'], game['Steps'], 'yes',
                     hashes[sources[key]][0], hashes[again[key]][0]])
    require(len({report for report, _ in hashes.values()}) == len(folders), 'reused report content')
    require(hashes == fingerprints(), 'report or log changed while verifying replays')
    with out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(REPLAY_FIELDS)
        writer.writerows(rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--wounded-bounds', action='store_true',
                      help='Report minimum and maximum wounded counts when disciple ranks are not logged')
    mode.add_argument('--replays', nargs='+', type=Path,
                      help='Verify timeout repeats against the supplied reports and write Replays.csv')
    args = parser.parse_args()
    if args.replays:
        verify_replays(args.reports, args.replays, args.out)
    else:
        export(args.reports, args.out, wounded_bounds=args.wounded_bounds)
