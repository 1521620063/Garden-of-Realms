"""Verify OPEN guard positions in paired UE reports and trace logs."""
import csv
import json
from pathlib import Path
import tempfile
import unittest

from TestBalance import sample
import ReadOpenGuards as guards


class GuardSnapshots(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.folder = Path(root.name) / 'Trace'
        self.folder.mkdir()
        self.log = self.folder.parent / 'Logs/Trace.log'
        self.log.parent.mkdir()
        self.out = self.folder.parent / 'Guards.csv'
        game, seats = sample()
        key = 'OPEN_2_002.1'
        game.update(Run=key, RulesVersion='53', Steps='25000')
        seats[0].update(Run=key, TimePlayed='25000')
        seats[1].update(Run=key, TimePlayed='24000', Faction='TAI', UnitCounts='TAI_U03=2')
        records = ['Q03 seat,' + ','.join(s.values()) for s in seats] + ['Q03 game,' + ','.join(game.values())]
        messages = ['Balance rows=75 runs=310 counts=200/60/40/10', *records]
        test = dict(fullTestPath='GardenOfRealms.RealmBalance.Schedule', state='Success', errors=0,
                    entries=[{'event': {'message': m}} for m in messages])
        (self.folder / 'index.json').write_text(json.dumps(dict(tests=[test], failed=0, notRun=0, inProcess=0)))
        prefix = f'[0]LogTemp: Display: Q03 positions {key} step='
        # OPEN_4_004.2, step 72000. Four FED defenders share one column.
        self.lines = [
            prefix + '24000 seat=1',
            prefix + '24000 seat=0 7:FED_B01:5514:18369:-44346:-',
            prefix + '12000 seat=1 8:TAI_B01:5500:200:4000:-|9:TAI_U03:171:-850:550:-|10:TAI_U08:102:550:50:-',
            prefix + '12000 seat=0 98:FED_U06:215:19419:-41146:-|287:FED_U06:208:19419:-41146:-|'
            '469:FED_U03:135:19419:-41146:-|476:FED_U04:125:19419:-41146:-|7:FED_B01:5514:18369:-44346:-|'
            '19:FED_U06:186:18369:-40646:-|20:FED_U06:185:18369:-40646:-|21:FED_U05:115:18369:-40646:-'
        ] + ['[1]LogAutomationController: ' + m for m in records]

    def export(self, lines):
        self.log.write_text('\n'.join(lines), encoding='utf-8')
        guards.export([self.folder], self.out)

    def test_groups_by_seat_step_and_position(self):
        self.export(self.lines)
        with self.out.open(encoding='utf-8') as stream:
            rows = list(csv.reader(stream))
        self.assertEqual(rows[0], ('Run RunId Step Seat Faction Guards DistinctSites Stacked StackedGroups LargestGroup '
                                   'DefenseUnits DefenseStacked').split())
        self.assertEqual(rows[1:], [
            'OPEN_2_002.1 Trace 12000 0 FED 6 2 6 2 4 6 6'.split(),
            'OPEN_2_002.1 Trace 12000 1 TAI 2 2 0 0 1 2 0'.split(),
            'OPEN_2_002.1 Trace 24000 0 FED 0 0 0 0 0 0 0'.split(),
        ])
        with self.assertRaises(FileExistsError):
            self.export(self.lines)

    def test_ignore_wrong_role_order_grid_or_side(self):
        self.lines[1] += ('|1:FED_U02:120:19419:-41146:-|2:FED_U09:230:19419:-41146:-|3:FED_U07:310:19419:-41146:0:0:3:4'
                          '|4:FED_U03:135:19418:-41146:-|5:FED_U03:135:19419:-41147:-|6:FED_U03:135:19419:-47546:-'
                          '|11:FED_U03:135:19769:-41146:-|12:FED_U07:310:19419:-41146:-')
        self.export(self.lines)
        with self.out.open(encoding='utf-8') as stream:
            self.assertEqual(list(csv.reader(stream))[-1][5:], ['1', '1', '0', '0', '1', '5', '0'])

    def test_defense_circle_includes_off_grid_stacks_and_stops_at_42m(self):
        idle = [('NGT_U03', 100, 100, '地', x, y)
                for x, y in [(0, 4200), (0, 4200), (0, 4201), (0, 4201), (-1050, 3200)]]
        idle.append(('NGT_U03', 100, 100, '空', -1050, 3200))
        self.assertEqual(guards.groups((0, 0), idle), (1, 1, 0, 0, 1, 3, 2))

    def test_reject_incomplete_trace_and_invalid_entities(self):
        for bad in (self.lines[1:], self.lines + self.lines[1:2], self.lines[:-1],
                    [self.lines[0] + ' 8:TAI_B01:500:200:4000:-', *self.lines[1:]]):
            with self.assertRaises(ValueError):
                self.export(bad)
            self.assertFalse(self.out.exists())
        for old, new in [('TAI_B01', 'TAI_B06'), ('9:TAI_U03', '8:TAI_U03'), ('TAI_U03:171', 'TAI_U03:999'),
                         ('TAI_U08', 'ARC_U08'), ('FED_U06', 'FED_U99')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.export([line.replace(old, new) for line in self.lines])
            self.assertFalse(self.out.exists())


if __name__ == '__main__':
    unittest.main()
