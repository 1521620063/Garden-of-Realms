"""FED_B01. +X points down the launch lane. Coordinates in metres."""
import json
from math import pi, sin, cos
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Cabin=(-.72, 0, 3.58), Beacon=(-.72, 0, 7.35),
              Antenna=(-1.75, 2.96, 6.26), Arm=(4.55, 2.0, 1.72), Signal=(4.98, 1.54, .32))


def station():
    m = Model('FED_B01_Mesh')
    m.sockets = dict(Exit=(8.5, 0, 0), Beacon=PIVOTS['Beacon'], Antenna=PIVOTS['Antenna'])
    m.colliders = [((0, 0, 1.8), (11.6, 11.6, 3.6))]
    box, rod = m.box, m.rod
    box((0, 0, .11), (11.8, 11.8, .22), 'graphite', .1)
    box((0, 0, .21), (11.7, 4.1, .1), 'steel')
    for s in (1, -1):
        m.part = 'Base'
        box((0, s*1.02, .26), (11.72, .23, .12), 'track')
        box((0, s*1.56, .26), (11.72, .46, .10), 'graphite')
        box((0, s*3.87, .43), (11.56, 3.82, .62), 'steel', .21, taper=.91)
        for x in (-4.28, 3.94):
            box((x, s*3.96, 1.15), (2.41, 3.26, 1.25), 'ceramic', .28, taper=.83)
            box((x, s*3.96, 1.76), (1.62, 2.23, .17), 'graphite')
            for i in range(5):
                box((x-.6+i*.3, s*3.96, 1.89), (.15, 1.9, .16), 'track')
            box((x, s*5.54, 1.17), (1.6, .16, .27), 'orange')
        box((-.41, s*3.92, 2.26), (4.96, 3.46, 3.24), 'graphite', .24, taper=.82)
        for x in (-2.31, 1.38):
            box((x, s*3.96, 2.55), (1.03, 3.45, 4.05), 'ceramic', .19, taper=.76)
            box((x, s*3.96, 3.03), (1.13, 3.44, .36), 'orange')
        box((-.46, s*5.58, 2.42), (2.54, .15, .42), 'lamp')
        rod((4.55, s*2., .53), (4.55, s*2., 1.83), .24, 'steel')
        m.part = 'Arm' if s == 1 else 'ArmR'
        box((4.55, s*1.08, 1.72), (.28, 1.86, .27), 'orange')
        for y in (.44, 1.03, 1.62):
            box((4.55, s*y, 1.72), (.30, .23, .29), 'white')
        for i in range(3):
            m.part = 'Signal' if s == 1 and not i else f'Signal_{s}_{i}'
            box((4.98-i*1.04, s*1.54, .355), (.79, .29, .10), 'lamp')
    m.part = 'Cabin'
    box((-.72, 0, 3.89), (4.26, 10.84, .61), 'steel', .19)
    box((-.72, 0, 4.77), (4.54, 10.46, 1.37), 'ceramic', .28, taper=.91)
    box((-.72, 0, 4.96), (4.58, 10.55, .63), 'glass', .15, taper=.98)
    box((-.72, 0, 5.62), (4.81, 10.68, .55), 'ceramic', .17)
    for s in (1, -1):
        box((-.72, s*4.25, 5.91), (4.46, .59, .15), 'lamp')
        box((1.54, s*3.22, 4.86), (.28, .39, 1.46), 'orange')
        box((-.72, s*2.97, 5.91), (3.96, 1.72, .2), 'steel')
        for x in (-2.46, -.72, 1.02):
            rod((x, s*3.74, 5.96), (x, s*3.74, 6.46), .055, 'track')
        rod((-2.46, s*3.74, 6.46), (1.02, s*3.74, 6.46), .065, 'orange')
    rod((-.72, 0, 5.83), (-.72, 0, 6.41), 1.97, 'graphite', 1.72, n=8)
    rod((-.72, 0, 6.4), (-.72, 0, 6.64), 1.62, 'orange', n=8)
    rod((-.72, 0, 6.62), (-.72, 0, 7.26), .55, 'steel', n=8)
    rod((-1.75, 2.96, 5.98), (-1.75, 2.96, 6.26), .44, 'graphite')
    m.part = 'Antenna'
    rod((-1.75, 2.96, 6.26), (-1.75, 2.96, 7.44), .15, 'track')
    box((-1.75, 2.96, 7.42), (.49, 2.29, .72), 'ceramic', .13, (0, -.32, 0))
    box((-1.48, 2.96, 7.46), (.12, 1.93, .39), 'glass')
    rod((-1.75, 2.96, 7.67), (-1.75, 2.96, 8.43), .056, 'orange')
    m.part = 'Beacon'
    for i in range(4):
        a = i*pi/2
        box((-.72+1.09*cos(a), 1.09*sin(a), 7.35), (1.63, .56, .55),
            'amber', .12, (0, -.35, a), .72)
    rod((-.72, 0, 7.19), (-.72, 0, 8.09), .69, 'lamp', .29, n=8)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Station'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', station)
    export_realm.reset()
    model = station()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Station', 'FED_B01_')
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'Station.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
