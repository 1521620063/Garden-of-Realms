"""FED_B06. Glass observation hall, rail scanner and telescoping scale. Metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE

COLORS = {'lab_glass': '4596A6'}
PALETTE.update(COLORS)
PIVOTS = dict(Base=(0, 0, 0), Hall=(0, 0, .54), Glass=(0, 0, .54),
              Scanner=(0, 0, 3.83), Gauge=(3.38, -2.76, 1.06), Cracks=(0, 0, .54))


def lab(damaged=False):
    m = Model('FED_B06_Mesh')
    m.sockets = dict(Lab=(0, 0, 1.65))
    m.colliders = [((0, 0, 1.93), (7.45, 6.41, 3.86))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .14), (7.86, 6.98, .28), 'graphite', .12)
    box((0, 0, .41), (7.61, 6.74, .32), 'ceramic', .13, taper=.97)
    box((0, 0, .61), (6.08, 4.71, .17), 'steel')
    for s in (-1, 1):
        box((0, 3.05*s, .57), (5.68, .46, .21), 'track')
        box((0, 3.05*s, .7), (3.56, .18, .09), 'lamp')
        for i in range(-3, 4):
            box((3.47*s, i*.56, .66), (.44, .34, .21), 'graphite')
        for x in (-1.72, 1.72):
            box((x, s*1.29, 1.), (1.33, .77, .65), 'ceramic', .11)
            box((x, s*1.29, 1.36), (1.13, .61, .1), 'glass')
    rod((0, 0, .69), (0, 0, 1.11), 1.08, 'graphite', n=20)
    rod((0, 0, 1.1), (0, 0, 1.25), .96, 'orange', n=20)
    rod((0, 0, 1.23), (0, 0, 1.65), .75, 'lamp', n=20)
    box((3.38, -2.76, .83), (.81, .83, .57), 'steel', .1)
    box((3.38, -2.76, 1.12), (.54, .53, .11), 'graphite')
    m.part = 'Hall'
    for s in (-1, 1):
        for x in (-2.86, 2.86):
            box((x, s*2.22, 2.11), (.42, .46, 3.16), 'ceramic', .1)
            box((x, s*2.22, 3.53), (.51, .51, .35), 'orange')
        for x in (-1.22, 1.22):
            box((x, s*2.22, 2.03), (.13, .22, 2.95), 'track')
        box((0, s*2.22, 3.59), (6.26, .36, .35), 'ceramic')
        box((0, s*2.22, 3.79), (6.02, .19, .12), 'graphite')
        box((s*2.89, 0, 3.57), (.29, 4.6, .31), 'steel')
        box((s*1.22, 0, 3.57), (.085, 4.4, .09), 'track')
    m.part = 'Glass'
    for s in (-1, 1):
        box((0, s*2.21, 2.04), (5.63, .045, 2.92), 'lab_glass', .006)
        box((s*2.82, 0, 2.04), (.045, 4.39, 2.92), 'lab_glass', .006)
    box((0, 0, 3.55), (5.6, 4.25, .05), 'lab_glass', .006)
    m.part = 'Scanner'
    for s in (-1, 1):
        box((0, s*2.22, 3.94), (.72, .68, .33), 'steel', .08)
        box((0, s*2.22, 4.16), (.46, .55, .26), 'orange')
    box((0, 0, 4.24), (.45, 4.59, .24), 'ceramic', .08)
    box((0, 0, 4.39), (.19, 3.76, .085), 'orange')
    box((0, 0, 4.02), (.23, 3.93, .19), 'lamp')
    m.part = 'Gauge'
    box((3.38, -2.76, 2.73), (.32, .33, 3.34), 'orange')
    for i in range(9):
        box((3.38, -2.95, 1.41 + i*.34), (.42 if i % 2 else .24, .11, .1), 'graphite')
    box((3.38, -2.76, 4.48), (.53, .55, .23), 'lamp')
    if damaged:
        m.part = 'Cracks'
        for path in [[(-2.5, 1.8), (-1.85, .83), (-.8, .54), (-.29, -.38), (.8, -.82), (1.4, -2.)],
                     [(-.8, .54), (-.25, 1.28), (1., 1.44), (1.77, 2.)],
                     [(-.29, -.38), (-1.34, -1.43), (-2.46, -1.58)]]:
            for a, b in zip(path, path[1:]):
                rod((*a, 3.64), (*b, 3.64), .046, 'white', n=6)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'ResearchLab'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', lab)
    model = lab(damaged=True)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'ResearchLab', 'FED_B06_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'ResearchLab.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
