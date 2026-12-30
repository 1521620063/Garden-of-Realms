"""FED_B03. Training canopy and paired sliding gates. Metres, -Y to UE +Y."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Roof=(0, 1.97, 2.92), WallL=(-3.42, 0, .24),
              WallR=(3.42, 0, .24), DoorL=(-.79, -2.21, .24), DoorR=(.79, -2.21, .24),
              Target=(2.65, -2.26, 1.73), Lamp=(-1.14, -1.91, 3.46))


def barracks():
    m = Model('FED_B03_Mesh')
    m.sockets = dict(Exit=(0, -5.5, 0))
    m.colliders = [((0, 0, 1.5), (7.62, 5.56, 3.))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .12), (7.84, 5.8, .24), 'graphite', .1)
    box((0, -.15, .23), (7.36, 5.17, .1), 'steel')
    box((0, 2.05, 1.5), (7.34, 1.04, 2.6), 'ceramic', .13)
    box((0, 2.55, 1.61), (6.64, .12, .34), 'lamp')
    box((0, 1.42, 1.43), (6.64, .23, 2.37), 'track')
    for s in (-1, 1):
        box((s*1.65, -2.04, 1.64), (.36, .53, 2.91), 'ceramic', .08)
        box((s*1.65, -2.04, 2.45), (.41, .59, .42), 'orange')
        box((s*1.4, -2.53, .29), (.21, .68, .09), 'lamp')
        box((s*2.74, -2.5, .55), (1.82, .51, .64), 'steel')
        box((s*2.74, -2.5, .87), (1.84, .53, .16), 'orange')
        for x in (2.05, 3.42):
            rod((s*x, -2.48, .41), (s*x, -2.48, 1.24), .09, 'graphite')
        m.part = 'WallL' if s < 0 else 'WallR'
        box((3.42*s, .29, 1.49), (.72, 4.6, 2.53), 'ceramic', .13, taper=.93)
        box((3.72*s, .1, 1.74), (.17, 3.97, .43), 'lamp')
        for y in (-1.63, -.42, .79, 2):
            box((3.67*s, y, 1.49), (.41, .23, 2.64), 'steel', .055)
        box((3.42*s, -.06, 2.83), (.82, 4.2, .29), 'orange')
        m.part = 'DoorL' if s < 0 else 'DoorR'
        box((s*.79, -2.21, 1.52), (1.57, .18, 2.55), 'steel')
        for i in range(3):
            box((s*(.33+i*.47), -2.33, 1.49), (.33, .12, 2.18), 'graphite')
        box((s*.79, -2.41, 1.44), (1.51, .11, .22), 'orange')
        box((s*.14, -2.43, 1.53), (.13, .12, 2.45), 'lamp')
        m.part = 'Base'
    for i in range(3):
        box((-2.95+i*.44, -1.49, 1.19), (.37, .79, 1.81), 'track')
        box((-2.95+i*.44, -1.49, 2.1), (.33, .74, .17), 'orange')
    m.part = 'Roof'
    for s in (-1, 1):
        box((0, .21+s*1.01, 3.23), (7.72, 2.14, .32), 'ceramic', .1, (-s*.22, 0, 0))
        for x in (-3.36, -1.9, 1.9, 3.36):
            box((x, .21+s*1.01, 3.41), (.21, 2.18, .19), 'steel', .045, (-s*.22, 0, 0))
    box((0, .21, 3.52), (7.76, .4, .24), 'graphite')
    box((0, -1.89, 3.08), (7.75, .32, .32), 'orange')
    box((0, -1.91, 3.28), (3.34, .53, .29), 'graphite')
    for i in range(2):
        for s in (-1, 1):
            box((s*.46, .12+i*.85, 3.72), (1.19, .28, .16), 'orange', .05, (0, 0, s*.53))
    m.part = 'Target'
    rod((2.65, -2.26, .88), (2.65, -2.26, 2.12), .106, 'track')
    for i, (r, mat) in enumerate(((.66, 'graphite'), (.54, 'white'), (.38, 'orange'), (.23, 'white'), (.13, 'signal'))):
        y = -2.26-i*.06
        rod((2.65, y, 2.19), (2.65, y-.079, 2.19), r, mat, n=16)
    for i in range(4):
        m.part = 'Lamp' if i == 0 else f'Extra{i}'
        box((-1.14 + i*.76, -1.91, 3.46), (.59, .38, .19), 'lamp', .06)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Barracks'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', barracks)
    model = barracks()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Barracks', 'FED_B03_', model.sockets if name == 'Base' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Barracks.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
