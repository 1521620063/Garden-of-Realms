"""TAI_B01. Two upturned roofs framing an open court. +X faces the stairs."""
import json
from math import pi, sin, cos
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE

COLORS = dict(patina='396963', silk='EEE9D7', lacquer='AC5343')
PALETTE.update(COLORS)
PIVOTS = dict(Base=(0, 0, 0), Upper=(-3, 0, 2), Lower=(2.6, 0, 1.2),
              Door=(3.14, .59, 2.46), Bell=(3.81, 3.52, 4.3),
              Sweeper=(.35, 2.21, 1.2), Jade=(0, 0, .73),
              Beacon=(-3, 0, 6.92), Crack=(-3, 0, 2), Thread=(0, 0, 1))


def mountain_gate():
    m = Model('TAI_B01_Mesh')
    m.sockets = dict(Exit=(8.5, 0, 0), Beacon=PIVOTS['Beacon'])
    m.colliders = [((-.48, 0, .58), (8.34, 8.68, 1.16)),
                   ((-3, 0, 3.17), (2.74, 7.28, 3.97))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((-.42, 0, .48), (8.1, 8.25, .96), 'graphite', .27, taper=.87)
    box((-.46, 0, 1.04), (8.25, 8.5, .32), 'stone', .11)
    box((-3, 0, 1.58), (3.46, 8.21, .84), 'slate', .15, taper=.91)
    for i in range(6):
        box((3.55+i*.42, 0, 1.1-i*.2), (.48, 2.63, .2), 'silk', .035)
    for s in (-1, 1):
        for j in range(5):
            h = 2.25 - .27*j
            rod((-3.8+1.56*j, 4*s, 0), (-3.8+1.56*j, 4*s, h),
                1.16, 'slate' if j % 2 else 'steel', .68, 6)
        box((.23, s*3.24, 1.5), (3.42, .22, .61), 'lacquer')
        box((.23, s*3.24, 1.85), (3.72, .3, .16), 'silk')
        rod((-1.12, s*4, 1.3), (-.72, s*4.66, 3.21), .25, 'earth', .12, 7)
        for j in range(3):
            rod((-.84, s*4.34, 2.19), (-.21+j*.44, s*(4.52-j*.22), 1.24), .13, 'bark', .06, 6)
            m.ball((-.21-j*.38, s*(4.52-j*.21), 2.61+j*.49),
                   (1.08-j*.15, .92, .48), 'leaf' if j == 1 else 'moss', detail=1)
    m.part = 'Jade'
    m.arc((0, 0, .73), 5.33, .32, 'mint', pi*.48, pi*1.04, 22)
    m.part = 'Thread'
    m.arc((0, 0, 1), 5.51, .074, 'gold', pi*.48, pi*1.04, 22)

    for part, (x, _, floor), width, peak in (
            ('Upper', PIVOTS['Upper'], 4.96, 6.33), ('Lower', PIVOTS['Lower'], 4.26, 5.02)):
        m.part = part
        for s in (-1, 1):
            for y in (1.4, width-.93):
                rod((x+.61, y*s, floor), (x+.61, y*s, peak-.78), .195, 'lacquer', .165, 8)
                rod((x+.61, y*s, floor), (x+.61, y*s, floor+.36), .28, 'gold', .22, 8)
            box((x, s*(width-1.75), (floor+peak-.84)/2), (1.5, 1.83, peak-.84-floor), 'silk')
        box((x, 0, peak-1.07), (1.94, width*1.85, .32), 'bark')
        if part == 'Upper':
            box((x, 0, 3.46), (1.4, 3.24, 2.94), 'lacquer')
            box((x+.74, 0, 3.68), (.14, 1.25, 1.25), 'gold', .03, (pi/4, 0, 0))
        for s in (-1, 1):
            def tile(t, v):
                return (x+s*1.56*v, t*(width-.73+.73*v), peak-1.04*v*(1.63-.63*v)+.92*t**4*(.44+.56*v))

            for i in range(-8, 8):
                a, b = i/8, (i+1)/8
                strip = [tile(t, v) for v in (0, .46, 1) for t in (a, b)]
                m.add(strip+[(u, y, z-.16) for u, y, z in strip],
                      [(0, 1, 3, 2), (2, 3, 5, 4), (6, 8, 9, 7), (8, 10, 11, 9),
                       (0, 6, 7, 1), (4, 5, 11, 10), (0, 2, 8, 6), (2, 4, 10, 8),
                       (1, 7, 9, 3), (3, 9, 11, 5)], 'patina')
                rod(tile(a, 1), tile(b, 1), .077, 'gold', n=6)
                if s == 1:
                    rod(tile(a, 0), tile(b, 0), .125, 'silk', n=6)
                if i % 2 == 0:
                    rod(tile(a, 0), tile(a, .46), .054, 'glass', n=5)
                    rod(tile(a, .46), tile(a, 1), .054, 'glass', n=5)
    m.part = 'Beacon'
    rod((-3, 0, 6.32), (-3, 0, 6.8), .46, 'gold', .17)
    m.ball((-3, 0, 7.08), (.45, .45, .72), 'lamp', detail=1)
    m.part = 'Door'
    box((3.14, .59, 2.46), (.22, 1.18, 2.52), 'lacquer')
    for z in (1.58, 3.32):
        box((3.27, .59, z), (.09, 1.16, .12), 'gold')
    m.ball((3.32, .26, 2.41), (.14, .14, .14), 'amber', detail=1)
    m.part = 'Bell'
    rod((3.81, 3.52, 4.38), (3.81, 3.52, 3.87), .045, 'earth')
    rod((3.81, 3.52, 3.91), (3.81, 3.52, 3.5), .13, 'gold', .31)
    rod((3.81, 3.52, 3.56), (3.81, 3.52, 3.07), .048, 'lacquer', .092)
    m.part = 'Sweeper'
    rod((.35, 2.21, 1.2), (.35, 2.21, 2.23), .35, 'silk', .2, 7)
    m.ball((.35, 2.21, 2.46), (.24, .24, .28), 'graphite', detail=1)
    rod((.35, 2.21, 2.16), (.61, 1.89, 1.95), .13, 'silk')
    rod((.42, 2.12, 2.42), (.81, 1.44, 1.47), .048, 'wood')
    rod((.81, 1.44, 1.47), (.92, 1.28, 1.2), .078, 'horn', .22, 6)
    m.part = 'Crack'
    for s in (-1, 1):
        points = [(-3+1.56*v, s*(1.7+.31*(i % 2)), 6.44-1.04*v*(1.63-.63*v))
                  for i, v in enumerate((0, .23, .44, .67, .89, 1))]
        for a, b in zip(points, points[1:]):
            rod(a, b, .097, 'graphite', n=5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'MountainGate'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', mountain_gate)
    export_realm.reset()
    model = mountain_gate()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'MountainGate', 'TAI_B01_')
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'MountainGate.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
