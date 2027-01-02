"""Pair OPEN duels with first ARC_U06 traces from the opening 8,000 steps.

Requires the same ARC duel keys on both sides. Other matches are ignored.
The after reports must use -RealmBalanceTrace and the opening logistics techs.
"""
import argparse
import csv
from pathlib import Path
import re

import CheckBalance as audit
from CheckBalance import require
from ReadOpenTimeouts import read_log


FIELDS = ('Run Opponent Seat Spawn Before BeforeSteps After AfterSteps GolemId FirstHitBy8000 '
          'PrimedAtFirstHit TriggersBy8000 ProtectedHitsBy8000 HitsBy8000 HP8000 Max8000 '
          'PreviousArcCoreHits ArcCoreHits Orders Rejected').split()
HIT = re.compile(r'runes (\S+) step=([1-9]\d*) id=([1-9]\d*) armed=([01]) active=(\d+) hit=([1-9]\d*)')
END = re.compile(r'golem (\S+) step=8000 id=([1-9]\d*) hp=(\d+) max=(\d+)')


def opening(path, batch, plan, keys, base_hp):
    read_log(path, batch, plan)
    hits = {key: [] for key in keys}
    ending = {}
    with path.open(encoding='utf-8-sig') as stream:
        for line in stream:
            text = line.partition('LogTemp: Display: Q03 ')[2].strip()
            if not text.startswith(('runes ', 'golem ')):
                continue
            match = HIT.fullmatch(text) or END.fullmatch(text)
            require(match and match[1] in batch, f'{path} invalid trace {text}')
            key = match[1]
            if key not in keys:
                continue
            require(key not in ending, f'{key} event after sample')
            if match.re is HIT:
                hits[key].append(tuple(map(int, match.groups()[1:])))
            else:
                ending[key] = tuple(map(int, match.groups()[1:]))
    require(set(ending) == keys, f'{path} missing golem samples {keys - ending.keys()}')
    for key in keys:
        ident, hp, maximum = ending[key]
        require((hp == maximum == 0) or 0 < hp <= maximum == base_hp, f'{key} invalid health')
        enemy = next(s for s in batch[key][1] if s['Faction'] != 'ARC')
        require(len(hits[key]) <= int(enemy['Hits']) - int(enemy['CoreHits']), f'{key} too many enemy hits')
        last = expires = triggers = protected = damage = 0
        for step, unit, armed, active, amount in hits[key]:
            require(last <= step <= 8000 and unit == ident, f'{key} hit order or unit')
            require(int(enemy['FirstHit']) <= step <= int(enemy['LastHit']), f'{key} outside enemy hits')
            require(active == max(0, expires - step) and not (active and armed), f'{key} rune state at {step}')
            if armed:
                # The triggering hit is unprotected. The rest of this step and 100 more are protected.
                expires = step + 101
                triggers += 1
            protected += int(active > 0)
            damage += amount
            last = step
        # Healing and overkill can make the sum larger than the observed loss.
        require(damage >= base_hp - hp, f'{key} insufficient damage in trace')
        first, primed = (hits[key][0][0], hits[key][0][2]) if hits[key] else ('-', '-')
        yield key, (ident, first, primed, triggers, protected, len(hits[key]), hp, maximum)


def export(before, after, out):
    plan = audit.schedule()
    old, _ = audit.collect(before, plan)
    new, sources = audit.collect(after, plan)
    audit.audit(old, plan)
    audit.audit(new, plan)
    duels = {k for k, order in plan.items() if len(order) == 2 and 'ARC' in order}
    keys = duels.intersection(new)
    require(keys and duels.intersection(old) == keys, 'unpaired ARC duels')
    require(len(set(sources.values())) == len(after), 'ambiguous report names')
    with audit.MATRIX.with_name('Units.csv').open(encoding='utf-8-sig', newline='') as stream:
        base_hp, = (int(r['Health']) for r in csv.DictReader(stream) if r['UnitId'] == 'ARC_U06')
    traces = {}
    for folder in after:
        batch = {k: v for k, v in new.items() if sources[k] == folder.name}
        log = folder.parent / 'Logs' / (folder.name + '.log')
        traces.update(opening(log, batch, plan, keys.intersection(batch), base_hp))
    rows = []
    for key in sorted(keys):
        game, seats = new[key]
        prior, previous = old[key]
        require(all(a[f] == b[f] for a, b in zip(seats, previous) for f in ('Seat', 'Spawn', 'Faction')),
                f'{key} changed seating')
        arc, enemy = sorted(seats, key=lambda s: s['Faction'] != 'ARC')
        require(int(game['Steps']) >= 8000 and 'ARC_U06=' in arc['UnitCounts']
                and set(arc['TechIds'].split('|')) <= {'-', 'ARC_T01', 'ARC_T02'}, f'{key} unsupported opening')
        rows.append([key, enemy['Faction'], arc['Seat'], arc['Spawn'], audit.duel_outcome(prior, previous),
                     prior['Steps'], audit.duel_outcome(game, seats), game['Steps'], *traces[key],
                     previous[int(arc['Seat'])]['CoreHits'], arc['CoreHits'],
                     sum(int(s['Orders']) for s in seats), sum(int(s['Rejected']) for s in seats)])
    with out.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(FIELDS)
        writer.writerows(rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before', nargs='+', type=Path, required=True)
    parser.add_argument('--after', nargs='+', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    export(args.before, args.after, args.out)
