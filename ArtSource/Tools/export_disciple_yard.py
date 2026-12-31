"""TAI_B03, open training yard with a central path to the -Y exit, in metres."""
import json
from math import pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), WingL=(-3.65, 0, .24), WingR=(3.65, 0, .24),
              Gallery=(0, 1.92, 2.92), DoorL=(-.79, 1.34, .24), DoorR=(.79, 1.34, .24),
              Dummy=(-2.21, -1.92, .48), Rack=(2.29, -1.94, .24), Swords=(2.29, -1.94, .76))


def roof(m, x, y, height, width, depth, wing=False):
    for side in (-1, 1):
        def point(u, v):
            along = width*u*(.79+.21*v)
            across = side*depth*v
            z = height-v*(1.68-.68*v)+u**4*(.26+.37*v)
            return (x+across, y+along, z) if wing else (x+along, y+across, z)

        for i in range(-5, 5):
            a, b = i/5, (i+1)/5
            strip = [point(u, v) for v in (0, .4, 1) for u in (a, b)]
            m.add(strip+[(p, q, z-.15) for p, q, z in strip],
                  [(0, 1, 3, 2), (2, 3, 5, 4), (6, 8, 9, 7), (8, 10, 11, 9),
                   (0, 6, 7, 1), (4, 5, 11, 10), (0, 2, 8, 6), (2, 4, 10, 8),
                   (1, 7, 9, 3), (3, 9, 11, 5)], 'patina')
            m.rod(point(a, 1), point(b, 1), .067, 'gold', n=6)
            if side == 1:
                m.rod(point(a, 0), point(b, 0), .11, 'silk', n=7)
            if i % 2:
                m.rod(point(a, 0), point(a, .4), .052, 'glass', n=5)
                m.rod(point(a, .4), point(a, 1), .052, 'glass', n=5)


def yard():
    m = Model('TAI_B03_Mesh')
    m.sockets = dict(Exit=(0, -5.5, 0))
    m.colliders = [((0, 0, .12), (7.82, 5.84, .24)), ((0, 2.1, 1.58), (6.9, 1.42, 2.72))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .09), (7.86, 5.86, .18), 'graphite', .06)
    box((0, 0, .2), (7.74, 5.78, .08), 'stone')
    m.arc((0, -.72, .249), 1.52, .034, 'bark', segments=20)
    box((0, -.72, .251), (.99, .99, .02), 'silk', rot=(0, 0, pi/4))
    box((0, -.72, .266), (.58, .58, .02), 'patina', rot=(0, 0, pi/4))
    for s in (-1, 1):
        for j in range(5):
            box((s*1.48, -1.92+j*.69, .25), (.12, .41, .024), 'silk')
        box((s*2.69, -2.86, .32), (2.14, .19, .22), 'bark')
        box((s*2.69, -2.88, .47), (2.22, .17, .12), 'lamp')
        box((s*3.68, -1.92, .6), (.24, 1.95, .72), 'silk')
        box((s*3.68, -1.92, 1.01), (.32, 2.01, .18), 'patina')
    rod((-2.21, -1.92, .24), PIVOTS['Dummy'], .55, 'slate', .44, 8)
    for s, suffix in ((-1, 'L'), (1, 'R')):
        x = s*2.81
        m.part = 'Wing'+suffix
        box((x, .97, 1.42), (1.48, 3.4, 2.36), 'silk', .06)
        for y in (-.71, .94, 2.62):
            for u in (-.76, .76):
                rod((x+u, y, .24), (x+u, y, 2.82), .125, 'lacquer', n=8)
                rod((x+u, y, .24), (x+u, y, .48), .19, 'gold', n=8)
        box((x, .97, 2.74), (1.86, 3.64, .34), 'bark')
        box((x, -.79, 1.64), (1.14, .12, 1.58), 'patina')
        box((x, -.9, 1.68), (.62, .12, .62), 'lamp', rot=(0, pi/4, 0))
        for y in (.06, 1.78):
            for u in (-.79, .79):
                box((x+u, y, 1.58), (.09, 1.21, .83), 'earth')
                for i in (-1, 0, 1):
                    box((x+u*1.1, y+.36*i, 1.58), (.11, .1, .86), 'wood')
        roof(m, x, .87, 3.94, 2., 1.08, True)
        m.part = 'Door'+suffix
        box((s*.79, 1.34, 1.55), (1.58, .2, 2.62), 'lacquer')
        for z in (.46, 2.58):
            box((s*.79, 1.2, z), (1.57, .11, .16), 'gold')
        m.ball((s*.26, 1.15, 1.49), (.14, .09, .14), 'gold', detail=1)
    m.part = 'Gallery'
    box((0, 2.41, 1.67), (4.14, .42, 2.86), 'graphite')
    for s in (-1, 1):
        rod((s*1.76, 1.21, .24), (s*1.76, 1.21, 3.34), .18, 'lacquer')
        for z in (.24, 2.74):
            rod((s*1.76, 1.21, z), (s*1.76, 1.21, z+.26), .22, 'gold')
    box((0, 1.92, 3.1), (4.39, 1.74, .45), 'bark')
    box((0, .98, 3.09), (1.92, .2, .49), 'gold')
    box((0, .85, 3.09), (1.72, .1, .32), 'lamp')
    roof(m, 0, 1.82, 4.46, 2.38, 1.08)
    m.part = 'Dummy'
    x, y = -2.21, -1.92
    rod(PIVOTS['Dummy'], (x, y, 2.83), .21, 'wood', .26)
    rod((x-.94, y, 1.92), (x+.94, y, 1.92), .135, 'bark')
    for s in (-1, 1):
        rod((x+s*.56, y, 1.92), (x+s*.84, y, 1.92), .17, 'silk')
    rod((x, y, 2.39), (x, y, 2.61), .29, 'lacquer')
    for i, mat in enumerate(('lacquer', 'silk', 'lacquer')):
        rod((x, y-.21-i*.06, 1.83), (x, y-.27-i*.06, 1.83), .52-i*.17, mat, n=12)
    m.part = 'Rack'
    for s in (-1, 1):
        box((2.29+s*.78, -1.94, .96), (.16, .24, 1.44), 'bark')
        box((2.29+s*.78, -1.94, .38), (.31, .87, .28), 'gold')
    for z in (.65, 1.48):
        box((2.29, -1.94, z), (1.92, .16, .16), 'wood')
    m.part = 'Swords'
    for i in (-1, 0, 1):
        x, y = 2.29+i*.48, -2.07
        z = 2.57-.28*abs(i)
        rod((x, y, .71), (x, y, z), .134, 'ceramic', .075, 4)
        box((x, y, z), (.47, .19, .13), 'gold')
        rod((x, y, z), (x, y, z+.49), .079, 'patina')
        m.ball((x, y, z+.51), (.12, .12, .12), 'lamp', detail=1)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'DiscipleYard'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', yard)
    model = yard()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'DiscipleYard', 'TAI_B03_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'DiscipleYard.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
