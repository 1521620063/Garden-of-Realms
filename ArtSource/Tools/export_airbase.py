"""FED_B08. Folding hangar, hinged blast deflector and runway chase lights, in metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Deck=(0, 0, 0), RoofL=(-4.57, 2.08, 2.6),
              RoofR=(4.57, 2.08, 2.6), Deflector=(0, 3.62, .57), Lights=(0, 0, .54))


def airbase():
    m = Model('FED_B08_Mesh')
    m.sockets = dict(AirExit=(0, 0, .95))
    m.colliders = [((0, 0, .25), (9.76, 9.8, .5)), ((0, 2.09, 1.58), (9.5, 3.1, 2.22))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .15), (9.88, 9.92, .3), 'graphite', .13)
    box((0, 0, .33), (9.71, 9.74, .15), 'steel')
    for s in (-1, 1):
        box((4.66*s, 2.01, 1.36), (.51, 3.42, 2.14), 'steel', .11)
        box((4.65*s, 2.08, 2.52), (.51, 3.52, .24), 'track')
        for y in (.5, 2., 3.52):
            box((4.66*s, y, 1.37), (.55, .49, 2.29), 'ceramic', .1)
            box((4.66*s, y, 2.35), (.57, .52, .24), 'orange')
        for y in (-.43, -1.94, -3.45, -4.5):
            box((4.54*s, y, .53), (.72, 1.29 if y > -4 else .55, .49), 'ceramic', .09)
        box((4.32*s, 4.29, .64), (1.03, .96, .68), 'track', .1)
        box((4.32*s, 4.29, 1.01), (.77, .72, .11), 'lamp')
        for i in range(6):
            box((s*3.78, i*1.4-3.86, .47), (.65, 1.32, .17), 'steel')
        rod((s*3.18, 3.62, .57), (s*3.85, 3.62, .57), .17, 'steel', n=12)
    m.part = 'Deck'
    for i in range(10):
        y = i*.93-4.18
        box((0, y, .433), (6.84, .91, .13), 'graphite', .025)
        for s in (-1, 1):
            box((s*3.22, y, .51), (.12, .86, .038), 'track', .01)
        if i < 5:
            box((0, y, .51), (.12, .42, .035), 'white', .01)
    for s in (-1, 1):
        for i in range(5):
            box((s*(.63+i*.44), -4.21, .52), (.23, .48, .04), 'white', .012)
        box((s*2.99, -.72, .51), (.1, 7.45, .038), 'orange', .01)
    for s, name in ((-1, 'RoofL'), (1, 'RoofR')):
        m.part = name
        box((2.29*s, 2.08, 2.62), (4.54, 3.15, .29), 'steel', .08)
        box((2.29*s, 2.08, 2.87), (4.51, 3.12, .31), 'ceramic', .12, taper=.95)
        box((2.26*s, .52, 2.65), (2.8, .09, .09), 'lamp', .03)
        for i in range(3):
            box((2.06*s, 1.14+i*.94, 3.04), (3.35, .86, .085), 'white', .038)
        for i in range(6):
            box((4.02*s, 1.02+i*.42, 3.025), (.31, .18, .06), 'graphite', .02)
        box((.27*s, 2.08, 3.03), (.13, 2.61, .07), 'orange', .02)
    m.part = 'Deflector'
    rod((-3.41, 3.62, .57), (3.41, 3.62, .57), .12, 'graphite', n=12)
    for i in range(6):
        x = (i-2.5)*1.1
        box((x, 4.21, .61), (1.07, 1.17, .15), 'orange', .045)
        box((x, 4.24, .7), (.88, .83, .05), 'steel', .014)
    m.part = 'Lights'
    for s in (-1, 1):
        for i in range(3):
            box((3.22*s, -1.05+i*1.12, .56), (.15, .52, .058), 'lamp', .022)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Airbase'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', airbase)
    model = airbase()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Airbase', 'FED_B08_', model.sockets if name == 'Deck' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'Airbase.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
