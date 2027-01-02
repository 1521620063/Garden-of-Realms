"""Pair OPEN Games.csv and Seats.csv archives by scheduled run and controller."""
import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path

import CheckBalance as audit
from CheckBalance import require


def read_rows(path, columns):
    with path.open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.DictReader(stream)
        require(reader.fieldnames and len(set(reader.fieldnames)) == len(reader.fieldnames)
                and set(columns) <= set(reader.fieldnames), f'{path} missing or duplicate columns')
        for row in reader:
            require(None not in row and None not in row.values(), f'{path}:{reader.line_num} malformed record')
            yield row


def read_archive(folder, plan):
    games = {}
    builds = set()
    by_run = defaultdict(list)
    metadata = ['BuildId', 'RunId', 'CaseId', 'Seed', 'HumanPlayers', 'Difficulty']
    for row in read_rows(folder / 'Games.csv', metadata + audit.GAME):
        key = row['Run']
        require(key not in games and key == row['CaseId'] + '.' + row['Seed'], f'{key} duplicate or wrong seed')
        require(row['BuildId'] and row['RunId'] and row['Difficulty'] == 'Normal' and row['HumanPlayers'] == '0',
                f'{key} missing source or unexpected player setup')
        builds.add(row['BuildId'])
        games[key] = row
    require(len(builds) == 1, f'{folder} missing or mixed builds')
    for row in read_rows(folder / 'Seats.csv', audit.SEAT):
        by_run[row['Run']].append({k: row[k] for k in audit.SEAT})
    require(games.keys() == by_run.keys(), f'{folder} missing or orphaned seats')
    runs = {}
    for key, game in games.items():
        seats = sorted(by_run[key], key=lambda s: int(s['Seat']))
        audit.validate(game, seats, plan)
        runs[key] = game, seats
    audit.audit(runs, plan)
    return runs


def compare(before, after, plan, *, subset=False, changed_faction=None):
    """Compare reported simulation fields. The wall clock and export metadata may differ."""
    base = read_archive(before, plan)
    trial = read_archive(after, plan)
    require(base.keys() == plan.keys() and (subset or trial.keys() == base.keys()), 'incomplete comparison')
    rows = []
    for key in sorted(trial):
        a, old = base[key]
        b, new = trial[key]
        require(all(a[k] == b[k] for k in ('RulesVersion', 'ContentRevision')), f'{key} revision changed')
        require(all((s['Seat'], s['Spawn'], s['Faction']) == (t['Seat'], t['Spawn'], t['Faction'])
                    for s, t in zip(old, new, strict=True)), f'{key} controller assignment changed')
        same = old == new and all(a[k] == b[k] for k in audit.GAME if k != 'Seconds')
        require(not changed_faction or changed_faction in plan[key] or same, f'{key} control report changed')
        rows.append(dict(Run=key, Factions='/'.join(plan[key]), BeforeBuild=a['BuildId'], AfterBuild=b['BuildId'],
                         BeforeReport=a['RunId'], AfterReport=b['RunId'], Before=audit.duel_outcome(a, old),
                         After=audit.duel_outcome(b, new), BeforeSteps=a['Steps'], Steps=b['Steps'],
                         SameReport=int(same), Rejected=sum(int(s['Rejected']) for s in new)))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path, help='complete baseline archive')
    parser.add_argument('after', type=Path, help='candidate archive')
    parser.add_argument('--out', type=Path, required=True, help='new comparison CSV')
    parser.add_argument('--subset', action='store_true', help='allow a partial candidate and compare its keys only')
    parser.add_argument('--changed-faction', choices=audit.CIVS, help='require identical reports outside this faction')
    args = parser.parse_args()
    rows = compare(args.before, args.after, audit.schedule(), subset=args.subset, changed_faction=args.changed_faction)
    with args.out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys(), lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
    transitions = Counter((r['Before'], r['After']) for r in rows if r['Before'] != r['After'])
    print(f"Paired {len(rows)}, identical {sum(r['SameReport'] for r in rows)}, rejected {sum(r['Rejected'] for r in rows)}")
    for (before, after), count in sorted(transitions.items()):
        print(f'{before} -> {after} {count}')


if __name__ == '__main__':
    main()
