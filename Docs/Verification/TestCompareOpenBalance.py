"""Exercise paired OPEN comparisons using the same exports as the balance archive."""
from copy import deepcopy
import csv
from pathlib import Path
import tempfile
import unittest

import CheckBalance as audit
import CompareOpenBalance as compare
from TestBalance import sample


class PairedReports(unittest.TestCase):
    def setUp(self):
        self.plan = {}
        self.runs = {}
        for n in (2, 3):
            game, seats = sample(n)
            self.plan[game['Run']] = audit.CIVS[:n]
            self.runs[game['Run']] = game, seats
        self.key = 'OPEN_2_001.1'
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.before = Path(self.temp.name) / 'before'
        self.after = Path(self.temp.name) / 'after'
        self.export(self.before)

    def export(self, folder):
        audit.export(folder, self.runs, dict.fromkeys(self.runs, folder.name), folder.name, audit.audit(self.runs, self.plan))

    def paired(self, **options):
        self.export(self.after)
        return compare.compare(self.before, self.after, self.plan, **options)

    def test_ignore_elapsed_and_order_only(self):
        game, seats = self.runs[self.key]
        game['Seconds'] = '8.5'
        seats.reverse()
        rows = self.paired(changed_faction='TAI')
        self.assertEqual([(r['Before'], r['After'], r['SameReport']) for r in rows], [('FED', 'FED', 1)] * 2)

    def test_changed_seat_in_control_must_fail_even_if_winner_matches(self):
        self.runs[self.key][1][0]['Orders'] = '300'
        with self.assertRaisesRegex(ValueError, 'control'):
            self.paired(changed_faction='TAI')

    def test_reject_swapped_controller(self):
        game, seats = self.runs[self.key]
        game['Winner'] = '1'
        seats[0]['Seat'], seats[1]['Seat'] = '1', '0'
        with self.assertRaisesRegex(ValueError, 'controller'):
            self.paired()

    def test_timeout_is_not_a_winner_and_replay_can_resolve_it(self):
        game, seats = self.runs[self.key]
        game.update(Steps='72000', Alive='2', Result='Timeout', Winner='-1')
        for s in seats:
            s.update(TimePlayed='72000', CoreHP='50', Status='Alive', BuildingsLost='0', BuildingsDestroyed='0')
        timed, _ = self.paired()
        self.assertEqual((timed['Before'], timed['After'], timed['SameReport']), ('FED', 'Timeout', 0))
        resolved, _ = compare.compare(self.after, self.before, self.plan)
        self.assertEqual((resolved['Before'], resolved['After']), ('Timeout', 'FED'))

    def test_draw_has_no_winning_faction(self):
        game, seats = self.runs[self.key]
        game.update(Result='Draw', Winner='-1', Alive='0')
        for s in seats:
            s.update(Status='Draw', CoreHP='0', BuildingsLost='1', BuildingsDestroyed='1',
                     FirstCoreHit='2210', CoreHits='2')
        draw, _ = self.paired()
        self.assertEqual((draw['Before'], draw['After']), ('FED', 'Draw'))

    def test_outcome_uses_faction_not_spawn_or_controller(self):
        game, seats = self.runs[self.key]
        game.update(Winner='1')
        for k in ('Status', 'CoreHP', 'BuildingsDestroyed', 'BuildingsLost', 'CoreHits', 'FirstCoreHit'):
            seats[0][k], seats[1][k] = seats[1][k], seats[0][k]
        seats[1]['Rejected'] = '2'
        changed, _ = self.paired(changed_faction='ARC')
        self.assertEqual((changed['Before'], changed['After'], changed['Rejected']), ('FED', 'ARC', 2))

    def test_subset_requires_explicit_request(self):
        self.runs.pop(self.key)
        with self.assertRaisesRegex(ValueError, 'incomplete'):
            self.paired()
        row, = compare.compare(self.before, self.after, self.plan, subset=True)
        self.assertEqual(row['Run'], 'OPEN_3_001.1')
        with self.assertRaisesRegex(ValueError, 'incomplete'):
            compare.compare(self.after, self.before, self.plan, subset=True)

    def test_different_rules_and_content_are_not_paired(self):
        for field in ('RulesVersion', 'ContentRevision'):
            with self.subTest(field=field):
                trial = self.after / field
                original = deepcopy(self.runs)
                for game, _ in self.runs.values():
                    game[field] = '99'
                self.export(trial)
                self.runs = original
                with self.assertRaisesRegex(ValueError, 'revision'):
                    compare.compare(self.before, trial, self.plan)

    def test_reject_mixed_builds_wrong_seed_duplicates_and_orphans(self):
        for name, column in [('Games', 'BuildId'), ('Games', 'Seed'), ('Games', ''), ('Seats', 'Run')]:
            with self.subTest(name=name, column=column):
                trial = self.after / (name + column)
                self.export(trial)
                path = trial / (name + '.csv')
                with path.open(newline='', encoding='utf-8') as f:
                    header, *rows = csv.reader(f)
                if column:
                    rows[0][header.index(column)] = 'other'
                else:
                    rows.append(rows[0])
                with path.open('w', newline='', encoding='utf-8') as f:
                    csv.writer(f).writerows([header, *rows])
                with self.assertRaises(ValueError):
                    compare.compare(self.before, trial, self.plan)


if __name__ == '__main__':
    unittest.main()
