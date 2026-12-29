"""Build the playable bridge from the original BAY span and its two offset approaches."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_parts import export_piece, reset
from realm_bay import bridge
from realm_geometry import Model

reset()
sample = bridge()
road = Model('BAY_Span')
road.part = 'Lower'
# The playfield follows Y, with a dogleg beneath each bridge approach.
stations = [(-28, -9.2), (-14, -9.2), (-5, 0), (5, 0), (14, -9.2), (28, -9.2)]


def strip(a, b, center, width, z, height, mat):
    points = [(x + center + side * width / 2, y, level)
              for level in (z - height, z) for y, x in (a, b) for side in (-1, 1)]
    road.add(points, [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4),
                      (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)], mat)


for a, b in zip(stations, stations[1:]):
    strip(a, b, 0, 6.6, 0, .32, 'slate')
    for s in (-1, 1):
        strip(a, b, s * 3.07, .16, .018, .02, 'gold')
    for i in range(0, b[0] - a[0] - 1, 2):
        def at(d):
            return a[0] + d, a[1] + (b[1] - a[1]) * d / (b[0] - a[0])
        strip(at(i + .28), at(i + 1.11), 0, .13, .02, .02, 'stone')

road.part = 'Signal'
road.box((0, 0, 1.56), (.29, .29, 3.12), 'track')
road.box((0, 0, 3.02), (1.05, .96, 1.07), 'amber', .12)
road.box((0, 0, 3.68), (1.35, 1.25, .27), 'gold', .06)
road.box((0, 0, 2.35), (1.28, 1.17, .21), 'gold', .06)
road.rod((0, 0, 3.8), (0, 0, 4.33), .54, 'track', .03, n=7)

for key, model in [('Deck', sample), ('Arch', sample), ('Lower', road), ('Signal', road)]:
    export_piece(model, key, [key], (0, 0, 0), 'Span', 'BAY_Span_')
