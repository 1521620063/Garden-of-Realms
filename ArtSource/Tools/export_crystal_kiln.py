"""Taixu crystal kiln. Blender -Y faces the puppet dock. Dimensions in metres."""
import json
from math import pi, cos, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Frame=(0, 0, .38), Roof=(0, 1.82, 4.1),
              Furnace=(-1.74, -1.73, .38), Bricks=(-1.74, -1.73, .38),
              Lid=(-1.74, -.63, 3.37), Bucket=(0, -3.49, 1.75),
              Crystals=(0, -3.49, 1.53), Cable=(0, -3.49, 5.09), Door=(1.34, -.04, 1.65))


def tiled_roof(m):
    """Curved ridge, two flared eaves and glazed battens."""
    for side in (-1, 1):
        def tile(t, v):
            return (t*(3.16+.73*v), 1.82+side*1.98*v,
                    5.82-1.54*v*(1.79-.79*v)+t**4*(.42+.52*v))

        for i in range(-8, 8):
            a, b = i/8, (i+1)/8
            strip = [tile(t, v) for v in (0, .43, 1) for t in (a, b)]
            m.add(strip+[(x, y, z-.17) for x, y, z in strip],
                  [(0, 1, 3, 2), (2, 3, 5, 4), (6, 8, 9, 7), (8, 10, 11, 9),
                   (0, 6, 7, 1), (4, 5, 11, 10), (0, 2, 8, 6), (2, 4, 10, 8),
                   (1, 7, 9, 3), (3, 9, 11, 5)], 'patina')
            m.rod(tile(a, 1), tile(b, 1), .084, 'gold', n=6)
            if side == 1:
                m.rod(tile(a, 0), tile(b, 0), .14, 'silk', n=7)
            if i % 2 == 0:
                for u, v in ((0, .43), (.43, 1)):
                    m.rod(tile(a, u), tile(a, v), .066, 'glass', n=5)
        m.rod((side*3.1, 1.82, 6.18), (side*3.56, 1.82, 6.65), .17, 'gold', .04)
        m.ball((side*3.71, -.13, 4.76), (.15, .15, .27), 'lamp', detail=1)


def kiln():
    m = Model('TAI_B02_Mesh')
    m.sockets = dict(Dock=(0, -5.5, 0), Exit=(0, -6.5, 0))
    m.colliders = [((0, 0, 1.45), (7.8, 7.8, 2.9))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .14), (7.84, 7.84, .28), 'slate', .11)
    box((0, 0, .32), (7.69, 7.69, .12), 'stone', .05)
    for s in (-1, 1):
        box((s*2.53, -3.87, .18), (1.88, .1, .19), 'lamp')
        box((s*3.76, 1.65, .55), (.23, 4.1, .41), 'silk')
        box((s*3.78, 1.65, .81), (.29, 4.22, .14), 'patina')
    for i in range(3):
        box((.59, -3.36-i*.23, .35-.115*i), (2.01, .27, .13), 'slate')
    m.part = 'Frame'
    box((0, 1.89, 2.12), (6.28, 3.24, 3.46), 'silk', .12)
    for x in (-3.12, -.19, 2.89):
        for y in (.11, 3.42):
            rod((x, y, .38), (x, y, 4.13), .21, 'lacquer')
            for z in (.38, 3.42):
                rod((x, y, z), (x, y, z+.28), .29, 'gold', .25)
            box((x, y, 3.94), (.91, .71, .42), 'bark', taper=1.23)
    for s in (-1, 1):
        box((s*3.18, 1.78, 2.14), (.14, 2.31, 1.76), 'patina')
        for i in range(5):
            box((s*3.29, .76+i*.51, 2.14), (.12, .12, 1.91), 'wood')
        box((s*3.38, 1.79, 2.14), (.1, .88, .88), 'lamp', rot=(pi/4, 0, 0))
    box((0, 1.79, 4.04), (6.78, 3.98, .24), 'bark')
    box((1.34, .13, 1.68), (2.89, .16, 2.64), 'graphite')
    box((1.34, -.03, 3.21), (2.67, .18, .41), 'patina')
    box((1.34, -.16, 3.21), (1.42, .08, .18), 'lamp')
    # Cantilever over the open forecourt, with a diagonal brace and twin pulleys.
    rod((2.52, -2.78, .36), (2.52, -2.78, 5.36), .23, 'lacquer', .16)
    rod((2.52, -2.78, 3.46), (.84, -3.25, 5.08), .135, 'wood')
    rod((2.52, -2.78, 3.82), (2.52, -.04, 3.14), .12, 'bark')
    for z in (.38, 3.29, 4.78):
        rod((2.52, -2.78, z), (2.52, -2.78, z+.31), .27, 'gold')
    rod((2.97, -2.65, 5.16), (-.37, -3.59, 5.16), .19, 'bark', n=8)
    for x, y in ((0, -3.49), (2.52, -2.78)):
        rod((x, y-.17, 5.16), (x, y+.17, 5.16), .32, 'gold', n=12)
        rod((x, y-.21, 5.16), (x, y-.16, 5.16), .18, 'patina')
    m.part = 'Door'
    for i in range(6):
        box((1.34, -.04, .61+i*.42), (2.48, .16, .41), 'lacquer')
    box((1.34, -.17, 1.65), (.91, .12, .91), 'gold', rot=(0, pi/4, 0))
    box((1.34, -.25, 1.65), (.62, .09, .62), 'patina', rot=(0, pi/4, 0))
    m.part = 'Roof'
    tiled_roof(m)
    x, y = -1.74, -1.73
    m.part = 'Furnace'
    for z, h, r, end, mat in ((.38, .39, 1.67, 1.42, 'slate'), (.77, 1.61, 1.19, 1.44, 'graphite'),
                              (2.38, .19, 1.58, 1.59, 'gold'), (2.57, .56, 1.56, 1.17, 'patina'),
                              (3.13, .11, 1.21, 1.21, 'graphite'), (3.24, .04, .96, .96, 'orange')):
        rod((x, y, z), (x, y, z+h), r, mat, end, 16)
    m.arc((x, y, 3.29), 1.09, .11, 'gold', segments=16)
    for i in range(12):
        a = i*pi/6
        m.part = 'Bricks' if 6 <= i <= 11 else 'Furnace'
        for j in range(3):
            t = a + (j % 2)*.17
            r = 1.29+.067*j
            box((x+r*cos(t), y+r*sin(t), 1.04+.53*j), (.28, .65+.04*j, .51),
                'bark' if (i+j) % 3 else 'lacquer', .04, (0, 0, t))
        if i % 2:
            box((x+1.49*cos(a), y+1.49*sin(a), 1.57), (.17, .34, .58), 'amber', .05, (0, 0, a))
    m.part = 'Lid'
    rod((x, y, 3.39), (x, y, 3.74), 1.11, 'patina', .56, 12)
    rod((x, y, 3.73), (x, y, 3.84), .56, 'gold', .34)
    m.ball((x, y, 3.99), (.25, .25, .32), 'mint', detail=1)
    rod((x-.49, -.63, 3.37), (x+.49, -.63, 3.37), .13, 'gold')
    m.part = 'Cable'
    rod(PIVOTS['Cable'], PIVOTS['Bucket'], .041, 'earth', n=6)
    m.part = 'Bucket'
    for s in (-1, 1):
        rod(PIVOTS['Bucket'], (s*.44, -3.49, 1.42), .047, 'gold', n=6)
    rod((0, -3.49, .76), (0, -3.49, 1.4), .33, 'wood', .46)
    for z, r in ((.78, .36), (1.36, .47)):
        rod((0, -3.49, z), (0, -3.49, z+.08), r, 'gold')
    m.part = 'Crystals'
    for s in (-1, 0, 1):
        tip = (s*.25, -3.49, 1.74-.12*abs(s))
        rod((s*.14, -3.49, 1.39), tip, .14, 'mint', .11, 5)
        rod(tip, (s*.31, -3.49, tip[2]+.15), .11, 'lamp', .01, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'CrystalKiln'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', kiln)
    model = kiln()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'CrystalKiln', 'TAI_B02_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'CrystalKiln.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
