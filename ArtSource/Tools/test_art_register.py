"""Run with Python and Pillow. All negative cases alter in-memory copies only."""
from copy import deepcopy
import unittest

import check_art_register as art


class ArtRegisterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.meshes = art.exports()
        cls.briefs = art.table('Docs/Data/AnimationBriefs.csv', 'ObjectId')
        cls.register = art.table('ArtSource/AssetRegister.csv', 'Key')
        cls.actions = art.table('Docs/Verification/M07-ActionIndex.csv', 'ObjectId')

    def test_actual_inventory(self):
        self.assertEqual(art.check(), (135, 195, 71, 9, 1469))

    def test_missing_socket(self):
        path, mesh = deepcopy(self.meshes['FED_U01_Mesh'])
        del mesh['Socket']['Cargo']
        with self.assertRaisesRegex(ValueError, 'Cargo'):
            art.check_mesh(path, mesh, self.briefs['FED_U01'])

    def test_wrong_blend_and_export_settings(self):
        path, mesh = self.meshes['EMR_B03_Mesh']
        for field, value in [('Source', 'EMR_U09_Mesh.blend'), ('Scale', 1),
                             ('Forward', '-X'), ('LOD', [1, .52]), ('License', 'unknown')]:
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, field):
                art.check_mesh(path, {**mesh, field: value}, self.briefs['EMR_B03'])

    def test_missing_workshop_part(self):
        path, mesh = deepcopy(self.meshes['EMR_B03_Mesh'])
        mesh['MovingParts'].remove('Curtain')
        with self.assertRaisesRegex(ValueError, 'Curtain'):
            art.check_mesh(path, mesh, self.briefs['EMR_B03'])

    def test_missing_landmark_and_duplicate_export(self):
        missing = dict(self.meshes)
        del missing['BAY_Station_Mesh']
        with self.assertRaisesRegex(ValueError, 'BAY_Station_Mesh'):
            art.check_keys('exports', missing, set(self.meshes))
        with self.assertRaisesRegex(ValueError, 'BAY_Station_Mesh'):
            art.unique(['BAY_Station_Mesh'] * 2, 'exports')

    def test_swapped_icon_sources(self):
        row = self.register['FED_U01_Icon']
        other = self.register['FED_U02_Icon']
        with self.assertRaisesRegex(ValueError, 'Source'):
            art.check_icon({**row, 'Source': other['Source']})

    def test_missing_motion_and_broken_evidence(self):
        brief, action = self.briefs['FED_U01'], self.actions['FED_U01']
        headings = art.headings()
        for column in ('RigFamilyZh', 'IdleZh', 'MoveOrBuildZh', 'ActionZh', 'HitAndExitZh'):
            with self.subTest(column=column), self.assertRaisesRegex(ValueError, column):
                art.check_action({**brief, column: ' '}, action, headings)
        for column in ('Runtime', 'Test', 'Evidence'):
            with self.subTest(column=column), self.assertRaisesRegex(ValueError, column):
                art.check_action(brief, {**action, column: 'missing'}, headings)


if __name__ == '__main__':
    unittest.main()
