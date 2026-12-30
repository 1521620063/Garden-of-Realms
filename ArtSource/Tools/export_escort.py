"""FED_U07 short-cannon escort, dimensions and assembly pivots in metres."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model


PIVOTS = dict(Body=(0, 0, 0), Arch=(0, 0, 1.28), Wheel=(1.16, 1.02, .60),
              Turret=(-.16, 0, 1.43), Gun=(.49, 0, 1.76), Port=(.10, -.55, 1.80))


def escort():
    m = Model('FED_U07_Mesh')
    m.sockets = {'Muzzle': (1.91, 0, 1.76)}
    m.colliders = [((0, 0, .85), (3.4, 2.36, 1.60))]
    box, rod = m.box, m.rod
    box((0, 0, .63), (3.31, 1.39, .58), 'graphite', .12)
    box((.04, 0, 1.02), (3.48, 1.59, .55), 'ceramic', .17, taper=.84)
    box((.92, 0, 1.29), (.84, 1.24, .34), 'glass', .12, taper=.72)
    box((1.69, 0, .82), (.25, 1.47, .20), 'steel', .06)
    for i in range(5):
        box((-1.49 + i * .12, 0, 1.32), (.07, 1.08, .10), 'steel')
    for s in (-1, 1):
        box((0, s*.82, .74), (1.02, .26, .39), 'steel', .06)
        box((0, s*.96, .81), (.74, .05, .14), 'orange')
        box((1.70, s*.47, 1.05), (.11, .35, .17), 'lamp')
        box((-1.66, s*.48, 1.01), (.08, .31, .13), 'signal')
    for x in (-1.16, 1.16):
        rod((x, -1.02, .6), (x, 1.02, .6), .16, 'steel')
        for s in (-1, 1):
            m.part = 'Arch'
            box((x, s*.85, 1.28), (.94, .41, .13), 'steel', .05)
            box((x, s*.89, 1.36), (.56, .21, .05), 'orange')
            m.part = 'Wheel' if x > 0 and s > 0 else f'Tyre{x}_{s}'
            def hub(offset):
                return (x, (1.02+offset)*s, .6)
            rod(hub(-.25), hub(.25), .555, 'graphite', n=20)
            rod(hub(.25), hub(.28), .39, 'steel', n=12)
            rod(hub(.28), hub(.30), .22, 'ceramic', n=8)
            box((x, s*1.33, .75), (.09, .06, .26), 'orange')
            for i in range(16):
                a = i*tau/16
                box((x+.56*sin(a), s*1.02, .6+.56*cos(a)), (.14, .54, .08),
                    'track', .015, (0, a, 0))
        m.part = 'Body'
    m.part = 'Turret'
    rod((-.16, 0, 1.27), (-.16, 0, 1.57), .61, 'graphite', n=12)
    box((-.16, 0, 1.74), (1.43, 1.19, .48), 'steel', .13, taper=.88)
    box((-.23, 0, 1.99), (1.16, 1.04, .11), 'ceramic', .05)
    box((-.29, 0, 2.06), (.77, .44, .045), 'lamp')
    box((.03, .44, 2.07), (.44, .19, .19), 'glass', .035)
    box((.1, -.55, 1.73), (.53, .08, .23), 'graphite')
    m.part = 'Port'
    box((.10, -.60, 1.72), (.48, .07, .19), 'orange')
    m.part = 'Gun'
    rod((.34, 0, 1.76), (1.11, 0, 1.76), .205, 'graphite')
    rod((.65, 0, 1.76), (1.01, 0, 1.76), .23, 'ceramic')
    rod((1.11, 0, 1.76), (1.67, 0, 1.76), .12, 'steel')
    box((1.72, 0, 1.76), (.36, .36, .34), 'graphite', .04)
    box((1.60, 0, 1.76), (.07, .37, .35), 'orange')
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT / 'Escort'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', escort)
    model = escort()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Escort', 'FED_U07_',
                     model.sockets if name == 'Gun' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT / 'Escort.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
