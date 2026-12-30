"""FED_B02. Blender -Y is the shared truck lane on UE +Y. Metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Ramp=(0, -.88, 2.71), Hopper=(-.8, 1.52, 3.18),
              Gate=(0, -3.35, 2.54), Garage=(0, -2.67, 1.21),
              Hook=(0, -3.52, 4.02), Vent=(2.48, 1.75, 5.01))


def refinery():
    m = Model('FED_B02_Mesh')
    m.sockets = dict(Dock=(0, -5.5, 0), Exit=(0, -6.5, 0))
    m.colliders = [((0, 0, 1.48), (7.81, 7.81, 2.96))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .12), (7.85, 7.85, .24), 'graphite', .11)
    box((0, .92, 1.34), (7.43, 5.64, 2.47), 'steel', .22, taper=.97)
    box((0, 1.21, 2.56), (7.34, 5.15, .41), 'ceramic', .12)
    box((-.8, 1.52, 2.91), (4.29, 3.74, .56), 'graphite', .11)
    for side in (-1, 1):
        x = side * 2.84
        box((x, -2.32, 1.46), (1.86, 3.04, 2.64), 'ceramic', .18, taper=.93)
        box((x, -2.4, 2.88), (1.69, 2.7, .36), 'graphite', .09)
        for i in range(5):
            box((x, -3.34 + .39*i, 3.1), (1.27, .19, .12), 'steel')
        box((x, -3.8, 1.61), (1.31, .1, .42), 'lamp')
        box((x, -3.81, .67), (1.53, .14, .23), 'orange')
        box((side*3.66, .95, 1.6), (.31, 4.86, .55), 'lamp')
        for y in (-.61, 1.32, 3.14):
            box((side*3.58, y, 1.53), (.6, .64, 2.77), 'ceramic', .12)
        box((side*1.84, -3.23, 2.25), (.35, .53, 4.32), 'steel')
        box((side*1.84, -3.23, 3.39), (.39, .57, .51), 'orange')
        rod((side*1.84, -3.2, 4.06), (side*2.09, -.48, 2.64), .135, 'track')
        box((side*1.48, -2.88, .272), (.17, 2.02, .062), 'orange')
    box((0, -3.26, 4.29), (4.21, .65, .49), 'orange', .09)
    box((0, -3.54, 4.3), (2.68, .13, .23), 'graphite')
    box((0, -2.14, 1.32), (3.87, .69, 2.39), 'track')
    box((0, -3.29, 2.53), (3.54, .62, .22), 'steel')
    rod((2.48, 1.75, 2.52), (2.48, 1.75, 4.88), 1.02, 'ceramic', .8, 12)
    for z, r, mat in ((3.15, 1.03, 'orange'), (4.32, .94, 'lamp'), (4.83, 1., 'graphite')):
        rod((2.48, 1.75, z), (2.48, 1.75, z+.16), r, mat, n=12)
    for x in (1.93, 2.47, 3.01):
        rod((x, .73, 3.94), (x, -.23, 3.94), .16, 'steel')
        rod((x, -.23, 3.94), (x, -.23, 2.49), .16, 'orange')
    m.part = 'Ramp'
    box((0, -2.08, 2.78), (3., 3.18, .19), 'track', .04, (.24, 0, 0))
    for i in range(8):
        box((0, -3.42 + .38*i, 2.57 + .093*i), (2.81, .155, .11), 'steel', .025, (.24, 0, 0))
    for side in (-1, 1):
        box((side*1.51, -2.08, 2.94), (.21, 3.21, .39), 'orange', .06, (.24, 0, 0))
    m.part = 'Garage'
    for i in range(6):
        box((0, -2.67, .45 + .34*i), (3.43, .15, .34), 'steel' if i else 'orange')
    box((0, -2.77, 1.49), (2.65, .07, .18), 'lamp')
    m.part = 'Gate'
    for i in range(4):
        box((0, -3.36, 2.65 + .18*i), (2.82, .13, .16), 'orange' if i % 2 else 'graphite')
    m.part = 'Hook'
    rod((0, -3.52, 4.16), (0, -3.52, 3.61), .093, 'track')
    box((0, -3.52, 3.65), (.67, .39, .37), 'orange')
    for s in (-1, 1):
        rod((s*.2, -3.54, 3.6), (s*.38, -3.54, 3.27), .094, 'steel')
        rod((s*.38, -3.54, 3.27), (s*.21, -3.54, 3.2), .09, 'track')
    m.part = 'Hopper'
    box((-.8, 1.52, 3.55), (2.34, 2.02, 1.04), 'steel', .11)
    box((-.8, 1.52, 4.63), (2.42, 2.1, 1.83), 'ceramic', .18, taper=1.68)
    box((-.8, 1.52, 5.49), (4.19, 3.76, .51), 'lamp', .11)
    box((-.8, 1.52, 5.79), (4.41, 3.95, .22), 'graphite', .08)
    for side in (-1, 1):
        box((-.8, 1.52+side*1.89, 5.98), (4.45, .26, .36), 'orange')
        box((-.8+side*2.09, 1.52, 5.98), (.27, 3.77, .36), 'steel')
        for y in (.29, 2.72):
            rod((-.8+side*1.4, y, 3.05), (-.8+side*2.06, y, 5.76), .14, 'steel')
    for i in range(5):
        box((-2.32+i*.76, 1.52, 5.92), (.16, 3.58, .12), 'steel')
    m.part = 'Vent'
    for i in range(4):
        box((2.48, 1.75+(i-1.5)*.39, 5.04), (1.26 if i in (0, 3) else 1.67, .32, .14), 'steel')
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Refinery'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', refinery)
    model = refinery()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Refinery', 'FED_B02_', model.sockets if name == 'Base' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Refinery.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
