"""Check balance records and temporary UE reports. Run from the project root."""
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import CheckBalance as check


def sample(n=2):
    key = f'OPEN_{n}_001.1'
    game = dict(zip(check.GAME, [key, '52', '3', str(n), '0', '4230', 'Victory', '0', '1', '2.345'], strict=True))
    seats = []
    for i, faction in enumerate(check.CIVS[:n]):
        seats.append(dict(zip(check.SEAT, [
            key, str(i), str(i), faction, 'Winner' if not i else 'Out', '4230', '1750' if not i else '0',
            '800', '400', '400', '0', '50', '2', '0', '-', '2', f'{faction}_U03=2',
            '0', '0' if not i else '1', '0', str(n - 1) if not i else '0',
            '610', '125.0', '235.0', '4230', '312', '2200' if not i else '0', '24' if not i else '0',
            '0', '0', '215', '0'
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
        self.assertEqual(self.plan['OPEN_2_001.10'], ('FED', 'ARC'))
        self.assertEqual(self.plan['OPEN_2_005.10'], ('ARC', 'FED'))
        self.assertEqual(len({key.partition('.')[0] for key in self.plan}), 75)
        self.assertEqual([sum(len(order) == n for order in self.plan.values()) for n in range(2, 6)],
                         [200, 60, 40, 10])
        self.assertNotIn('OPEN_3_004.1', self.plan)
        self.assertNotIn('OPEN_5_001.3', self.plan)

    def test_matrix_includes_unscheduled_spawns(self):
        with (Path(__file__).resolve().parents[1] / 'Data/TestMatrix.csv').open(encoding='utf-8-sig', newline='') as src:
            header, *rows = csv.reader(src)
        self.assertEqual(len(rows), 320)
        self.assertEqual(sum(r[11] == '0' for r in rows), 245)
        zero = next(r for r in rows if r[0] == 'OPEN_3_004')
        others = [r for r in rows if r != zero]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'matrix.csv'

            def read(records, columns=header):
                with path.open('w', encoding='utf-8', newline='') as stream:
                    csv.writer(stream).writerows([columns, *records])
                return check.schedule(matrix=path)

            self.assertEqual(read(reversed(rows)), self.plan)
            for bad in (others, rows + [zero], others + [zero[:-1]], others + [zero + ['extra']]):
                with self.assertRaises(ValueError):
                    read(bad)
            with self.assertRaises(ValueError):
                read(rows, header[:-1] + ['CaseId'])
            for field, value in [('CaseId', 'BAY_3_004'), ('MapId', 'BAY'), ('LayoutId', 'OPEN_4'),
                                 ('Combination', 'FED|TAI|ARC'), ('SeatCount', '4'), ('Spawn1', 'ARC'),
                                 ('Spawn3', 'NGT'), ('PlannedMatches', '2'), ('SeedRange', '1-2')]:
                row = zero.copy()
                row[header.index(field)] = value
                with self.subTest(field=field), self.assertRaises(ValueError):
                    read(others + [row])

    def test_old_map_records_cannot_enter_open_baseline(self):
        game, seats = sample()
        old = 'BAY_2_001.1'
        with self.assertRaises(ValueError):
            self.verify({**game, 'Run': old}, [{**s, 'Run': old} for s in seats])
        with self.assertRaises(ValueError):
            self.verify(game, [{**seats[0], 'OldRoadEntries': '1', 'FirstTideEntries': '1'}, seats[1]])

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
        for field, value in [('Winner', '1'), ('Result', 'Timeout'), ('Run', 'OPEN_2_001.11'),
                             ('Alive', '2'), ('Steps', '72001'), ('Openings', '1'), ('Seconds', 'nan')]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.verify({**game, field: value}, seats)
        for field, value in [('Run', 'OPEN_2_005.1'), ('Seat', '1'), ('Faction', 'NGT'),
                             ('Status', 'Out'), ('CoreHP', '0'), ('Income', '10'), ('Produced', '0'),
                             ('UnitCounts', 'EMR_U01=2'), ('LastHit', '4231'), ('CoreHits', '0'),
                             ('Studies', '3'), ('FirstTideEntries', '1'), ('OldRoadEntries', '1'), ('Rejected', '215')]:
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

    def test_pair_by_seed_and_spawn_even_when_controller_changes(self):
        game, seats = sample()
        first = game['Run']
        reverse = 'OPEN_2_005.1'
        second = {**game, 'Run': reverse}
        flipped = [{**s, 'Run': reverse, 'Spawn': str(1 - int(s['Spawn']))} for s in seats]
        self.verify(second, flipped)
        runs = {reverse: (second, flipped[::-1]), first: (game, seats)}
        row, = check.duel_mirrors(runs)
        self.assertEqual((row['Pair'], row['Seed']), ('FED/ARC', 1))
        self.assertEqual((row['RunAB'], row['RunBA']), (first, reverse))
        self.assertEqual((row['WinnerAB'], row['WinnerBA'], row['Pattern']), ('FED', 'FED', 'Faction:FED'))
        # The winner now keeps spawn 0 while the factions switch.
        for s in flipped:
            s['Spawn'] = s['Seat']
            s['Faction'] = self.plan[reverse][int(s['Spawn'])]
            s['UnitCounts'] = s['Faction'] + '_U03=2'
        self.verify(second, flipped)
        row, = check.duel_mirrors(runs)
        self.assertEqual((row['WinnerAB'], row['WinnerBA'], row['Pattern']), ('FED', 'ARC', 'Spawn:0'))

    def test_spawn_one_wins_both_directions_only_for_the_same_seed(self):
        runs = {}
        for key in ('OPEN_2_001.1', 'OPEN_2_005.2', 'OPEN_2_001.3', 'OPEN_2_005.3'):
            game, seats = sample()
            game['Run'] = key
            for s in seats:
                spawn = 1 - int(s['Seat'])
                faction = self.plan[key][spawn]
                s.update(Run=key, Spawn=str(spawn), Faction=faction, UnitCounts=f'{faction}_U03=2')
            self.verify(game, seats)
            runs[key] = game, seats
        rows = check.duel_mirrors(runs)
        self.assertEqual([r['Pattern'] for r in rows], ['Incomplete', 'Incomplete', 'Spawn:1'])
        self.assertEqual((rows[2]['WinnerAB'], rows[2]['WinnerBA']), ('ARC', 'FED'))

    def test_pair_keeps_missing_draw_timeout_and_free_for_all_separate(self):
        game, seats = sample()
        draw, tied = sample()
        draw.update(Run='OPEN_2_005.1', Result='Draw', Winner='-1', Alive='0')
        for s in tied:
            s.update(Run=draw['Run'], Spawn=str(1 - int(s['Spawn'])), Status='Draw', CoreHP='0',
                     BuildingsLost='1', BuildingsDestroyed='1', FirstCoreHit='2200', CoreHits='1')
        self.verify(draw, tied)
        timeout, survivors = sample()
        timeout.update(Run='OPEN_2_005.2', Result='Timeout', Steps='72000', Winner='-1', Alive='2')
        for s in survivors:
            s.update(Run=timeout['Run'], Spawn=str(1 - int(s['Spawn'])), Status='Alive', TimePlayed='72000',
                     CoreHP='1', BuildingsLost='0', BuildingsDestroyed='0')
        self.verify(timeout, survivors)
        multi, roster = sample(3)
        runs = {g['Run']: (g, ss) for g, ss in [(game, seats), (draw, tied), (timeout, survivors), (multi, roster)]}
        one, two = check.duel_mirrors(runs)
        self.assertEqual((one['WinnerBA'], one['Pattern']), ('Draw', 'Draw'))
        self.assertEqual((two['RunAB'], two['WinnerAB'], two['WinnerBA'], two['Pattern']),
                         ('-', '-', 'Timeout', 'Incomplete'))
        game2 = {**game, 'Run': 'OPEN_2_001.2'}
        runs[game2['Run']] = (game2, [{**s, 'Run': game2['Run']} for s in seats])
        self.assertEqual(check.duel_mirrors(runs)[1]['Pattern'], 'Timeout')
        with tempfile.TemporaryDirectory() as root:
            out = Path(root) / 'results'
            check.export(out, runs, {k: 'Trial' for k in runs}, 'Test', check.audit(runs, self.plan))
            with (out / 'DuelMirrors.csv').open(encoding='utf-8', newline='') as stream:
                rows = list(csv.DictReader(stream))
            self.assertEqual([row['Pattern'] for row in rows], ['Draw', 'Timeout'])
            self.assertEqual([row['BuildId'] for row in rows], ['Test', 'Test'])
        tie2 = {**draw, 'Run': game2['Run']}
        roster2 = [{**s, 'Run': tie2['Run'], 'Spawn': s['Seat']} for s in tied]
        self.verify(tie2, roster2)
        runs[tie2['Run']] = tie2, roster2
        mixed = check.duel_mirrors(runs)[1]
        self.assertEqual((mixed['WinnerAB'], mixed['WinnerBA'], mixed['Pattern']), ('Draw', 'Timeout', 'Timeout'))

    def test_mirror_sorts_seeds_numerically_and_accepts_extra_rotations(self):
        plan = check.schedule('OPEN_2_001.100+OPEN_2_001.11')
        runs = {}
        for key, order in plan.items():
            game, seats = sample()
            game.update(Run=key)
            for s in seats:
                s.update(Run=key, Spawn=str(order.index(s['Faction'])))
            check.validate(game, seats, plan)
            runs[key] = game, seats
        self.assertEqual([row['Seed'] for row in check.duel_mirrors(runs)], [11, 100])

    def test_timeout_never_scores(self):
        game, seats = sample()
        game.update(Result='Timeout', Steps='72000', Winner='-1', Alive='2')
        for seat in seats:
            seat.update(Status='Alive', TimePlayed='72000', CoreHP='500', BuildingsLost='0', BuildingsDestroyed='0')
        self.verify(game, seats)
        summary = check.audit({game['Run']: (game, seats)}, self.plan)
        self.assertEqual((summary['natural'], summary['timeouts']), (0, 1))
        self.assertEqual(summary['duels']['FED/ARC'], {'Timeout': 1})
        self.assertEqual(summary['reviewPairs'], ['FED/ARC'])
        for field, value in [('Winner', '0'), ('Openings', '20'), ('Steps', '71999')]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.verify({**game, field: value}, seats)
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
        clone = 'OPEN_2_001.2'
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
        for case, factions in [('OPEN_2_001', ('FED', 'ARC')), ('OPEN_2_005', ('ARC', 'FED'))]:
            for seed in range(1, 11):
                game, seats = sample()
                key = f'{case}.{seed}'
                game['Run'] = key
                for s, faction in zip(seats, factions, strict=True):
                    s.update(Run=key, Faction=faction, UnitCounts=f'{faction}_U03=2')
                self.verify(game, seats)
                games[key] = (game, seats)
        self.assertEqual(check.audit(games, self.plan)['reviewPairs'], [])
        self.assertEqual([r['Pattern'] for r in check.duel_mirrors(games)], ['Spawn:0'] * 10)
        for seed in range(1, 4):
            game, seats = games[f'OPEN_2_005.{seed}']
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


class ExtraSeeds(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.root = Path(root.name)

    def report(self, name, seed, markers=('Balance extra runs=2',), *, timeout=False):
        folder = self.root / name
        folder.mkdir()
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *markers]
        for case, factions in [('OPEN_2_001', ('FED', 'ARC')), ('OPEN_2_005', ('ARC', 'FED'))]:
            game, seats = sample()
            game['Run'] = f'{case}.{seed}'
            if timeout and case == 'OPEN_2_001':
                game.update(Result='Timeout', Steps='72000', Winner='-1', Alive='2')
                for seat in seats:
                    seat.update(Status='Alive', TimePlayed='72000', CoreHP='500', BuildingsLost='0', BuildingsDestroyed='0')
            for seat, faction in zip(seats, factions, strict=True):
                seat.update(Run=game['Run'], Faction=faction, UnitCounts=f'{faction}_U03=2')
                messages.append('Q03 seat,' + ','.join(seat.values()))
            messages.append('Q03 game,' + ','.join(game.values()))
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        (folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        return folder

    def test_baseline_rejects_extra_marker(self):
        with self.assertRaises(ValueError):
            check.read_report(self.report('mixed', 1), check.schedule())

    def test_extra_seeds_expand_only_selected_rotations(self):
        plan = check.schedule('OPEN_2_005.2147483647+OPEN_3_016.3+OPEN_4_001.3+OPEN_5_097.3')
        self.assertEqual(set(plan), {
            'OPEN_2_001.2147483647', 'OPEN_2_005.2147483647',
            'OPEN_3_001.3', 'OPEN_3_016.3', 'OPEN_3_025.3',
            'OPEN_4_001.3', 'OPEN_4_033.3', 'OPEN_4_061.3', 'OPEN_4_073.3',
            'OPEN_5_001.3', 'OPEN_5_034.3', 'OPEN_5_065.3', 'OPEN_5_091.3', 'OPEN_5_097.3'
        })
        self.assertEqual(plan['OPEN_3_025.3'], ('TAI', 'FED', 'ARC'))

    def test_reject_bad_extra_requests(self):
        for request in ('', 'all', 'BAY_2_001.11', 'OPEN_2_001.11+', '+OPEN_2_001.11', 'OPEN_2_001.011', 'OPEN_2_001.11 ',
                        'OPEN_2_001.0', 'OPEN_2_001.-1', 'OPEN_2_001.10', 'OPEN_3_001.2', 'OPEN_3_004.3',
                        'OPEN_2_001.2147483648', 'OPEN_2_001.11+OPEN_2_001.11', 'OPEN_3_001.3+OPEN_3_025.3'):
            with self.subTest(request=request), self.assertRaises(ValueError):
                check.schedule(request)

    def test_extra_reports_require_exact_keys_and_one_matching_marker(self):
        plan = check.schedule('OPEN_2_001.11')
        for i, markers in enumerate([(), ('Balance extra runs=1',), ('Balance extra runs=2',) * 2]):
            with self.subTest(markers=markers), self.assertRaises(ValueError):
                check.read_report(self.report(str(i), 11, markers), plan, extra=True)
        valid = self.report('valid', 11)
        for wrong in [self.report('base', 1, ()), self.report('other', 12), self.report('repeat', 11)]:
            with self.subTest(other=wrong.name), self.assertRaises(ValueError):
                check.collect([valid, wrong], plan, extra=True)

    def test_repeated_extra_switch_cannot_discard_a_request(self):
        out = self.root / 'overwritten'
        run = subprocess.run([sys.executable, '-B', check.__file__, self.report('input', 11),
                              '--build', 'Test', '--out', out, '--extra', 'OPEN_2_001.12',
                              '--extra', 'OPEN_2_001.11'], capture_output=True)
        self.assertNotEqual(run.returncode, 0)
        self.assertFalse(out.exists())

    def test_extra_reports_have_their_own_completion_check(self):
        first = self.report('first', 11)
        second = self.report('second', 12)
        late = self.report('late', 12, timeout=True)
        for name, folders, rc, missing, timeouts in [
            ('complete', [first, second], 0, 0, 0),
            ('partial', [first], 1, 2, 0),
            ('timeout', [first, late], 1, 0, 1)
        ]:
            with self.subTest(name=name):
                out = self.root / name
                run = subprocess.run([sys.executable, '-B', check.__file__, *folders, '--build', 'Test',
                                      '--out', out, '--extra', 'OPEN_2_005.11+OPEN_2_001.12'], capture_output=True)
                self.assertEqual(run.returncode, rc, run.stderr)
                summary = json.loads((out / 'Summary.json').read_text(encoding='utf-8'))
                self.assertEqual(summary['mode'], 'extra')
                self.assertFalse(summary['releaseCheck'])
                self.assertNotIn('reviewPairs', summary)
                self.assertEqual((summary['missing'], summary['timeouts']), (missing, timeouts))
                self.assertEqual(summary['observed'], 4 - missing)


if __name__ == '__main__':
    unittest.main()
