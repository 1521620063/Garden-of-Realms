"""FED_B05. A low-profile rotating cradle with a sliding single barrel, in metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Mount=(0, 0, .64), Head=(0, 0, 1.69),
              Barrel=(.52, 0, 1.69))


def sentry():
    m = Model('FED_B05_Mesh')
    m.sockets = dict(Muzzle=(1.9, 0, 1.69))
    m.colliders = [((0, 0, .91), (3.65, 3.65, 1.82))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .11), (3.92, 3.92, .22), 'graphite', .1)
    box((0, 0, .29), (3.78, 3.78, .29), 'ceramic', .13, taper=.94)
    for s in (-1, 1):
        box((0, s*1.56, .45), (2.56, .28, .15), 'steel')
        box((0, s*1.56, .53), (1.67, .16, .06), 'lamp')
        box((s*1.67, 0, .39), (.22, 1.58, .2), 'graphite')
        for y in (-1.62, 1.62):
            box((s*1.62, y, .33), (.61, .61, .38), 'steel', .08, taper=.82)
            box((s*1.62, y, .54), (.29, .24, .08), 'orange')
        for y in range(-2, 3):
            box((s*1.67, y*.27, .49), (.15, .12, .08), 'track')
    rod((0, 0, .39), (0, 0, .61), 1.33, 'track', end=1.18, n=24)
    rod((0, 0, .61), (0, 0, .69), 1.12, 'orange', n=24)
    m.part = 'Mount'
    rod((0, 0, .64), (0, 0, .88), 1.07, 'graphite', n=24)
    rod((0, 0, .87), (0, 0, 1.05), .96, 'steel', n=20)
    for s in (-1, 1):
        box((-.08, s*.69, 1.34), (1.14, .34, .92), 'track', .09, taper=.7)
        rod((0, s*.47, 1.69), (0, s*.91, 1.69), .36, 'graphite', n=16)
        rod((0, s*.9, 1.69), (0, s*.96, 1.69), .245, 'orange', n=12)
        rod((0, s*.96, 1.69), (0, s*.99, 1.69), .14, 'steel', n=12)
    m.part = 'Head'
    box((-.18, 0, 1.69), (1.63, 1.09, .98), 'ceramic', .18, taper=.87)
    box((-.98, 0, 1.69), (.12, .78, .51), 'graphite', .05)
    for i in range(-2, 3):
        box((-1.05, i*.135, 1.69), (.09, .067, .33), 'track')
    box((-.24, 0, 2.16), (1.04, .53, .12), 'steel')
    box((-.32, 0, 2.24), (.64, .28, .08), 'lamp')
    box((.53, 0, 1.69), (.39, .85, .77), 'graphite', .09)
    box((.58, 0, 2.03), (.32, .62, .14), 'orange')
    m.part = 'Barrel'
    for start, end, radius, mat in [(.52, .99, .28, 'track'), (.94, 1.08, .26, 'orange'),
                                     (1.08, 1.68, .155, 'graphite'), (1.66, 1.87, .2, 'steel'),
                                     (1.87, 1.9, .104, 'graphite')]:
        rod((start, 0, 1.69), (end, 0, 1.69), radius, mat, n=14)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Sentry'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', sentry)
    model = sentry()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Sentry', 'FED_B05_', model.sockets if name == 'Barrel' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Sentry.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
