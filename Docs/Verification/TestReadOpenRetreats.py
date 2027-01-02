"""Verify OPEN retreat groups using a matching report and trace log."""
import csv
import json
from pathlib import Path
import tempfile
import unittest

from TestBalance import sample
import ReadOpenRetreats as reader


class RetreatSnapshots(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.folder = Path(root.name) / 'Trace'
        self.folder.mkdir()
        self.log = self.folder.parent / 'Logs/Trace.log'
        self.log.parent.mkdir()
        self.out = self.folder.parent / 'Retreats.csv'
        game, seats = sample()
        key = 'OPEN_2_004.1'
        game.update(Run=key, RulesVersion='53', Steps='25000')
        seats[0].update(Run=key, TimePlayed='25000')
        seats[1].update(Run=key, TimePlayed='24000', Faction='NGT', UnitCounts='NGT_U03=2')
        records = ['Q03 seat,' + ','.join(s.values()) for s in seats] + ['Q03 game,' + ','.join(game.values())]
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *records]
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        (self.folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        prefix = f'[0]LogTemp: Display: Q03 positions {key} step='
        self.lines = [
            prefix + '24000 seat=1',
            prefix + '24000 seat=0 1:FED_B01:1750:-200:0:-|2:FED_U01:102:0:0:-|3:FED_U03:1:1050:0:-|4:FED_U02:1:0:0:0:0:0:1',
            prefix + '12000 seat=1 7:NGT_B01:400:0:0:-|8:NGT_U03:36:0:0:-|9:NGT_U03:37:0:0:-',
            prefix + '12000 seat=0 2:FED_U01:101:1049:0:-|3:FED_U03:40:1049:0:-|1:FED_B01:2000:-200:0:-|'
            '4:FED_U02:3:-200:3:-|5:FED_U03:1:-200:3:-|6:FED_U03:1:-200:4:-'
        ] + ['[1]LogAutomationController: ' + m for m in records]

    def export(self, lines):
        self.log.write_text('\n'.join(lines), encoding='utf-8')
        reader.export([self.folder], self.out)

    def test_exact_groups_strict_cutoffs_and_elimination(self):
        self.export(self.lines)
        with self.out.open(encoding='utf-8') as stream:
            rows = list(csv.reader(stream))
        self.assertEqual(rows[0], 'Run RunId Step Seat Faction WoundedIdleHome DistinctSites Stacked LargestGroup'.split())
        self.assertEqual(rows[1:], [
            'OPEN_2_004.1 Trace 12000 0 FED 5 3 4 2'.split(),
            'OPEN_2_004.1 Trace 12000 1 NGT 1 1 0 1'.split(),
            'OPEN_2_004.1 Trace 24000 0 FED 0 0 0 0'.split(),
        ])
        with self.assertRaises(FileExistsError):
            self.export(self.lines)

    def test_partial_duplicate_or_unmatched_trace(self):
        for lines in (self.lines[1:], self.lines + self.lines[1:2], self.lines[:-1],
                      [self.lines[0] + ' 7:NGT_B01:400:0:0:-', *self.lines[1:]]):
            with self.assertRaises(ValueError):
                self.export(lines)
            self.assertFalse(self.out.exists())

    def test_invalid_entities_fail_before_writing(self):
        for old, new in [('1:FED_B01', '1:FED_B06'), ('3:FED_U03', '2:FED_U03'), ('FED_U01', 'NGT_U01'),
                         ('NGT_U03', 'NGT_U99'), ('FED_U02:3', 'FED_U02:999'), ('1049:0:-', '1049:0:0')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.export([line.replace(old, new) for line in self.lines])
            self.assertFalse(self.out.exists())


if __name__ == '__main__':
    unittest.main()
