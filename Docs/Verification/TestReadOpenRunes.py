"""Check the paired duel report and the first ARC_U06 trace."""
import csv
import json
from pathlib import Path
import tempfile
import unittest

from TestBalance import sample
import ReadOpenRunes as runes


class RuneTrace(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        base = Path(root.name)
        self.before, self.after = base / 'Before', base / 'After'
        self.out = base / 'Runes.csv'
        (base / 'Logs').mkdir()
        game, seats = sample()
        self.key = game['Run']
        game.update(Steps='18000', RulesVersion='53')
        seats[0].update(TimePlayed='18000', LastHit='17000', FirstCoreHit='7900', UnitsDestroyed='1')
        seats[1].update(TimePlayed='17000', UnitCounts='ARC_U06=2', UnitsLost='1')
        self.entries = ['Q03 seat,' + ','.join(s.values()) for s in seats] + ['Q03 game,' + ','.join(game.values())]
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *self.entries]
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        for folder in (self.before, self.after):
            folder.mkdir()
            (folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        self.log = base / 'Logs/After.log'
        self.hits = ['runes OPEN_2_001.1 step=7700 id=8 armed=1 active=0 hit=111',
                     'runes OPEN_2_001.1 step=7700 id=8 armed=0 active=101 hit=89',
                     'runes OPEN_2_001.1 step=7810 id=8 armed=1 active=0 hit=111',
                     'runes OPEN_2_001.1 step=8000 id=8 armed=0 active=0 hit=111']
        self.end = 'golem OPEN_2_001.1 step=8000 id=8 hp=136 max=558'

    def export(self, lines):
        log = ['[0]LogTemp: Display: Q03 ' + s for s in lines]
        log += ['[1]LogAutomationController: ' + m for m in self.entries]
        self.log.write_text('\n'.join(log), encoding='utf-8')
        runes.export([self.before], [self.after], self.out)
        with self.out.open(encoding='utf-8') as stream:
            return list(csv.DictReader(stream))[0]

    def test_triggering_hit_and_later_same_step_hit_are_distinct(self):
        row = self.export(self.hits + [self.end])
        self.assertEqual([row[k] for k in runes.FIELDS],
                         'OPEN_2_001.1 FED 1 1 FED 18000 FED 18000 8 7700 1 2 1 4 136 558 0 0 430 0'.split())
        with self.assertRaises(FileExistsError):
            self.export(self.hits + [self.end])

    def test_no_hit_is_unknown_priming(self):
        row = self.export([self.end.replace('136', '558')])
        self.assertEqual((row['FirstHitBy8000'], row['PrimedAtFirstHit'], row['HitsBy8000']), ('-', '-', '0'))

    def test_removed_golem(self):
        row = self.export(self.hits[:-1] + [self.hits[-1].replace('111', '300'),
                                           self.end.replace('136 max=558', '0 max=0')])
        self.assertEqual((row['HP8000'], row['Max8000']), ('0', '0'))

    def test_damage_must_account_for_missing_health(self):
        for bad in [[self.end], self.hits + [self.end.replace('136', '135')],
                    self.hits + [self.end.replace('136 max=558', '0 max=0')],
                    self.hits + [self.end.replace('558', '559')]]:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.export(bad)
            self.out.unlink(missing_ok=True)

    def test_hits_fit_enemy_records(self):
        seat = self.entries[0]
        original = (self.after / 'index.json').read_text()
        for part, replacement in [(',610,', ',7710,'), (',17000,312,', ',7999,312,'),
                                  (',17000,312,', ',17000,27,')]:
            self.entries[0] = seat.replace(part, replacement)
            (self.after / 'index.json').write_text(original.replace(seat, self.entries[0]))
            with self.subTest(replacement=replacement), self.assertRaisesRegex(ValueError, 'enemy hits'):
                self.export(self.hits + [self.end])
            self.out.unlink(missing_ok=True)

    def test_each_side_requires_one_revision(self):
        for folder in (self.before, self.after):
            report = folder / 'index.json'
            original = report.read_text()
            data = json.loads(original)
            entries = data['tests'][0]['entries']
            entries.extend(json.loads(json.dumps(entries[1:]).replace('OPEN_2_001.1', 'OPEN_2_001.2')
                                      .replace(',53,3,', ',54,3,')))
            report.write_text(json.dumps(data))
            with self.subTest(folder=folder), self.assertRaisesRegex(ValueError, 'mixed rules'):
                self.export(self.hits + [self.end])
            report.write_text(original)

    def test_inconsistent_or_missing_trace_is_not_a_zero(self):
        for bad in [self.hits, [self.end, self.end], [self.end, self.hits[0]], [self.hits[1], self.end],
                    [self.hits[0].replace('id=8', 'id=9'), self.end], [self.end.replace('hp=136', 'hp=600')],
                    [self.hits[0].replace('armed=1', 'armed=1 active=70'), self.end],
                    [self.hits[0], self.hits[1].replace('101', '19'), self.end],
                    [self.hits[0].replace('7700', '8001'), self.end], [self.end.replace('.1 ', '.2 ')]]:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.export(bad)
            self.assertFalse(self.out.exists())

    def test_report_mismatch(self):
        self.entries[-1] = self.entries[-1].replace('2.345', '2.346')
        with self.assertRaises(ValueError):
            self.export(self.hits + [self.end])
        self.assertFalse(self.out.exists())
