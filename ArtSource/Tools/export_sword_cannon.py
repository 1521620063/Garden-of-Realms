"""TAI_U08. Four jade hubs and three folding sword magazines, metres."""
from math import pi
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 0), Wheel=(1.38, -1.29, .64),
              Case=(-1.18, 0, 1.89), Volley=(3.02, 0, 1.89))


def cannon():
    m = Model('TAI_U08_Mesh')
    m.sockets = dict(Muzzle=PIVOTS['Volley'])
    m.colliders = [((0, 0, 1.03), (4.68, 2.93, 2.06))]
    box, rod = m.box, m.rod
    box((0, 0, .85), (4.48, 2.06, .44), 'bark', .09, taper=1.07)
    box((0, 0, 1.146), (4.74, 2.31, .19), 'white', .06)
    rod((-1.18, 0, 1.2), (-1.18, 0, 1.6), .94, 'glass', .82, 12)
    rod((-1.18, -1.25, 1.82), (-1.18, 1.25, 1.82), .257, 'gold', n=10)
    for x in (1.38, -1.38):
        rod((x, -1.36, .64), (x, 1.36, .64), .175, 'wood')
    for s in (-1, 1):
        m.part = 'Body'
        box((.02, s*1.064, 1.283), (4.64, .156, .18), 'mint')
        box((-1.18, s*1.03, 1.595), (.76, .31, .867), 'glass', .08, taper=.69)
        box((-1.18, s*1.253, 1.82), (.394, .106, .394), 'lamp', .044, (0, pi/4, 0))
        for x in (1.38, -1.38):
            m.part = 'Wheel' if s == -1 and x > 0 else f'Wheel{s}_{x}'
            def rim(y, width, r, mat):
                rod((x, s*y, .64), (x, s*(y+width), .64), r, mat, n=16)
            rim(1.106, .36, .64, 'graphite')
            rim(1.455, .068, .549, 'mint')
            rim(1.517, .039, .404, 'glass')
            for i in range(3):
                box((x, s*1.563, .64), (.873, .038, .075), 'white', .012, (0, pi*i/3, 0))
            rim(1.55, .126, .158, 'gold')
    for i in (0, -1, 1):
        y = i*.637
        suffix = '' if not i else str(i)
        m.part = 'Case'+suffix
        box((.813, y, 1.806), (4.403, .566, .359), 'glass', .052)
        for side in (-1, 1):
            box((.81, y+side*.241, 1.956), (4.463, .109, .29), 'white', .033)
        box((-1.487, y, 1.962), (.967, .565, .46), 'wood', .069, (0, .219, 0))
        for x in (-1.32, -.42, 1.562, 2.85):
            box((x, y, 1.882), (.144, .62, .525), 'mint', .027)
        box((-1.665, y, 2.245), (.431, .258, .079), 'signal', .019, (0, .219, 0))
        m.part = 'Volley'+suffix
        for side in (-1, 1):
            z = 2.105
            v = y+side*.105
            rod((.216, v, z), (1.028, v, z), .056, 'gold', n=6)
            box((1.04, v, z), (.108, .205, .201), 'mint')
            box((2.061, v, z), (1.96, .14, .132), 'white', .026, (pi/4, 0, 0))
            rod((3.02, v, z), (3.638, v, z), .099, 'mint', .002, 6)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'SwordCannon'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', cannon)
    export_realm.reset()
    model = cannon()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'SwordCannon', 'TAI_U08_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'SwordCannon.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
