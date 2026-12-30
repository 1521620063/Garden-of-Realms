"""FED_B04. Two independent cooling rings around a magnetic chamber. Metres."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Chamber=(0, 0, .82), Lower=(0, 0, 1.77),
              Upper=(0, 0, 3.52), Arm=(0, 0, 4.35))


def cooling_ring(model, name, z):
    model.part = name
    for i in range(16):
        a = tau * i / 16
        c, s = cos(a), sin(a)
        def tile(radius, height, size, material):
            model.box((radius*c, radius*s, z+height), size, material, .045, (0, 0, a))
        tile(1.63, -.09, (.54, .66, .53), 'steel')
        tile(1.73, .07, (.56, .65, .48), 'ceramic')
        if i % 4 == 0:
            tile(1.71, .325, (.43, .28, .07), 'orange')
            tile(2.03, .06, (.08, .27, .39), 'orange')


def fusion():
    m = Model('FED_B04_Mesh')
    m.sockets = dict(Relay=(2.65, 0, 4.12))
    m.colliders = [((0, 0, 2.23), (5.48, 5.48, 4.46))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .17), (5.88, 5.88, .34), 'graphite', .16)
    box((0, 0, .45), (5.55, 5.55, .33), 'steel', .12, taper=.92)
    for side in (-1, 1):
        box((0, 2.31*side, .7), (4.42, .57, .42), 'ceramic', .1)
        box((0, 2.31*side, .92), (2.86, .21, .08), 'lamp')
        for x in (-2.35, 2.35):
            box((x, side*2.35, .53), (.72, .72, .79), 'track', .12, taper=.83)
            box((x, side*2.35, .97), (.48, .48, .14), 'orange')
        for y in range(-3, 4):
            box((side*2.38, y*.42, .68), (.49, .24, .24), 'graphite')
    rod((0, 0, .54), (0, 0, .91), 2.07, 'ceramic', end=1.95, n=24)
    rod((0, 0, .9), (0, 0, 1.1), 1.68, 'graphite', n=24)
    m.part = 'Chamber'
    rod((0, 0, .82), (0, 0, 4.22), 1.28, 'graphite', n=24)
    for i in range(12):
        a = i*tau/12
        box((1.26*cos(a), 1.26*sin(a), 2.52), (.2, .31, 2.97),
            'orange' if i % 3 == 0 else 'track', .055, (0, 0, a))
    rod((0, 0, 3.99), (0, 0, 4.24), 1.41, 'steel', end=1.24, n=24)
    rod((0, 0, 4.22), (0, 0, 4.35), 1.1, 'orange', n=24)
    cooling_ring(m, 'Lower', 1.77)
    cooling_ring(m, 'Upper', 3.52)
    m.part = 'Arm'
    rod((0, 0, 4.31), (0, 0, 4.62), .82, 'graphite', n=20)
    rod((0, 0, 4.62), (0, 0, 4.75), .64, 'ceramic', n=16)
    box((1.24, 0, 4.52), (1.71, .45, .29), 'orange', .07)
    box((1.37, 0, 4.68), (1.1, .16, .12), 'steel')
    rod((1.98, -.32, 4.48), (1.98, .32, 4.48), .25, 'graphite')
    rod((1.98, 0, 4.48), (2.63, 0, 4.11), .2, 'orange', end=.15)
    box((2.65, 0, 4.12), (.39, .46, .43), 'steel', .08)
    box((2.65, 0, 4.37), (.3, .32, .09), 'lamp')
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Fusion'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', fusion)
    model = fusion()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Fusion', 'FED_B04_', model.sockets if name == 'Arm' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Fusion.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
