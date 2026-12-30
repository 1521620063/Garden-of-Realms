"""FED_B10. Four sliding outriggers, telescopic mast and rotary sensor in metres."""
import json
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Mast=(0, 0, 2.14), Sensor=(0, 0, 4.75))
for index in range(4):
    PIVOTS[f'Foot{index}'] = (1.19 if index & 1 else -1.19, -1.19 if index & 2 else 1.19, 0)


def outpost(boundary=False):
    m = Model('FED_B10_Mesh')
    m.sockets = dict(Sensor=(0, 0, 4.75))
    m.colliders = [((0, 0, 1.11), (3.35, 3.35, 2.22)), ((0, 0, 3.77), (.46, .46, 3.10))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .22), (3.36, 3.36, .44), 'graphite', .18)
    box((0, 0, .78), (3.56, 3.56, .97), 'steel', .32, taper=.91)
    box((0, 0, 1.41), (3.49, 3.49, .74), 'ceramic', .27, taper=.84)
    box((0, 0, 1.80), (2.63, 2.63, .33), 'track', .16)
    box((0, 0, 2.03), (2.49, 2.49, .28), 'ceramic', .18, taper=.93)
    for s in (-1, 1):
        for direction in (0, 1):
            def panel(d, z, w, h, mat, offset=0):
                xy = (s*d, offset) if direction else (offset, s*d)
                size = (.15, w, h) if direction else (w, .15, h)
                box((*xy, z), size, mat)
            panel(1.68, .76, 1.48, .94, 'graphite')
            panel(1.78, .83, 1.22, .62, 'track')
            panel(1.80, .8, .95, .44, 'glass')
            panel(1.64, 1.40, 1.62, .34, 'steel')
            panel(1.73, 1.42, 1.24, .14, 'lamp')
            for t in (-1, 1):
                panel(1.62, .65, .27, 1.02, 'ceramic', t*1.13)
        for j in range(-2, 3):
            box((s*.93, j*.29, 2.16), (.23, .16, .075), 'graphite')
    rod((0, 0, 2.11), (0, 0, 2.29), .72, 'graphite', n=20)
    rod((0, 0, 2.28), (0, 0, 2.45), .56, 'orange', n=20)
    for i in range(4):
        m.part = f'Foot{i}'
        x = 1 if i & 1 else -1
        y = -1 if i & 2 else 1
        box((2.54*x, 2.54*y, .115), (.83, .83, .23), 'graphite', .09)
        box((2.54*x, 2.54*y, .27), (.65, .65, .15), 'track', .06)
        rod((1.31*x, 1.31*y, 1.24), (2.10*x, 2.10*y, .99), .25, 'orange', n=8)
        rod((2.10*x, 2.10*y, .99), (2.54*x, 2.54*y, .27), .16, 'steel', n=8)
        rod((1.44*x, 1.44*y, .41), (2.41*x, 2.41*y, .36), .105, 'track', n=8)
        rod((1.95*x, 1.95*y, 1.02), (2.24*x, 2.24*y, .75), .21, 'orange', n=10)
        box((2.54*x, 2.54*y, .41), (.31, .31, .22), 'orange')
    m.part = 'Mast'
    for low, high, radius, mat in [(2.14, 2.94, .37, 'steel'), (2.9, 3.98, .27, 'ceramic'),
                                    (3.92, 4.82, .19, 'steel'), (4.8, 5.59, .088, 'track'),
                                    (5.58, 5.86, .127, 'orange'), (5.84, 5.92, .11, 'amber')]:
        rod((0, 0, low), (0, 0, high), radius, mat, n=12)
    for z, radius in ((2.86, .42), (3.91, .34), (5.07, .19)):
        rod((0, 0, z), (0, 0, z+.15), radius, 'graphite', n=12)
    m.part = 'Sensor'
    for j in range(16):
        a = j*math.tau/16
        box((.88*math.cos(a), .88*math.sin(a), 4.75), (.19, .36, .27),
            'orange' if j == 0 else 'graphite', .035, rot=(0, 0, a))
        if j % 2 == 0:
            box((.98*math.cos(a), .98*math.sin(a), 4.75), (.06, .26, .12), 'lamp', .02, rot=(0, 0, a))
    for j in range(3):
        a = j*math.tau/3
        rod((0, 0, 4.75), (.88*math.cos(a), .88*math.sin(a), 4.75), .066, 'steel', n=8)
    box((1.04, 0, 4.75), (.38, .48, .39), 'orange', .09)
    box((1.26, 0, 4.75), (.09, .37, .19), 'lamp')
    if boundary:
        m.part = 'Boundary'
        for j in range(72):
            a = j*math.tau/72
            box((24*math.cos(a), 24*math.sin(a), .085), (.105, 1.21, .06), 'lamp', .02, rot=(0, 0, a))
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Outpost'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', outpost)
    model = outpost(boundary=True)
    parts = dict(PIVOTS, Boundary=(0, 0, 0))
    for name, pivot in parts.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Outpost', 'FED_B10_', model.sockets if name == 'Sensor' else None)
    entry['Pivots'] = parts
    (export_realm.OUT/'Outpost.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
