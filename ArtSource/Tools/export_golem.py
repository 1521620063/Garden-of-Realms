"""ARC_U06, rune golem. +X forward. All dimensions are metres."""
from pathlib import Path
from math import cos, sin, pi, tau
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 2.5), Foot=(0, .69, 1.52), Shoulder=(0, 1.23, 3.09),
              Fist=(.55, 1.74, 1.94), Plate=(.65, .54, 2.58), Seal=(.94, 0, 2.66),
              Ring=(1.85, 0, 2.5), Wedge=(1.6, 0, 2.5), Crack=(0, 1.23, 3.09))


def golem():
    m = Model('ARC_U06_Mesh')
    m.sockets = dict(Fist=PIVOTS['Wedge'])
    m.colliders = [((0, 0, 1.95), (2.3, 3.95, 3.9))]
    box, rod = m.box, m.rod
    box((-.05, 0, 1.58), (1.05, 1.87, .52), 'indigo', .12, taper=.91)
    rod((0, 0, 1.77), (0, 0, 2.51), .25, 'gold', .33, 8)
    for z in (1.84, 2.12):
        rod((0, 0, z), (0, 0, z+.09), .48, 'gold', .42, 8)
    box((0, 0, 2.76), (1.35, 1.91, 1.06), 'indigo', .16, taper=1.14)
    box((-.16, 0, 3.32), (1.12, 1.78, .24), 'gold', .08)
    box((.11, 0, 3.69), (.9, .91, .82), 'white', .15, taper=.73)
    box((.54, 0, 3.69), (.16, .79, .27), 'indigo', .05)
    box((.63, 0, 3.7), (.055, .67, .105), 'lamp', .02)
    rod((.12, 0, 4.06), (.12, 0, 4.36), .25, 'rune', .035, 5)
    rod((.64, 0, 2.66), (.87, 0, 2.66), .48, 'gold', .45, 8)
    rod((.87, 0, 2.66), (.9, 0, 2.66), .36, 'indigo', n=8)
    rod((0, -1.76, 3.09), (0, 1.76, 3.09), .26, 'gold', n=12)
    m.part = 'Seal'
    for sign in (-1, 1):
        for z in (2.57, 2.82):
            rod((.95, sign*.23, z+.08), (.95, 0, z-.09), .065, 'rune', n=5)
    for s in (1, -1):
        suffix = '' if s == 1 else 'Far'
        m.part = 'Foot'+suffix
        box((-.15, s*.69, 1.14), (.79, .78, .83), 'indigo', .12)
        box((.05, s*.69, .66), (1.03, .91, .82), 'stone', .16, taper=.81)
        box((.12, s*.69, .25), (1.45, 1., .5), 'indigo', .11, taper=.85)
        box((.57, s*.69, .32), (.62, 1.03, .39), 'white', .09, taper=.88)
        box((.47, s*.69, .74), (.17, .62, .25), 'gold', .03)
        m.part = 'Plate'+suffix
        box((.72, s*.62, 2.61), (.4, .48, 1.03), 'white', .07, (.17*s, 0, 0), .78)
        box((.91, s*.61, 2.6), (.085, .22, .78), 'gold', .035)
        m.part = 'Shoulder'+suffix
        rod((0, s*1.06, 3.09), (0, s*2.14, 3.09), .48, 'indigo', .59, 8)
        for i in range(3):
            y = s*(1.26+i*.42)
            z = 3.37-i*.13
            box((-.08, y, z), (1.53, .39, 1.03), 'white' if i != 1 else 'stone', .11, taper=.84)
            box((-.08, y, z+.51), (.95, .19, .12), 'gold', .04)
        box((0, s*1.74, 2.52), (.68, .81, .89), 'indigo', .13)
        rod((0, s*2.15, 3.09), (0, s*2.33, 3.09), .35, 'gold', .31, 8)
        m.part = 'Crack'+suffix
        for i in range(3):
            x = .17 if i % 2 else -.16
            rod((x, s*(1.1+i*.42), 3.98-i*.13), (-x, s*(1.52+i*.42), 3.85-i*.13),
                .052, 'graphite', .027, 5)
        m.part = 'Fist'+suffix
        box((.55, s*1.74, 1.94), (1.38, 1.05, 1.14), 'indigo', .16)
        box((.79, s*1.74, 1.93), (.85, 1.22, 1.29), 'white', .15, taper=.91)
        box((1.23, s*1.74, 1.94), (.2, 1.08, 1.1), 'gold', .07)
        box((1.35, s*1.74, 1.94), (.08, .78, .78), 'indigo', .025)
        box((1.4, s*1.74, 1.94), (.055, .43, .43), 'rune', .02, (pi/4, 0, 0))
        for i in range(3):
            box((.86, s*(1.41+i*.33), 1.32), (.86, .29, .31), 'stone', .06)
    for i in range(2):
        m.part = 'Ring' if not i else 'RingFront'
        x = 1.85+i*.56
        points = [(x, .63*cos(tau*j/16), 2.5+.63*sin(tau*j/16)) for j in range(17)]
        for j in range(16):
            rod(points[j], points[j+1], .079, 'gold' if j % 4 else 'rune', n=6)
    m.part = 'Wedge'
    rod((1.36, 0, 2.5), (1.82, 0, 2.5), .18, 'stone', .35, 4)
    rod((1.82, 0, 2.5), (2.46, 0, 2.5), .35, 'rune', .015, 4)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Golem'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', golem)
    export_realm.reset()
    model = golem()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Golem', 'ARC_U06_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Golem.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
