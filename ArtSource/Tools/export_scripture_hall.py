"""TAI_B06. Three storeys, two hanging scrolls and a study blind, in metres."""
import json
from math import pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple_yard import roof
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Lab=(0, -2.34, 1.51))
PIVOTS = dict(Base=(0, 0, 0), Blind=(0, -2.84, 2.99), Rod=(0, -2.84, .85))


def hall():
    m = Model('TAI_B06_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .28), (7.76, 7.76, .56)), ((0, 0, 3.19), (5.46, 5.32, 5.26))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .15), (7.88, 7.88, .3), 'slate', .1, taper=.96)
    box((0, 0, .41), (7.54, 7.54, .3), 'stone', .07)
    for i in range(3):
        box((0, -3.03-i*.36, .57-.17*i), (3.03, .48, .24), 'silk')
    for s in (-1, 1):
        box((s*2.57, -3.61, .74), (1.98, .26, .4), 'patina')
        box((s*2.57, -3.62, .98), (2.09, .29, .13), 'lamp')
        for y in (-3.52, 3.52):
            rod((s*3.52, y, .56), (s*3.52, y, 1.17), .24, 'slate', .19, 8)
            m.ball((s*3.52, y, 1.22), (.19, .19, .24), 'gold', detail=1)
    for i, (z, w, d, height) in enumerate(((.56, 2.88, 2.67, 2.62), (3.7, 2.19, 1.98, 2.21),
                                            (6.43, 1.48, 1.28, 1.92))):
        m.part = f'Floor{i}'
        PIVOTS[m.part] = (0, 0, z)
        box((0, 0, z+.09), (2*w+.61, 2*d+.61, .18), 'bark')
        box((0, .22, z+height/2), (2*w-.43, 2*d-.76, height-.16), 'silk', .065)
        box((0, 0, z+height-.06), (2*w+.68, 2*d+.68, .23), 'lacquer')
        for s in (-1, 1):
            for x in (-w, -.39*w, .39*w, w):
                rod((x, s*d, z), (x, s*d, z+height), .125, 'lacquer', n=8)
                rod((x, s*d, z+.15), (x, s*d, z+.38), .176, 'gold', n=8)
            box((s*(w-.18), 0, z+height*.53), (.16, 1.42*d, height*.58), 'patina')
            for j in (-1, 0, 1):
                box((s*(w-.09), j*d*.45, z+height*.53), (.09, .11, height*.58), 'wood')
            if i or s == 1:
                box((0, s*(d-.04), z+height*.52), (1.87*w, .14, height*.56), 'glass')
                for j in (-2, -1, 0, 1, 2):
                    box((w*j*.29, s*(d+.07), z+height*.52), (.08, .09, height*.56), 'gold')
        if not i:
            box((0, -2.34, 1.39), (1.84, .69, .24), 'wood')
            for side in (-1, 1):
                box((side*.68, -2.34, .99), (.14, .5, .66), 'earth')
        m.part = f'Roof{i}'
        PIVOTS[m.part] = (0, 0, z+height)
        roof(m, 0, 0, z+height+1.14, w+.86, d+.82)
        if i == 2:
            rod((0, 0, 9.46), (0, 0, 9.89), .4, 'gold', .18, 8)
            m.ball((0, 0, 10.05), (.27, .27, .4), 'mint')
    for i, s in enumerate((-1, 1)):
        x = s*2.02
        m.part = f'Shelf{i}'
        PIVOTS[m.part] = (x, -2.42, .74)
        box((x, -2.28, 1.84), (1.35, .21, 2.17), 'earth')
        for j in range(4):
            z = .8+j*.68
            box((x, -2.42, z), (1.39, .69, .12), 'wood')
            if j < 3:
                for k in range(4):
                    u = x+.29*(k-1.5)
                    rod((u, -2.3, z+.25), (u, -2.8, z+.25), .13, 'stone' if k % 2 else 'silk', n=8)
                    rod((u, -2.79, z+.25), (u, -2.87, z+.25), .065, 'patina', n=6)
        x = s*1.52
        m.part = f'Scroll{i}'
        PIVOTS[m.part] = (x, -2.68, 5.81)
        box((x, -2.68, 4.63), (1.06, .079, 2.36), 'silk', .017)
        for side in (-1, 1):
            box((x+.47*side, -2.73, 4.63), (.097, .04, 2.35), 'patina')
        for k in range(3):
            box((x, -2.75, 4.1+.53*k), (.36, .045, .36), 'patina' if k != 1 else 'gold',
                .01, (0, pi/4, 0))
        rod((x-.69, -2.68, 5.81), (x+.69, -2.68, 5.81), .11, 'gold')
        m.part = f'Roll{i}'
        PIVOTS[m.part] = (x, -2.68, 3.45)
        rod((x-.67, -2.68, 3.45), (x+.67, -2.68, 3.45), .147, 'lacquer')
        for side in (-1, 1):
            m.ball((x+.7*side, -2.68, 3.45), (.108, .17, .17), 'gold', detail=1)
    m.part = 'Blind'
    for i in range(12):
        box((0, -2.84, .94+i*.178), (2.04, .11, .163), 'patina' if i % 3 else 'mint', .018)
    for s in (-1, 1):
        box((s*.69, -2.91, 1.92), (.063, .046, 2.14), 'gold')
    m.part = 'Rod'
    rod((-1.14, -2.84, .85), (1.14, -2.84, .85), .122, 'gold')
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'ScriptureHall'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', hall)
    model = hall()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'ScriptureHall', 'TAI_B06_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'ScriptureHall.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
