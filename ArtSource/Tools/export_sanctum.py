"""ARC_B01. +X is the core exit. Dimensions in metres."""
import json
from math import pi, sin, cos, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Dome=(-.64, 0, 3.75), Beacon=(-.64, 0, 7.67),
              Ring=(-.64, 0, 5.21), Scribe=(-.64, 0, 3.75), Door=(3.14, .59, 2.13),
              Step=(3.4, 0, 1.14), Crack=(-.64, 0, 3.75))


def sanctum():
    m = Model('ARC_B01_Mesh')
    m.sockets = dict(Exit=(8.5, 0, 0), Beacon=PIVOTS['Beacon'])
    m.colliders = [((0, 0, 1.8), (10.3, 11.6, 3.6)), ((-.64, 0, 5.), (4.9, 4.9, 2.5))]
    box, rod = m.box, m.rod

    def drum(z, top, r, end, mat):
        rod((-.64, 0, z), (-.64, 0, top), r, mat, end, 24)

    m.part = 'Base'
    for z, top, r, end, mat in [
        (0, .34, 5.26, 5.17, 'stone'), (.34, .49, 5.11, 4.93, 'gold'),
        (.49, .89, 4.78, 4.42, 'indigo'), (.89, 1.19, 3.92, 3.94, 'graphite'),
        (1.19, 1.46, 4.46, 4.66, 'white'), (1.46, 1.57, 4.7, 4.62, 'gold'),
        (1.57, 3.55, 3.41, 3.34, 'indigo'), (3.45, 3.7, 3.98, 4.23, 'white'),
        (3.7, 3.81, 4.23, 4.18, 'gold')]:
        drum(z, top, r, end, mat)
    for j in range(1, 16):
        a = tau*j/16
        x, y = -.64+3.86*cos(a), 3.86*sin(a)
        rod((x, y, 1.55), (x, y, 3.47), .25, 'white', .19, 7)
        box((x, y, 3.32), (.52, .54, .22), 'gold', .04, (0, 0, a))
        box((x, y, 1.69), (.53, .57, .24), 'lamp', .04, (0, 0, a))
    for side in (-1, 1):
        y = side*4.8
        for z, end, r, r2, mat in [
            (.02, .69, 1.12, .95, 'indigo'), (.69, 3.85, .87, .68, 'white'),
            (3.85, 4.19, .81, .89, 'gold'), (4.19, 4.72, .68, .68, 'lamp'),
            (4.72, 5.99, .96, .14, 'indigo'), (5.99, 6.41, .18, .015, 'gold')]:
            rod((.63, y, z), (.63, y, end), r, mat, r2, 8)
        box((3.1, side*1.4, 1.99), (1.68, .57, 3.36), 'white', .12, taper=.84)
        box((3.75, side*1.4, 2.31), (.42, .43, 1.95), 'gold', .06)
        box((3.97, side*1.4, 2.31), (.08, .26, 1.36), 'rune', .02)
    box((3.16, 0, 3.77), (1.99, 3.65, .47), 'stone', .12, taper=.84)
    box((3.21, 0, 4.05), (1.88, 3.58, .16), 'gold', .06)
    for i in range(6):
        x, z = 3.4+i*.46, 1.14-i*.18
        box((x, 0, z-.105), (.415, 2.47, .16), 'indigo', .035)
        m.part = 'Step' if not i else f'Step{i}'
        box((x, 0, z), (.34, 2.28, .064), 'amber', .025)
        m.part = 'Base'
    for side in (1, -1):
        m.part = 'Door' if side == 1 else 'FarDoor'
        box((3.14, side*.59, 2.13), (.23, 1.19, 2.63), 'indigo', .06)
        box((3.29, side*.12, 2.13), (.09, .14, 2.57), 'gold', .03)
        box((3.29, side*.52, 2.23), (.12, .54, .54), 'crystal', .04, (pi/4, 0, 0))
    m.part = 'Dome'

    def roof(a, b, offset=0.):
        r = (3.31+offset)*cos(b)
        return (-.64+r*cos(a), r*sin(a), 3.78+(3.5+offset)*sin(b))

    for i in range(10):
        b, c = i*pi/20, (i+1)*pi/20
        drum(roof(0, b)[2], roof(0, c)[2], 3.31*cos(b), max(.04, 3.31*cos(c)), 'indigo')
    for j in range(12):
        a = tau*j/12
        for i in range(8):
            rod(roof(a, i*pi/18), roof(a, (i+1)*pi/18), .059, 'gold', n=5)
        box(roof(a+pi/12, .34, .03), (.13, .48, .47), 'rune', .04, (pi/4, -.32, a+pi/12))
    drum(6.96, 7.25, 1.37, 1.01, 'gold')
    drum(7.25, 7.45, .94, .78, 'white')
    m.part = 'Beacon'
    rod((-.64, 0, 7.36), (-.64, 0, 7.89), .35, 'crystal', .72, 8)
    rod((-.64, 0, 7.89), (-.64, 0, 8.94), .72, 'amber', .02, 8)
    m.part = 'Ring'
    for j in range(48):
        a, b = tau*j/48, tau*(j+1)/48
        rod((-.64+4.94*cos(a), 4.94*sin(a), 5.21), (-.64+4.94*cos(b), 4.94*sin(b), 5.21),
            .138, 'gold', n=7)
        if not j % 3:
            box((-.64+4.94*cos(a), 4.94*sin(a), 5.21), (.59, .17, .35),
                'white' if j % 12 else 'amber', .05, (0, 0, a))
    m.part = 'Scribe'
    rod((3., 0, 3.82), (3., 0, 4.54), .33, 'white', .15, 7)
    m.ball((3., 0, 4.69), (.23, .23, .24), 'indigo', detail=1)
    rod((2.95, 0, 4.39), (2.62, .19, 4.56), .085, 'gold', n=6)
    rod((2.67, .19, 4.45), (2.54, .25, 4.96), .057, 'amber', n=5)
    m.part = 'Crack'
    for j in range(3):
        a = j*tau/3+.18
        points = [roof(a+(.16 if i%2 else 0.), .04+i*.16, .095) for i in range(10)]
        for i in range(9):
            rod(points[i], points[i+1], .094, 'graphite', .065, 5)
        rod(points[4], roof(a-.41, .86, .08), .084, 'graphite', .027, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Sanctum'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', sanctum)
    export_realm.reset()
    model = sanctum()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Sanctum', 'ARC_B01_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Sanctum.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
