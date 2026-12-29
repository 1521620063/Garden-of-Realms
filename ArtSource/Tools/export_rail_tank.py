"""FED_U06. Metres, +X forward. Split the same geometry for the running rig."""
import json
from math import pi, sin, cos
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOT = (-.24, 0, 1.58)
PIVOTS = dict(Body=(0, 0, 0), Turret=PIVOT, Breech=PIVOT, Track=(0, 1.43, .50),
              Skirt=(0, 1.43, 1.1), Rail=(.63, .41, 1.78), Vent=(-1.31, .67, 1.76),
              Link=(-2., 1.43, .95), Cell=(.69, .41, 2.01))


def add_track(m, s, suffix):
    box, rod = m.box, m.rod
    m.part = 'Track' + suffix
    box((0, s*1.43, .51), (4.19, .71, .84), 'graphite', .12)
    for x in (-2., -1.21, -.41, .41, 1.21, 2.):
        rod((x, s*1.09, .5), (x, s*1.81, .5), .406, 'steel', n=14)
        rod((x, s*1.81, .5), (x, s*1.84, .5), .24, 'track', n=8)
    for i in range(36):
        m.part = 'Link' if s == 1 and i == 0 else f'Pad{i}{suffix}'
        d = i*(8 + .9*pi)/36
        side = 1 if d < 4 + .45*pi else -1
        d %= 4 + .45*pi
        angle = max(0, d-4)/.45
        x = side*(-2 + min(4, d) + .45*sin(angle))
        box((x, s*1.43, .50+side*.45*cos(angle)), (.268, .86, .1),
            'graphite', .025, (0, angle, 0))


def tank():
    m = Model('FED_U06_Mesh')
    m.sockets = {'Muzzle': (3.83, 0, 1.78), 'Turret': PIVOT}
    m.colliders = [((0, 0, .78), (4.92, 3.6, 1.53))]
    box, rod = m.box, m.rod
    box((0, 0, .61), (4.59, 2.46, .82), 'graphite', .14)
    box((0, 0, 1.05), (5., 2.38, .65), 'steel', .18, taper=.91)
    box((1.46, 0, 1.31), (1.88, 2.28, .34), 'ceramic', .11, (0, .16, 0), .89)
    box((2.32, 0, 1.15), (.2, 1.69, .17), 'lamp')
    for i in range(6):
        box((-2.28 + i*.13, 0, 1.37), (.075, 1.83, .1), 'graphite')
    rod((-.24, 0, 1.31), PIVOT, 1.09, 'graphite', n=20)
    m.part = 'Turret'
    box((-.42, 0, 1.72), (2.35, 2.17, .65), 'steel', .16, taper=.82)
    box((-.78, 0, 2.04), (1.26, 1.72, .22), 'ceramic', .09)
    box((-.91, 0, 2.17), (.76, .45, .06), 'lamp')
    m.part = 'Breech'
    box((.2, 0, 1.97), (1.04, .63, .43), 'graphite', .08)
    box((.14, 0, 2.19), (.39, .56, .08), 'orange')
    for s in (1, -1):
        suffix = '' if s == 1 else 'R'
        add_track(m, s, suffix)
        m.part = 'Skirt' + suffix
        box((0, s*1.43, 1.08), (4.92, .94, .22), 'steel', .09)
        for x in (-1.66, 0, 1.66):
            box((x, s*1.44, 1.22), (1.57, .88, .35), 'ceramic', .11, taper=.86)
            box((x, s*1.85, .95), (1.48, .14, .48), 'steel', .06)
        box((1.59, s*1.43, 1.41), (1.12, .27, .06), 'lamp')
        box((-1.68, s*1.43, 1.41), (.25, .65, .06), 'orange')
        m.part = 'Vent' + suffix
        for i in range(4):
            box((-1.58+i*.19, s*.67, 2.12), (.125, .50, .18), 'graphite', .03, (0, -.25, 0))
        m.part = 'Rail' + suffix
        box((2.13, s*.41, 1.78), (3.4, .39, .4), 'graphite', .065)
        box((1.96, s*.41, 1.95), (2.84, .42, .12), 'ceramic')
        box((2.1, s*.41, 2.01), (3.08, .205, .055), 'glass')
        for x in (.84, 3.49):
            box((x, s*.41, 1.78), (.22, .52, .45), 'orange')
        m.part = 'Cell' + suffix
        box((.69, s*.41, 2.055), (.26, .23, .065), 'lamp')
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'RailTank'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', tank)
    export_realm.reset()
    model = tank()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'RailTank', 'FED_U06_')
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'RailTank.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
