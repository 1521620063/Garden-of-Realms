"""Check the separation of controller, spawn and faction outcomes on OPEN."""
import unittest

import CheckBalance as audit
import ReviewOpenBalance as review
from TestBalance import sample


class RotationReview(unittest.TestCase):
    def setUp(self):
        self.plan = audit.schedule()

    @staticmethod
    def game(order, winner, swap=False, result='Victory'):
        game, seats = sample(len(order))
        game.update(Result=result, RulesVersion='53')
        for spawn, faction in enumerate(order):
            seats[spawn].update(Faction=faction, Spawn=str(spawn), Seat=str(spawn ^ int(swap)),
                                Status='Winner' if result == 'Victory' and faction == winner else 'Out',
                                FirstCoreHit='0' if faction == 'ARC' else '2500')
        return game, seats

    def paired(self, other, swap):
        return {'OPEN_2_001.1': self.game(('FED', 'ARC'), 'FED'),
                'OPEN_2_005.1': self.game(('ARC', 'FED'), other, swap)}

    def test_controller_and_spawn_can_disagree(self):
        record, = review.compare(self.paired('ARC', True))
        self.assertEqual((record['Pattern'], record['Controller']), ('Spawn:0', 'Split'))
        record, = review.compare(self.paired('FED', True))
        self.assertEqual((record['Pattern'], record['Controller']), ('Faction:FED', 'Seat:0'))
        self.assertEqual((record['NoCoreHitA'], record['NoCoreHitB']), (0, 2))

    def test_seat_order_does_not_decide_the_winner(self):
        runs = self.paired('ARC', False)
        for _, seats in runs.values():
            seats.reverse()
        record, = review.compare(runs)
        self.assertEqual((record['Pattern'], record['Controller']), ('Spawn:0', 'Seat:0'))

    def test_non_victories_and_incomplete_pairs_have_no_direction(self):
        for result in ('Draw', 'Timeout', 'Incomplete'):
            runs = self.paired('FED', False)
            if result == 'Incomplete':
                del runs['OPEN_2_005.1']
            else:
                runs['OPEN_2_005.1'] = self.game(('ARC', 'FED'), None, result=result)
            record, = review.compare(runs)
            self.assertEqual(record['Controller'], '-')
            self.assertEqual(record['Pattern'], result)
            self.assertEqual(record['NoCoreHitA'], '-')
            self.assertEqual(record['NoCoreHitB'], '-')

    def test_extra_requests_require_complete_duels(self):
        runs = self.paired('FED', True)
        self.assertEqual(review.select_extras(runs, self.plan, 11), [])
        for key, factions in self.plan.items():
            if set(factions) == {'FED', 'ARC'}:
                runs[key] = self.game(factions, 'FED')
        self.assertEqual(review.select_extras(runs, self.plan, 11), ['OPEN_2_001.11'])
        self.assertEqual(set(audit.schedule('+'.join(review.select_extras(runs, self.plan, 11)))),
                         {'OPEN_2_001.11', 'OPEN_2_005.11'})
        with self.assertRaises(ValueError):
            review.select_extras(runs, self.plan, 10)

    def test_flag_timeouts_and_preserve_both_threshold_endpoints(self):
        runs = {k: self.game(v, 'FED' if int(k.split('.')[1]) <= 6 else 'ARC')
                for k, v in self.plan.items() if set(v) == {'FED', 'ARC'}}
        self.assertEqual(review.select_extras(runs, self.plan, 11), [])
        runs['OPEN_2_001.1'] = self.game(('FED', 'ARC'), None, result='Timeout')
        self.assertEqual(review.select_extras(runs, self.plan, 11), ['OPEN_2_001.11'])

    def test_batch_uses_valid_ue_records_and_exact_rotations(self):
        runs = {}
        for key, order in self.plan.items():
            game, seats = sample(len(order))
            game.update(Run=key, RulesVersion='53')
            for seat, faction in zip(seats, order, strict=True):
                seat.update(Run=key, Faction=faction, UnitCounts=f'{faction}_U03=2')
            audit.validate(game, seats, self.plan)
            runs[key] = game, seats
        mirrors = review.compare(runs)
        self.assertEqual(len(mirrors), 100)
        self.assertTrue(all(row['Controller'] == 'Seat:0' and row['Pattern'] == 'Spawn:0' for row in mirrors))
        self.assertEqual(review.select_extras(runs, self.plan, 11), [])
        for key in runs:
            if key.startswith('OPEN_2_005.'):
                game, seats = runs[key]
                seats[0]['Status'], seats[1]['Status'] = 'Out', 'Winner'
                game['Winner'] = '1'
                for name in ('CoreHP', 'BuildingsLost', 'BuildingsDestroyed'):
                    seats[0][name], seats[1][name] = seats[1][name], seats[0][name]
                audit.validate(game, seats, self.plan)
        self.assertEqual(review.select_extras(runs, self.plan, 11), ['OPEN_2_001.11'])

    def test_group_replays_include_multiplayer_timeouts_once(self):
        runs = {k: self.game(v, None, result='Timeout')
                for k, v in self.plan.items() if set(v) == {'FED', 'ARC', 'TAI'}}
        self.assertEqual(review.select_extras(runs, self.plan, 11), ['OPEN_3_001.11'])
        runs.pop('OPEN_3_001.2')
        self.assertEqual(review.select_extras(runs, self.plan, 11), [])


if __name__ == '__main__':
    unittest.main()
