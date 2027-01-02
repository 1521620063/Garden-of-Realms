"""Exercise the terminal snapshot reader with paired UE log and report fixtures."""
import csv
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from TestBalance import sample
import ReadOpenTimeouts as reader


class TimeoutSnapshots(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.folder = Path(root.name) / 'Trial'
        self.folder.mkdir()
        self.log = self.folder.parent / 'Logs/Trial.log'
        self.log.parent.mkdir()
        self.out = self.folder.parent / 'Timeouts.csv'
        game, seats = sample()
        self.key = 'OPEN_2_002.1'
        game.update(Run=self.key, RulesVersion='53', Result='Timeout', Steps='72000', Winner='-1', Alive='2')
        records = []
        for seat, faction in zip(seats, ('FED', 'TAI'), strict=True):
            seat.update(Run=self.key, Faction=faction, Status='Alive', CoreHP='500', TimePlayed='72000',
                        UnitCounts=f'{faction}_U03=1|{faction}_U08=1', BuildingsLost='0', BuildingsDestroyed='0')
            records.append('Q03 seat,' + ','.join(seat.values()))
        records.append('Q03 game,' + ','.join(game.values()))
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *records]
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        (self.folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        self.views = [
            '1:FED_B01:500:-200:0:-|2:FED_B06:100:0:0:-|3:FED_U03:40:1049:0:-|4:FED_U08:89:-200:0:-|'
            '5:FED_U01:102:0:0:-|6:FED_U01:1:1050:0:-|7:FED_U02:1:0:0:0:0:1:1',
            '8:TAI_B01:500:1200:0:-|9:TAI_B07:100:0:0:-|10:TAI_U03:43:1200:0:-|11:TAI_U08:101:1200:0:-|'
            '12:TAI_U01:340:0:0:-|13:TAI_U01:340:0:0:-|14:TAI_U02:125:0:0:-']
        self.lines = [f'[0]LogTemp: Display: Q03 positions {self.key} step=72000 seat={i} {body}'
                      for i, body in enumerate(self.views)] + ['[1]LogAutomationController: ' + m for m in records]

    def run_reader(self, lines):
        self.log.write_text('\n'.join(lines), encoding='utf-8')
        reader.export([self.folder], self.out)

    def replay(self, *changes):
        folder = self.folder.parent / 'Repeat'
        folder.mkdir(exist_ok=True)
        report = (self.folder / 'index.json').read_text()
        log = '\n'.join(self.lines)
        self.log.write_text(log, encoding='utf-8')
        for old, new in changes:
            report = report.replace(old, new)
            log = log.replace(old, new)
        (folder / 'index.json').write_text(report)
        (self.log.parent / 'Repeat.log').write_text(log, encoding='utf-8')
        return folder

    def test_replay_ignores_duration_only_and_fingerprints_report_bytes(self):
        repeat = self.replay(('2.345', '4.567'))
        reader.verify_replays([self.folder], [repeat], self.out)
        with self.out.open(encoding='utf-8') as stream:
            header, row = csv.reader(stream)
        self.assertEqual(','.join(header), 'Run,Baseline,Replay,Result,Steps,SameExceptSeconds,BaselineSHA256,ReplaySHA256')
        hashes = [hashlib.sha256((p / 'index.json').read_bytes()).hexdigest() for p in (self.folder, repeat)]
        self.assertEqual(row, [self.key, 'Trial', 'Repeat', 'Timeout', '72000', 'yes', *hashes])
        with self.assertRaises(FileExistsError):
            reader.verify_replays([self.folder], [repeat], self.out)

    def test_replay_requires_distinct_batches_and_complete_timeout_keys(self):
        repeat = self.replay((self.key, 'OPEN_2_002.2'))
        for folders in [[self.folder], [repeat], [self.folder, repeat]]:
            with self.subTest(folders=folders), self.assertRaises(ValueError):
                reader.verify_replays([self.folder], folders, self.out)
            self.assertFalse(self.out.exists())

    def test_replay_rejects_renamed_copy_of_report(self):
        repeat = self.replay()
        with self.assertRaisesRegex(ValueError, 'reused report content'):
            reader.verify_replays([self.folder], [repeat], self.out)
        self.assertFalse(self.out.exists())

    def test_replay_rejects_log_replacement_during_read(self):
        repeat = self.replay(('2.345', '4.567'))
        read_log = reader.read_log

        def replace(path, batch, plan):
            result = read_log(path, batch, plan)
            path.write_text('replacement', encoding='utf-8')
            return result

        with patch.object(reader, 'read_log', replace), self.assertRaisesRegex(ValueError, 'changed while verifying'):
            reader.verify_replays([self.folder], [repeat], self.out)
        self.assertFalse(self.out.exists())

    def test_replay_compares_counters_revisions_and_raw_positions(self):
        for old, new, why in [(',215,0', ',216,0', 'seat'), (',53,3,', ',53,4,', 'ContentRevision'),
                              ('1049:0:-', '1048:0:-', 'snapshot'), ('0:0:1:1', '0:0:2:1', 'snapshot')]:
            repeat = self.replay((old, new))
            with self.subTest(old=old), self.assertRaisesRegex(ValueError, why):
                reader.verify_replays([self.folder], [repeat], self.out)
            self.assertFalse(self.out.exists())

    def test_surviving_seats_and_strict_cutoffs(self):
        self.run_reader([self.lines[0].replace('72000', '60000'), *self.lines])
        with self.out.open(encoding='utf-8') as stream:
            first, second = csv.DictReader(stream)
        self.assertEqual((first['Run'], first['Seat'], first['Units'], first['Population']), (self.key, '0', '5', '5'))
        for row, expected in [(first, ('1', '1', '1', '0')), (second, ('2', '0', '0', '1'))]:
            self.assertEqual((row['WoundedIdleHome'], row['ReadyU08'], row['B06'], row['B07']), expected)
            self.assertEqual((row['Balance'], row['LastHit']), ('50', '4230'))
        with self.assertRaises(FileExistsError):
            self.run_reader(self.lines)

    def test_missing_duplicate_or_mismatched_log(self):
        for bad in (self.lines[1:], self.lines + self.lines[:1], self.lines[:-1],
                    self.lines + [self.lines[0].replace('seat=0', 'seat=00')],
                    self.lines[:-1] + [self.lines[-1].replace('2.345', '3.111')]):
            with self.assertRaises(ValueError):
                self.run_reader(bad)
            self.assertFalse(self.out.exists())

    def test_unknown_building_cannot_imply_a_lost_factory(self):
        with self.assertRaisesRegex(ValueError, 'unknown building'):
            self.run_reader([line.replace('TAI_B07', 'TAI_B99') for line in self.lines])
        self.assertFalse(self.out.exists())

    def test_reject_unmodeled_health_research(self):
        report = self.folder / 'index.json'
        old, new = ',2,0,-,2,FED_U03=', ',2,1,FED_T07,2,FED_U03='
        report.write_text(report.read_text().replace(old, new))
        with self.assertRaisesRegex(ValueError, 'unsupported age or research'):
            self.run_reader([s.replace(old, new) for s in self.lines])
        self.assertFalse(self.out.exists())

    def test_mixed_invalid_or_ambiguous_positions(self):
        for old, new in [('seat=0', 'seat=1'), (self.key, 'OPEN_2_002.2'), ('FED_B01:500', 'FED_B01:499'),
                         ('FED_B06', 'FED_B01'), ('FED_U08', 'ARC_U08'), ('10:TAI', '3:TAI'),
                         ('TAI_U03:43', 'TAI_U03:47'), ('|14:TAI_U02:125:0:0:-', ''), ('0:0:1:1', '0:0:1')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.run_reader([s.replace(old, new) for s in self.lines[:2]] + self.lines[2:])
            self.assertFalse(self.out.exists())

    def test_explicit_bounds_for_unknown_disciple_rank(self):
        self.log.write_text('\n'.join(self.lines).replace('TAI_U03:43', 'TAI_U03:47'), encoding='utf-8')
        reader.export([self.folder], self.out, wounded_bounds=True)
        with self.out.open(encoding='utf-8') as stream:
            first, second = csv.DictReader(stream)
        self.assertNotIn('WoundedIdleHome', second)
        self.assertEqual((first['WoundedIdleHomeMin'], first['WoundedIdleHomeMax']), ('1', '1'))
        self.assertEqual((second['WoundedIdleHomeMin'], second['WoundedIdleHomeMax']), ('1', '2'))
        self.assertEqual((second['Population'], second['ReadyU08'], second['B07']), ('5', '0', '1'))

    def test_bounds_still_reject_impossible_health(self):
        self.log.write_text('\n'.join(self.lines).replace('TAI_U03:43', 'TAI_U03:187'), encoding='utf-8')
        with self.assertRaisesRegex(ValueError, 'impossible health'):
            reader.export([self.folder], self.out, wounded_bounds=True)
        self.assertFalse(self.out.exists())


if __name__ == '__main__':
    unittest.main()
