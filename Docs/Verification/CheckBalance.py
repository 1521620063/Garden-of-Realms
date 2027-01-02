"""Audit the opt-in OPEN RealmBalance runs in UE Automation index.json reports."""
import argparse
from collections import Counter, defaultdict
import csv
from itertools import permutations
import json
from math import isfinite
from pathlib import Path
import re

CIVS = ('FED', 'ARC', 'TAI', 'EMR', 'NGT')
GAME = 'Run RulesVersion ContentRevision Seats Openings Steps Result Winner Alive Seconds'.split()
SEAT = ('Run Seat Spawn Faction Status TimePlayed CoreHP Income Collected CoreIncome Refunded Balance '
        'Age Studies TechIds Produced UnitCounts UnitsLost BuildingsLost UnitsDestroyed BuildingsDestroyed '
        'FirstHit FirstXcm FirstYcm LastHit Hits FirstCoreHit CoreHits OldRoadEntries FirstTideEntries Orders Rejected').split()
LIMIT = 72000
MATRIX = Path(__file__).resolve().parents[1] / 'Data/TestMatrix.csv'
HEADER = ('CaseId MapId LayoutId SeatCount Combination Spawn0 Spawn1 Spawn2 Spawn3 Spawn4 ConfigStatus '
          'PlannedMatches SeedRange MatchStatus').split()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def schedule(extra=None, *, matrix=MATRIX):
    """Check every OPEN placement, including the 245 without a scheduled match."""
    with matrix.open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.DictReader(stream)
        require(reader.fieldnames == HEADER, 'unexpected matrix columns')
        cases = {}
        for row in reader:
            case = row['CaseId']
            require(None not in row and row['MatchStatus'] is not None, f'incomplete or extra columns in {case}')
            require(case not in cases, f'duplicate matrix case {case}')
            cases[case] = row

    expected = {}
    for n in range(2, 6):
        for index, order in enumerate(permutations(CIVS, n), 1):
            case = f'OPEN_{n}_{index:03}'
            row = cases.pop(case, None)
            require(row is not None, f'missing matrix case {case}')
            group = tuple(c for c in CIVS if c in order)
            require(row['MapId'] == 'OPEN' and row['LayoutId'] == f'OPEN_{n}' and row['SeatCount'] == str(n),
                    f'{case} map or seat count')
            require(row['Combination'] == '|'.join(group)
                    and tuple(row[f'Spawn{i}'] for i in range(5)) == order + ('-',) * (5 - n), f'{case} lineup')
            offset = group.index(order[0])
            rotation = group[offset:] + group[:offset] == order
            count = (10 if n == 2 else 2) if rotation else 0
            require(row['PlannedMatches'] == str(count) and row['SeedRange'] == (f'1-{count}' if count else '-'),
                    f'{case} match count or seed range')
            for seed in range(1, count + 1):
                expected[f'{case}.{seed}'] = order
    require(not cases and len(expected) == 310, f'unexpected matrix cases {sorted(cases)}')
    if extra is None:
        return expected

    # Only scheduled rotations are eligible. A seed request covers the whole group.
    rows = {key.split('.')[0]: order for key, order in expected.items()}
    selected = {}
    for token in extra.split('+'):
        case, _, seed = token.partition('.')
        require(case in rows and re.fullmatch(r'[1-9][0-9]{0,9}', seed)
                and int(seed) <= 2147483647 and token not in expected, f'invalid extra run {token!r}')
        group = set(rows[case])
        for other, order in rows.items():
            if set(order) == group:
                key = f'{other}.{seed}'
                require(key not in selected, f'overlapping extra rotations {token}')
                selected[key] = order
    return selected


def validate(game, seats, plan):
    key = game['Run']
    require(key in plan, f'unknown case or seed {key}')
    order = plan[key]
    n = len(order)
    winner = int(game['Winner'])
    alive = int(game['Alive'])
    steps = int(game['Steps'])
    seconds = float(game['Seconds'])
    require(isfinite(seconds) and seconds > 0 and 0 < steps <= LIMIT, f'{key} duration')
    require(game['Openings'] == '0', f'{key} unexpected tide opening on OPEN')
    require(len(seats) == int(game['Seats']) == n, f'{key} incomplete seats')
    for field in ('Seat', 'Spawn'):
        require(sorted(int(s[field]) for s in seats) == list(range(n)), f'{key} {field}')
    status = Counter(s['Status'] for s in seats)
    if game['Result'] == 'Victory':
        require(0 <= winner < n and alive == 1 and status == {'Winner': 1, 'Out': n - 1}, f'{key} victory')
    elif game['Result'] == 'Draw':
        require(winner == -1 and alive == 0 and status['Draw'] >= 2 and status['Out'] + status['Draw'] == n, f'{key} draw')
    else:
        require(game['Result'] == 'Timeout' and steps == LIMIT and winner == -1 and 2 <= alive <= n
                and status == Counter({'Alive': alive, 'Out': n - alive}), f'{key} timeout')

    for seat in seats:
        tag = f"{key} seat {seat['Seat']}"
        faction = order[int(seat['Spawn'])]
        require(seat['Run'] == key and seat['Faction'] == faction, f'{tag} lineup')
        result = seat['Status']
        require((int(seat['Seat']) == winner) == (result == 'Winner'), f'{tag} winner seat')
        played = int(seat['TimePlayed'])
        require(0 < played <= steps and (result == 'Out' or played == steps), f'{tag} elimination')
        if game['Result'] == 'Draw':
            require((played == steps) == (result == 'Draw'), f'{tag} final draw step')
        require((int(seat['CoreHP']) > 0) == (result in ('Winner', 'Alive')), f'{tag} core')
        fields = {k: int(seat[k]) for k in SEAT if k not in (
            'Run', 'Faction', 'Status', 'TechIds', 'UnitCounts', 'FirstXcm', 'FirstYcm')}
        require(all(x >= 0 for x in fields.values()), f'{tag} negative counter')
        require(fields['Income'] == fields['Collected'] + fields['CoreIncome'], f'{tag} ledger')
        require(result not in ('Draw', 'Out') or fields['BuildingsLost'] >= 1, f'{tag} missing core loss')
        require(fields['UnitsDestroyed'] + fields['BuildingsDestroyed'] <= fields['Hits'], f'{tag} kills without hits')
        require(fields['Hits'] != 1 or fields['FirstHit'] == fields['LastHit'], f'{tag} single hit span')
        require(fields['Orders'] > fields['Rejected'], f'{tag} inactive AI')
        require(fields['OldRoadEntries'] == fields['FirstTideEntries'] == 0, f'{tag} unexpected tide road on OPEN')
        require(all(isfinite(float(seat[k])) for k in ('FirstXcm', 'FirstYcm')), f'{tag} first hit location')
        require(0 <= fields['FirstHit'] <= fields['LastHit'] <= played
                and bool(fields['FirstHit']) == bool(fields['LastHit']) == bool(fields['Hits']), f'{tag} hits')
        require(fields['CoreHits'] <= fields['Hits'] and bool(fields['CoreHits']) == bool(fields['FirstCoreHit'])
                and (not fields['CoreHits'] or fields['FirstHit'] <= fields['FirstCoreHit'] <= fields['LastHit']),
                f'{tag} core hits')
        tech = [] if seat['TechIds'] == '-' else seat['TechIds'].split('|')
        require(1 <= fields['Age'] <= 3 and fields['Studies'] == len(set(tech)) == len(tech)
                and all(re.fullmatch(faction + r'_T(0[1-9]|1[0-2])', t) for t in tech), f'{tag} research')
        counts = {}
        if seat['UnitCounts'] != '-':
            for pair in seat['UnitCounts'].split('|'):
                unit, count = pair.split('=')
                require(re.fullmatch(faction + r'_U(0[1-9]|1[0-5])', unit) and unit not in counts and int(count) > 0,
                        f'{tag} unit {unit}')
                counts[unit] = int(count)
        require(sum(counts.values()) == fields['Produced'], f'{tag} production')
    require(sum(int(s['CoreHits']) for s in seats) >= n - alive, f'{key} missing lethal core hits')
    for kind in ('Units', 'Buildings'):
        require(sum(int(s[kind + 'Destroyed']) - int(s[kind + 'Lost']) for s in seats) == 0, f'{key} {kind} casualties')


def parse(messages, plan):
    games = {}
    by_seat = defaultdict(list)
    for message in messages:
        line = message.removeprefix('LogTemp: ').strip()
        if not line.startswith(('Q03 game,', 'Q03 seat,')):
            continue
        kind, *values = line.split(',')
        if kind == 'Q03 game':
            game = dict(zip(GAME, values, strict=True))
            require(game['Run'] not in games, f"duplicate result {game['Run']}")
            games[game['Run']] = game
        else:
            seat = dict(zip(SEAT, values, strict=True))
            by_seat[seat['Run']].append(seat)
    require(games and games.keys() == by_seat.keys(), 'no reports or orphaned records')
    for key, game in games.items():
        validate(game, by_seat[key], plan)
    return {k: (g, sorted(by_seat[k], key=lambda s: int(s['Seat']))) for k, g in games.items()}


def read_report(folder, plan, *, extra=False):
    report = json.loads((folder / 'index.json').read_text(encoding='utf-8-sig'))
    matches = [test for test in report['tests'] if test['fullTestPath'] == 'GardenOfRealms.RealmBalance.Schedule']
    require(len(matches) == 1 and matches[0]['state'] == 'Success' and not matches[0]['errors']
            and not any(report[k] for k in ('failed', 'notRun', 'inProcess')), f'incomplete report {folder}')
    messages = [x['event']['message'] for x in matches[0]['entries']]
    require(messages.count('Balance rows=75 runs=310 counts=200/60/40/10') == 1, f'schedule missing in {folder}')
    runs = parse(messages, plan)
    markers = [m for m in messages if m.startswith('Balance extra')]
    require(markers == ([f'Balance extra runs={len(runs)}'] if extra else []), f'wrong extra run marker in {folder}')
    return runs


def duel_outcome(game, seats):
    if game['Result'] == 'Victory':
        return next(s['Faction'] for s in seats if s['Status'] == 'Winner')
    return game['Result']


def audit(runs, plan, *, extra=False):
    require(runs and runs.keys() <= plan.keys(), 'invalid or empty batch')
    revisions = {(g['RulesVersion'], g['ContentRevision']) for g, _ in runs.values()}
    require(len(revisions) == 1, 'mixed rules or content revisions')
    outcomes = Counter()
    setups = set()
    reported = set()
    pairs = defaultdict(Counter)
    for key, (game, seats) in runs.items():
        outcomes[game['Result']] += 1
        # Controller shuffles and seeded patrol decisions can produce different levels of diversity.
        case = key.split('.')[0]
        setups.add((case, tuple((s['Seat'], s['Spawn'], s['Faction']) for s in seats)))
        reported.add((case, tuple(game[f] for f in GAME[1:-1]), tuple(tuple(s[f] for f in SEAT[1:]) for s in seats)))
        if len(seats) == 2:
            pair = tuple(sorted(plan[key], key=CIVS.index))
            pairs[pair][duel_outcome(game, seats)] += 1
    if extra:
        checks = {'mode': 'extra', 'releaseCheck': False}
    else:
        flagged = []
        for pair, scores in sorted(pairs.items()):
            total = sum(scores.values())
            if total != 20 or scores['Timeout'] or any(not 8 <= scores[c] <= 12 for c in pair):
                flagged.append('/'.join(pair))
        checks = {'reviewPairs': flagged}
    return {
        'observed': len(runs), 'missing': len(plan) - len(runs), 'natural': outcomes['Victory'] + outcomes['Draw'],
        'timeouts': outcomes['Timeout'], 'draws': outcomes['Draw'], 'controllerSetups': len(setups),
        'distinctReportsWithoutSeedOrDuration': len(reported), **checks,
        'duels': {'/'.join(pair): dict(scores) for pair, scores in sorted(pairs.items())}
    }


def collect(folders, plan, *, extra=False):
    runs = {}
    sources = {}
    for folder in folders:
        batch = read_report(folder, plan, extra=extra)
        require(not runs.keys() & batch.keys(), f'repeated game in {folder}')
        runs.update(batch)
        sources.update({key: folder.name for key in batch})
    return runs, sources


def duel_mirrors(runs):
    """Pair validated duels by factions and seed. A and B follow the matrix faction order."""
    groups = defaultdict(dict)
    for key, (game, seats) in runs.items():
        if len(seats) != 2:
            continue
        lineup = tuple(s['Faction'] for s in sorted(seats, key=lambda s: int(s['Spawn'])))
        pair = tuple(sorted(lineup, key=CIVS.index))
        seed = int(key.split('.')[1])
        direction = 'AB' if lineup == pair else 'BA'
        members = groups[pair, seed]
        require(direction not in members, f'duplicate rotation {key}')
        members[direction] = key, duel_outcome(game, seats)

    rows = []
    for (pair, seed), members in sorted(groups.items()):
        ab, first = members.get('AB', ('-', '-'))
        ba, second = members.get('BA', ('-', '-'))
        if len(members) < 2:
            pattern = 'Incomplete'
        elif 'Timeout' in (first, second):
            pattern = 'Timeout'
        elif 'Draw' in (first, second):
            pattern = 'Draw'
        elif first == second:
            pattern = f'Faction:{first}'
        else:
            pattern = f'Spawn:{pair.index(first)}'
        rows.append(dict(Pair='/'.join(pair), Seed=seed, RunAB=ab, WinnerAB=first, RunBA=ba,
                         WinnerBA=second, Pattern=pattern))
    return rows


def production_share(seat):
    total = int(seat['Produced'])
    if total == 0:
        return '-'
    shares = []
    for pair in seat['UnitCounts'].split('|'):
        unit, count = pair.split('=')
        shares.append(f'{unit}={int(count) / total:.2%}')
    return '|'.join(shares)


def export(out, runs, sources, build, summary):
    out.mkdir(parents=True, exist_ok=False)
    with (out / 'Games.csv').open('w', encoding='utf-8', newline='') as games, (
            out / 'Seats.csv').open('w', encoding='utf-8', newline='') as seats:
        gw = csv.writer(games, lineterminator='\n')
        sw = csv.writer(seats, lineterminator='\n')
        gw.writerow(['BuildId', 'RunId', 'Log', 'CaseId', 'Seed', 'HumanPlayers', 'Difficulty',
                     'Owner', 'Expected', 'Status', *GAME])
        sw.writerow([*SEAT, 'EliminationWave', 'ProductionShare'])
        for key in sorted(runs):
            game, roster = runs[key]
            case, seed = key.split('.')
            gw.writerow([build, sources[key], f'Saved/Logs/{sources[key]}.log', case, seed, 0,
                         'Normal', 'Codex', 'Natural finish by step 72000',
                         '失败' if game['Result'] == 'Timeout' else '通过', *[game[k] for k in GAME]])
            deaths = sorted({int(s['TimePlayed']) for s in roster if s['Status'] in ('Draw', 'Out')})
            for seat in roster:
                wave = deaths.index(int(seat['TimePlayed'])) + 1 if seat['Status'] in ('Draw', 'Out') else '-'
                sw.writerow([*[seat[k] for k in SEAT], wave, production_share(seat)])
    with (out / 'DuelMirrors.csv').open('w', encoding='utf-8', newline='') as stream:
        columns = 'BuildId Pair Seed RunAB WinnerAB RunBA WinnerBA Pattern'.split()
        writer = csv.DictWriter(stream, fieldnames=columns, lineterminator='\n')
        writer.writeheader()
        for row in duel_mirrors(runs):
            writer.writerow({'BuildId': build, **row})
    (out / 'Summary.json').write_text(json.dumps(summary, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reports', nargs='+', type=Path, help='UE report directories, each containing index.json')
    parser.add_argument('--out', type=Path, required=True, help='new directory for the evidence')
    parser.add_argument('--build', required=True, help='one build ID for this batch')
    parser.add_argument('--extra', action='append', default=[],
                        help='independent diagnostics with all rotations, e.g. OPEN_2_001.11+OPEN_3_001.3')
    args = parser.parse_args()
    if len(args.extra) > 1:
        parser.error('use --extra once and join requests with +')
    extra = bool(args.extra)
    plan = schedule(args.extra[0] if extra else None)
    runs, sources = collect(args.reports, plan, extra=extra)
    summary = audit(runs, plan, extra=extra)
    export(args.out, runs, sources, args.build, summary)
    print(json.dumps(summary, indent=2))
    # Preserve diagnostic reports, but never turn an incomplete balance pass into a green release check.
    return 1 if summary['missing'] or summary['timeouts'] or summary.get('reviewPairs') else 0


if __name__ == '__main__':
    raise SystemExit(main())
