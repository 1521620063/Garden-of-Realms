"""Verify OPEN siege columns against paired UE reports and trace logs."""
import csv
import json
from pathlib import Path
import tempfile
import unittest

from TestBalance import sample
import ReadOpenColumns as columns


class ColumnSnapshots(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.folder = Path(root.name) / 'Trace'
        self.folder.mkdir()
        self.log = self.folder.parent / 'Logs/Trace.log'
        self.log.parent.mkdir()
        self.out = self.folder.parent / 'Columns.csv'
        game, seats = sample(4)
        game.update(Result='Timeout', Steps='72000', Winner='-1', Alive='3')
        for seat in seats[:3]:
            seat.update(Status='Alive', CoreHP='500', TimePlayed='72000', BuildingsLost='0', BuildingsDestroyed='0')
        seats[0].update(BuildingsDestroyed='1', UnitCounts='FED_U08=2')
        seats[3].update(TimePlayed='36000')
        records = []
        for result, roster in [(game, seats), sample()]:
            records.extend('Q03 seat,' + ','.join(s.values()) for s in roster)
            records.append('Q03 game,' + ','.join(result.values()))
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *records]
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        (self.folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        self.lines = []
        for step in (24000, 36000, 48000, 60000, 72000):
            prefix = f'[0]LogTemp: Display: Q03 positions OPEN_4_001.1 step={step} seat='
            self.lines.append(prefix + '0 1:FED_B01:500:0:0:-|2:FED_U08:89:9000:0:0:0:1:1|3:FED_U08:295:-9001:0:-|'
                              '4:FED_U06:186:5000:0:0:0:1:1|5:FED_U06:185:-9001:0:-|6:FED_U02:125:-5001:0:0:0:1:1')
            for i, faction, x, y in [(1, 'ARC', 30000, 0), (2, 'TAI', 9000, 3200)]:
                self.lines.append(prefix + f'{i} {i}0:{faction}_B01:500:{x}:{y}:-' +
                                  ''.join(f'|{i}{n}:{faction}_U03:120:0:0:-' for n in range(1, 6)))
            self.lines.append(prefix + '3' + (' 30:EMR_B01:900:-9001:1:-' if step < 36000 else ''))
        self.lines[0] += '|7:FED_U08:88:-9001:1:-|8:FED_U06:620:-13002:0:-'
        self.lines.extend('[1]LogAutomationController: ' + m for m in records)

    def export(self, lines):
        self.log.write_text('\n'.join(lines), encoding='utf-8')
        columns.export([self.folder], self.out)

    def test_count_each_ready_gun_once_against_all_live_cores(self):
        self.export(reversed(self.lines))
        with self.out.open(encoding='utf-8') as stream:
            header, *rows = csv.reader(stream)
        self.assertEqual(header, ('Run Report Step Seat Faction Alive CoreHP ReadyU06 ReadyU08 Away NearU06 '
                                  'NearEscort InCoreRange ClosestCoreCm').split())
        self.assertEqual(len(rows), 16)
        self.assertEqual(rows[0], 'OPEN_4_001.1 Trace 24000 0 FED 4 500 2 2 1 1 2 2 1'.split())
        self.assertEqual(rows[3], 'OPEN_4_001.1 Trace 24000 3 EMR 4 900 0 0 0 0 0 0 -'.split())
        self.assertEqual(rows[4], 'OPEN_4_001.1 Trace 36000 0 FED 3 500 1 2 1 1 2 1 3200'.split())
        self.assertEqual(rows[-1], 'OPEN_4_001.1 Trace 72000 2 TAI 3 500 0 0 0 0 0 0 -'.split())
        with self.assertRaises(FileExistsError):
            self.export(self.lines)

    def test_role_distance_and_base_range(self):
        self.lines[4] = self.lines[4].replace('FED_U02:125', 'FED_U05:115')
        self.lines[6] = self.lines[6].replace('9000:3200', '9001:3200')
        self.export(self.lines)
        with self.out.open(encoding='utf-8') as stream:
            row = list(csv.DictReader(stream))[4]
        self.assertEqual((row['NearEscort'], row['InCoreRange'], row['ClosestCoreCm']), ('1', '0', '3200'))

    def test_reject_incomplete_or_inconsistent_trace_before_writing(self):
        for bad in (self.lines[1:], self.lines + self.lines[:1], self.lines[:-1], self.lines[:7] + self.lines[8:],
                    self.lines[:7] + [self.lines[3].replace('24000', '36000')] + self.lines[8:]):
            with self.assertRaises(ValueError):
                self.export(bad)
            self.assertFalse(self.out.exists())
        for old, new in [('1:FED_B01', '10:FED_B01'), ('FED_B01', 'FED_B02'), ('FED_U08:89', 'FED_U08:999'),
                         ('FED_U06', 'ARC_U06'), ('FED_U06', 'FED_U99'), ('FED_U06', 'bad')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.export([self.lines[0].replace(old, new), *self.lines[1:]])
            self.assertFalse(self.out.exists())

    def test_reject_unknown_building_in_intermediate_snapshot(self):
        self.lines[0] += '|9:FED_B99:100:100:100:-'
        with self.assertRaisesRegex(ValueError, 'unknown building'):
            self.export(self.lines)
        self.assertFalse(self.out.exists())


if __name__ == '__main__':
    unittest.main()
