"""TAI_U06. Grounded armoured swordsman with a five-blade fan, metres."""
from math import pi, cos, sin, radians
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.38), Shoulder=(0, -.57, 2.22), Arm=(0, -.62, 2.09),
              Thigh=(0, -.26, 1.38), Boot=(.08, -.26, .71), Blade=(-.64, 0, 1.68),
              Pearl=(.48, 0, 2.11))


def swordmaster():
    m = Model('TAI_U06_Mesh')
    m.sockets = dict(SwordRoot=PIVOTS['Blade'], Shield=PIVOTS['Pearl'])
    m.colliders = [((0, 0, 1.58), (1.23, 1.98, 3.16))]
    box, rod, ball = m.box, m.rod, m.ball
    rod((0, 0, 1.06), (0, 0, 1.53), .57, 'graphite', .34, 12)
    rod((0, 0, 1.43), (0, 0, 2.23), .31, 'white', .48, 10)
    rod((0, 0, 1.44), (0, 0, 1.57), .385, 'glass', .38)
    box((.36, 0, 1.5), (.11, .23, .23), 'gold', .02, (pi/4, 0, 0))
    for i in range(3):
        box((.36 + i*.041, 0, 1.72 + i*.17), (.13, .59 + i*.076, .197),
            'mint' if i != 1 else 'glass', .045, taper=1.11)
    rod((0, 0, 2.17), (0, 0, 2.46), .51, 'glass', .26, 12)
    ball((.049, 0, 2.661), (.269, .26, .302), 'horn')
    ball((-.048, 0, 2.769), (.336, .31, .328), 'graphite')
    rod((0, 0, 2.839), (0, 0, 2.93), .343, 'mint', .321, 12)
    rod((-.05, 0, 3.), (-.085, 0, 3.286), .189, 'glass', .136, 8)
    rod((-.084, -.34, 3.133), (-.084, .34, 3.133), .036, 'gold')
    for s in (-1, 1):
        rod((.292, s*.041, 2.694), (.259, s*.16, 2.733), .024, 'graphite', .014, 6)
        box((-.26, s*.399, 1.188), (.415, .218, .98), 'white', .052, (s*.28, .19, 0), .7)
        suffix = '' if s == -1 else 'Far'
        m.part = 'Shoulder'+suffix
        for i in range(3):
            box((-.018, s*(.656+.104*i), 2.102+.158*i), (.82, .653, .206),
                ['glass', 'white', 'mint'][i], .057, (s*.28, 0, 0), .85)
        box((0, s*.886, 2.557), (.424, .33, .076), 'lamp', .026, (s*.28, 0, pi/4))
        m.part = 'Arm'+suffix
        rod((0, s*.62, 2.09), (.124, s*.74, 1.534), .211, 'graphite', .165, 9)
        rod((.124, s*.74, 1.534), (.638, s*.584, 1.75), .221, 'white', .154, 9)
        rod((.49, s*.626, 1.688), (.646, s*.584, 1.751), .196, 'mint', .173, 9)
        box((.742, s*.552, 1.837), (.23, .224, .321), 'horn', .055, (0, -.28, 0))
        m.part = 'Thigh'+suffix
        rod((0, s*.26, 1.38), (.08, s*.26, .71), .228, 'graphite', .154, 9)
        m.part = 'Boot'+suffix
        rod((.08, s*.26, .758), (0, s*.26, .137), .183, 'glass', .138, 9)
        box((.19, s*.26, .633), (.203, .299, .358), 'mint', .05, (0, .18, 0), 1.16)
        box((.085, s*.26, .121), (.56, .346, .242), 'graphite', .05, taper=.79)
        box((.28, s*.26, .163), (.224, .351, .144), 'white', .04, (0, -.19, 0))
        m.part = 'Body'

    # Build the five blades from the same local cross section as the in-game fan.
    for i in (0, -1, 1, -2, 2):
        m.part = 'Blade' if not i else 'Blade'+str(i)
        angle = radians(26*i)

        def point(z):
            return (-.64, -i*.178-sin(angle)*z, 1.68+cos(angle)*z)

        rod(point(0), point(.49), .067, 'glass', .073, 8)
        rod(point(.01), point(.106), .093, 'gold', .097, 8)
        box(point(.483), (.168, .514, .12), 'mint', .035, (angle, 0, 0))
        box(point(1.36), (.117, .304, 1.683), 'white', .031, (angle, 0, 0), .81)
        rod(point(2.165), point(2.641), .142, 'mint', .004, 5)
        rod(point(.523), point(2.32), .083, 'glass', .061, 6)
        box(point(.754), (.195, .205, .215), 'mint', .021, (angle+pi/4, 0, 0))
    m.part = 'Pearl'
    ball(PIVOTS['Pearl'], (.164, .164, .164), 'amber')
    m.arc(PIVOTS['Pearl'], .228, .035, 'gold', segments=14)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Swordmaster'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', swordmaster)
    export_realm.reset()
    model = swordmaster()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Swordmaster', 'TAI_U06_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'Swordmaster.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
