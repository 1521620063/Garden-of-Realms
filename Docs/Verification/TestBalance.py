"""Negative controls use in-memory result records. Run from the project root."""
import csv
from pathlib import Path
import tempfile
import unittest

import CheckBalance as check


def sample(n=2):
    key = f'BAY_{n}_001.1'
    game = dict(zip(check.GAME, [key, '52', '3', str(n), '1', '4230', 'Victory', '0', '1', '2.345'], strict=True))
    seats = []
    for i, faction in enumerate(check.CIVS[:n]):
        seats.append(dict(zip(check.SEAT, [
            key, str(i), str(i), faction, 'Winner' if not i else 'Out', '4230', '1750' if not i else '0',
            '800', '400', '400', '0', '50', '2', '0', '-', '2', f'{faction}_U03=2',
            '0', '0' if not i else '1', '0', str(n - 1) if not i else '0',
            '610', '125.0', '235.0', '4230', '312', '2200' if not i else '0', '24' if not i else '0',
            '1', '1', '215', '0'
        ], strict=True)))
    return game, seats


class BalanceEvidence(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plan = check.schedule()

    def verify(self, game, seats):
        return check.validate(game, seats, self.plan)

    def test_plan_and_mirrors(self):
        self.assertEqual(len(self.plan), 310)
        self.assertEqual(self.plan['BAY_2_001.10'], ('FED', 'ARC'))
        self.assertEqual(self.plan['BAY_2_005.10'], ('ARC', 'FED'))
        self.assertNotIn('BAY_3_004.1', self.plan)
        self.assertNotIn('BAY_5_001.3', self.plan)

    def test_real_seat_mapping_not_array_order(self):
        game, seats = sample()
        seats[0]['Spawn'], seats[1]['Spawn'] = '1', '0'
        seats[0]['Faction'], seats[1]['Faction'] = 'ARC', 'FED'
        for seat in seats:
            seat['UnitCounts'] = seat['Faction'] + '_U03=2'
        self.verify(game, seats[::-1])
        seats[0]['Spawn'] = '0'
        with self.assertRaises(ValueError):
            self.verify(game, seats)

    def test_reject_bad_reports(self):
        game, seats = sample()
        self.verify(game, seats)
        for field, value in [('Winner', '1'), ('Result', 'Timeout'), ('Run', 'BAY_2_001.11'),
                             ('Alive', '2'), ('Steps', '72001'), ('Openings', '2'), ('Seconds', 'nan')]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.verify({**game, field: value}, seats)
        for field, value in [('Run', 'BAY_2_005.1'), ('Seat', '1'), ('Faction', 'NGT'),
                             ('Status', 'Out'), ('CoreHP', '0'), ('Income', '10'), ('Produced', '0'),
                             ('UnitCounts', 'EMR_U01=2'), ('LastHit', '4231'), ('CoreHits', '0'),
                             ('Studies', '3'), ('FirstTideEntries', '2'), ('Rejected', '215')]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.verify(game, [{**seats[0], field: value}, seats[1]])
        with self.assertRaises(ValueError):
            self.verify(game, seats[:1])

    def test_impossible_deaths_and_hits(self):
        game, seats = sample()
        for edit in [dict(BuildingsLost='0', BuildingsDestroyed='0'), dict(LastHit='610', Hits='1', CoreHits='1',
                         FirstCoreHit='610', BuildingsDestroyed='2'), dict(Hits='1', CoreHits='1'),
                     dict(Studies='2', TechIds='FED_T03|FED_T03')]:
            with self.subTest(edit=edit), self.assertRaises(ValueError):
                if edit.get('BuildingsLost') == '0':
                    self.verify(game, [{**seats[0], 'BuildingsDestroyed': '0'}, {**seats[1], 'BuildingsLost': '0'}])
                elif edit.get('BuildingsDestroyed') == '2':
                    self.verify(game, [{**seats[0], **edit}, {**seats[1], 'BuildingsLost': '2'}])
                else:
                    self.verify(game, [{**seats[0], **edit}, seats[1]])
        with self.assertRaises(ValueError):
            self.verify(game, [{**seats[0], 'FirstCoreHit': '0', 'CoreHits': '0'}, seats[1]])

    def test_export_ties_and_production_shares(self):
        game, seats = sample(4)
        for index in (1, 2):
            seats[index].update(TimePlayed='4100', LastHit='4100')
        seats[0].update(UnitCounts='FED_U03=1|FED_U04=3', Produced='4')
        seats[3].update(UnitCounts='-', Produced='0')
        self.verify(game, seats)
        key = game['Run']
        runs = {key: (game, seats)}
        with tempfile.TemporaryDirectory() as root:
            out = Path(root) / 'results'
            check.export(out, runs, {key: 'Trial'}, 'Test', check.audit(runs, self.plan))
            with (out / 'Seats.csv').open(encoding='utf8', newline='') as stream:
                rows = list(csv.DictReader(stream))
        self.assertEqual([s['EliminationWave'] for s in rows], ['-', '1', '1', '2'])
        self.assertEqual(rows[0]['ProductionShare'], 'FED_U03=25.00%|FED_U04=75.00%')
        self.assertEqual(rows[3]['ProductionShare'], '-')

    def test_timeout_never_scores(self):
        game, seats = sample()
        game.update(Result='Timeout', Steps='72000', Winner='-1', Alive='2', Openings='20')
        for seat in seats:
            seat.update(Status='Alive', TimePlayed='72000', CoreHP='500', BuildingsLost='0', BuildingsDestroyed='0')
        self.verify(game, seats)
        with self.assertRaises(ValueError):
            self.verify({**game, 'Winner': '0'}, seats)
        with self.assertRaises(ValueError):
            self.verify({**game, 'Result': 'Draw'}, seats)

    def test_simultaneous_loss_only_for_last_survivors(self):
        game, seats = sample(3)
        game.update(Result='Draw', Winner='-1', Alive='0')
        seats[0].update(Status='Draw', CoreHP='0', BuildingsLost='1')
        seats[1].update(Status='Draw', BuildingsDestroyed='1')
        seats[2].update(TimePlayed='4100', LastHit='4000')
        self.verify(game, seats)
        seats[2]['Status'] = 'Draw'
        with self.assertRaises(ValueError):
            self.verify(game, seats)

    def test_duplicates_are_not_independent_games(self):
        game, seats = sample()
        clone = 'BAY_2_001.2'
        games = {game['Run']: (game, seats),
                 clone: ({**game, 'Run': clone, 'Seconds': '3.0'}, [{**s, 'Run': clone} for s in seats])}
        summary = check.audit(games, self.plan)
        self.assertEqual(summary['missing'], 308)
        self.assertEqual(summary['controllerSetups'], 1)
        self.assertEqual(summary['distinctReportsWithoutSeedOrDuration'], 1)
        self.assertEqual(summary['duels']['FED/ARC']['FED'], 2)
        self.assertEqual(summary['reviewPairs'], ['FED/ARC'])
        games[clone][0]['ContentRevision'] = '4'
        with self.assertRaises(ValueError):
            check.audit(games, self.plan)

    def test_mirror_pair_win_rate_limits(self):
        games = {}
        for case, factions in [('BAY_2_001', ('FED', 'ARC')), ('BAY_2_005', ('ARC', 'FED'))]:
            for seed in range(1, 11):
                game, seats = sample()
                key = f'{case}.{seed}'
                game['Run'] = key
                for s, faction in zip(seats, factions, strict=True):
                    s.update(Run=key, Faction=faction, UnitCounts=f'{faction}_U03=2')
                self.verify(game, seats)
                games[key] = (game, seats)
        self.assertEqual(check.audit(games, self.plan)['reviewPairs'], [])
        for seed in range(1, 4):
            game, seats = games[f'BAY_2_005.{seed}']
            game['Winner'] = '1'
            for field in ['Status', 'CoreHP', 'BuildingsDestroyed', 'BuildingsLost', 'CoreHits', 'FirstCoreHit']:
                seats[0][field], seats[1][field] = seats[1][field], seats[0][field]
            self.verify(game, seats)
            flagged = check.audit(games, self.plan)['reviewPairs']
            self.assertEqual(flagged, [] if seed < 3 else ['FED/ARC'])

    def test_no_duplicate_or_empty_execution(self):
        game, seats = sample()
        records = ['LogTemp: Q03 ' + kind + ',' + ','.join(rec.values())
                   for kind, rec in [('seat', seats[0]), ('seat', seats[1]), ('game', game)]]
        self.assertEqual(len(check.parse(records, self.plan)), 1)
        for invalid in [[], records[:-1], records * 2, records[1:], records + [records[1]]]:
            with self.assertRaises(ValueError):
                check.parse(invalid, self.plan)


if __name__ == '__main__':
    unittest.main()
