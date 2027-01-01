"""Run with python -m unittest discover -s ArtSource/Tools."""
import unittest

from bay_village_letters import NAMES, strokes


class BayVillageLetters(unittest.TestCase):
    def test_tags_follow_the_engraving_in_lore(self):
        self.assertEqual(NAMES, ('鹿眠', '苇湾', '长夏', '橡实坡', '白穗', '听泉', '小满'))

    def test_complete_distinct_drawable_characters(self):
        glyphs = set()
        for char in '鹿眠苇湾长夏橡实坡白穗听泉小满':
            paths = tuple(strokes(char))
            self.assertGreaterEqual(len(paths), 3, char)
            glyphs.add(paths)
            for path in paths:
                self.assertGreaterEqual(len(path), 2, char)
                for a, b in zip(path, path[1:]):
                    self.assertNotEqual(a, b, char)
                for x, y in path:
                    self.assertTrue(-.45 <= x <= .45 and -.45 <= y <= .45, char)
        self.assertEqual(len(glyphs), 15)

    def test_row_and_column_keep_each_character_upright(self):
        for name in ('鹿眠', '苇湾', '长夏', '橡实坡', '白穗', '听泉', '小满'):
            centers = (-1.06, 0., 1.06) if len(name) == 3 else (-.53, .53)
            for vertical in (False, True):
                inscription = tuple(strokes(name, vertical))
                self.assertTrue(inscription, name)
                paths = iter(inscription)
                for char, center in zip(name, centers):
                    for stroke in strokes(char):
                        placed = next(paths)
                        self.assertEqual(len(placed), len(stroke))
                        for (u, v), (x, y) in zip(stroke, placed):
                            self.assertAlmostEqual(x, u if vertical else u+center)
                            self.assertAlmostEqual(y, v-center if vertical else v)
                self.assertIsNone(next(paths, None))

    def test_small_has_downstroke_and_left_hook(self):
        # A reflected engraving would turn the hook on 小 to the right.
        paths = tuple(strokes('小满', vertical=True))
        self.assertTrue(paths)
        first = paths[0]
        self.assertAlmostEqual(first[0][0], 0.)
        self.assertGreater(first[0][1], .9)
        self.assertLess(first[-2][1], .16)
        self.assertLess(first[-1][0], -.08)
        self.assertGreater(first[-1][1], first[-2][1])

    def test_unknown_name_cannot_silently_lose_a_letter(self):
        with self.assertRaises(KeyError):
            tuple(strokes('鹿?'))


if __name__ == '__main__':
    unittest.main()
