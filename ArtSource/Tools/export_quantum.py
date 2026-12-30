"""Federation quantum works. Coordinates in metres, UE forward exit at +Y."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Front=(0, -2.90, .33), Rear=(0, 2.90, .33))
for side, suffix in ((-1, 'L'), (1, 'R')):
    PIVOTS['Clamp'+suffix] = (3.20*side, 0, 2.81)
    PIVOTS['Wall'+suffix] = (4.02*side, 0, .33)
    PIVOTS['Gate'+suffix] = (2.96*side, -4.26, .28)
    PIVOTS['Roof'+suffix] = (3.01*side, 0, 5.22)


def quantum():
    m = Model('FED_B11_Mesh')
    m.sockets = dict(Exit=(0, -4.26, .28), AirExit=(0, 0, 6.90))
    m.colliders = [((0, 0, .13), (9.84, 9.8, .26))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .13), (9.84, 9.80, .26), 'graphite', .32)
    box((0, 0, .255), (6.50, 9.74, .05), 'steel', .02)
    for i in range(9):
        box((0, (i-4)*1.04, .285), (2.06, 1.01, .03), 'track', .01)
    for s, suffix in ((-1, 'L'), (1, 'R')):
        m.part = 'Base'
        box((s*1.47, 0, .295), (.74, 9.74, .05), 'graphite', .016)
        for dx in (1.26, 1.69):
            box((s*dx, 0, .327), (.105, 9.7, .035), 'track', .014)
        box((4.02*s, 0, .43), (1.71, 9.58, .45), 'steel', .18)
        m.colliders.append(((4.02*s, 0, 1.08), (1.65, 9.5, 2.15)))
        for y in (-4.04, 4.04):
            box((s*3.99, y, 1.04), (1.70, 1.43, 1.51), 'ceramic', .21, taper=.85)
            box((s*3.98, y, 1.79), (1.19, 1.10, .19), 'graphite', .075)
            for j in range(5):
                box((s*3.98, y+(j-2)*.18, 1.91), (.94, .078, .1), 'track', .018)
            box((s*3.12, y, 1.12), (.37, 1.36, 1.78), 'steel', .08)
            box((s*3.12, y*1.171, 1.23), (.16, .09, 1.11), 'lamp', .025)
        for j in range(8):
            box((s*2.65, (j-3.5)*1.14, .30), (.22, .45, .05), 'orange', .02)
        m.part = 'Wall'+suffix
        box((4.02*s, 0, 1.10), (1.68, 4.63, 1.51), 'graphite', .12)
        for j in range(3):
            y = (j-1)*1.51
            box((4.04*s, y, 1.95), (1.58, 1.44, .68), 'ceramic', .14, taper=.85)
            box((4.02*s, y, 2.32), (.99, .80, .1), 'glass', .04)
            box((4.02*s, y, 2.39), (.18, .6, .045), 'lamp', .018)
            box((4.88*s, y, 1.19), (.12, 1.33, .85), 'steel', .055)
        m.part = 'Gate'+suffix
        box((1.49*s, -4.26, 1.30), (2.94, .35, 2.02), 'steel', .13)
        for j in range(3):
            box(((.53+j*.96)*s, -4.46, 1.30), (.89, .15, 1.65), 'track', .07)
        box((.14*s, -4.49, 1.28), (.16, .13, 1.87), 'orange', .035)
        box((1.54*s, -4.26, 2.34), (2.74, .29, .12), 'ceramic', .05)
        m.part = 'Roof'+suffix
        box((1.51*s, 0, 5.22), (2.98, 4.32, .32), 'steel', .08)
        for j in range(4):
            box(((.40+j*.73)*s, 0, 5.44), (.68, 4.24, .13), 'track', .06)
        box((.11*s, 0, 5.53), (.11, 3.56, .08), 'lamp', .035)
        for y, name in ((-2.90, 'Front'), (2.90, 'Rear')):
            m.part = name
            box((3.85*s, y, 2.75), (1.32, 1.22, 4.83), 'graphite', .17)
            box((3.93*s, y, 2.78), (1.07, 1.38, 4.56), 'ceramic', .16, taper=.92)
            box((3.86*s, y, 1.06), (1.56, 1.41, 1.45), 'steel', .21)
            box((3.14*s, y, 3.16), (.26, 1.08, 3.71), 'track', .09)
            box((3.43*s, y, 5.25), (1.72, 1.47, 1.56), 'ceramic', .27, taper=.78)
            box((2.74*s, y, 5.67), (.86, 1.50, .97), 'steel', .15)
            box((2.74*s, y, 6.18), (.48, 1.06, .14), 'orange', .06)
            box((3.61*s, y-.702, 3.23), (.12, .07, 2.10), 'lamp', .024)
            m.part = 'Clamp'+suffix
            rod((s*3.32, y, 2.81), (s*2.74, y, 2.81), .21, 'track', n=12)
            box((s*2.71, y, 2.81), (.48, .91, .92), 'orange', .09)
            box((s*2.44, y, 2.81), (.14, .68, .72), 'graphite', .055)
            box((s*2.35, y, 2.81), (.06, .54, .14), 'lamp', .022)
    for y, name in ((-2.90, 'Front'), (2.90, 'Rear')):
        m.part = name
        box((0, y, 5.62), (5.66, 1.26, .93), 'graphite', .17)
        box((0, y, 6.10), (4.79, 1.15, .22), 'ceramic', .08)
        box((0, y-.635, 5.65), (3.82, .08, .13), 'lamp', .03)
        for i in range(8):
            box(((i-3.5)*.45, y, 6.24), (.33, .62, .08), 'steel', .03)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Quantum'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', quantum)
    model = quantum()
    assert set(model.parts) == set(PIVOTS)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Quantum', 'FED_B11_', model.sockets if name == 'Base' else None)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Quantum.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
