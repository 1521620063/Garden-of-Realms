"""NGT_U01. Two-wheeled reliquary and hooded wick, metre space, +X forward."""
import json
from math import atan2, cos, hypot, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model, PALETTE, prism

NIGHT = dict(basalt='342B46', dusk='827498', ironrust='AB5544', coldwick='86CEFF')
PALETTE.update(NIGHT)
PIVOTS = dict(Body=(0, 0, .88), Chest=(-.2, 0, .95), Lid=(-.92, 0, 1.66),
              Wick=(1.45, 0, 1.36), Wheel=(0, 1.84, .81),
              Lock=(.53, 0, 1.54), Cargo=(-.2, 0, 1.31))


def soul_cart():
    m = Model('NGT_U01_Mesh')
    m.sockets = dict(Cargo=PIVOTS['Cargo'])
    m.colliders = [((0, 0, .87), (2.47, 3.19, 1.74))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    rod((0, -1.98, .81), (0, 1.98, .81), .155, 'graphite')
    box((.04, 0, .84), (2.46, 2.09, .33), 'basalt', .11)
    box((1.32, 0, 1.04), (.82, .86, .42), 'dusk', .103, taper=.68)
    for s in (-1, 1):
        rod((-1.31, .87*s, 1.01), (1.41, .39*s, 1.17), .115, 'horn', .057, 8)
        box((.89, .65*s, 1.13), (.65, .29, .14), 'lamp', .045, (0, 0, -.43*s))
        rod((1.45, .28*s, 1.23), (1.45, .24*s, 1.97), .043, 'ironrust', n=7)
    rod((1.45, 0, 1.21), (1.45, 0, 1.36), .367, 'graphite', .278, 8)
    rod((1.45, 0, 1.93), (1.45, 0, 2.19), .327, 'basalt', .018, 8)
    m.part = 'Wick'
    ball((1.45, 0, 1.559), (.156, .16, .216), 'coldwick')
    rod((1.45, 0, 1.62), (1.4, 0, 1.872), .142, 'coldwick', .012, 7)
    outline = [(-.43, -1.5), (.43, -1.5), (.74, -.85), (.52, 1.52), (-.52, 1.52), (-.74, -.85)]

    def slab(low, high, mat, scale):
        m.add([(x*scale-.2, y*scale, z) for z in (low, high) for x, y in outline], prism(6, 2), mat)

    m.part = 'Chest'
    slab(.95, 1.13, 'basalt', 1.)
    for i, (x, y) in enumerate(outline):
        u, v = outline[(i+1) % 6]
        box(((x+u)*.5-.2, (y+v)*.5, 1.378), (hypot(u-x, v-y)+.053, .119, .568),
            'basalt', .026, (0, 0, atan2(v-y, u-x)))
        rod((x-.2, y, 1.07), (x-.2, y, 1.7), .104, 'ironrust', .082, 7)
    m.part = 'Lid'
    slab(1.655, 1.747, 'horn', 1.04)
    slab(1.745, 1.859, 'dusk', .925)
    slab(1.857, 1.895, 'basalt', .749)
    for s in (-1, 1):
        rod((-.91, .61*s, 1.661), (-.91, .94*s, 1.661), .108, 'ironrust')
        rod((-.536, -.7*s, 1.91), (.155, .7*s, 1.91), .084, 'horn', .035, 7)
    box((-.2, 0, 1.99), (.51, .51, .15), 'lamp', .045, (0, 0, .785))
    m.part = 'Lock'
    box((.538, 0, 1.57), (.18, .429, .544), 'ironrust', .053)
    box((.61, 0, 1.65), (.117, .223, .24), 'coldwick', .036, (.785, 0, 0))
    m.part = 'Cargo'
    for i, h in enumerate((.27, .39, .32, .36, .26)):
        y = -.98+i*.49
        x = -.2+.13*(-1)**i
        rod((x, y, 1.13), (x, y, 1.13+h), .234, 'crystal', .179, 5)
        rod((x, y, 1.13+h), (x+.056, y, 1.25+h), .179, 'glass', .017, 5)
    for s in (-1, 1):
        m.part = 'Wheel' if s == 1 else 'WheelR'
        y = s*1.84
        rod((0, y-.192, .81), (0, y+.192, .81), .81, 'graphite', n=24)
        rod((0, y+.185*s, .81), (0, y+.221*s, .81), .654, 'dusk', n=16)
        rod((0, y+.212*s, .81), (0, y+.35*s, .81), .286, 'ironrust', .172, 8)
        for j in range(12):
            a = j*tau/12
            box((.766*sin(a), y, .81+.766*cos(a)), (.151, .437, .085),
                'horn' if j % 3 == 0 else 'basalt', .021, (0, a, 0))
            if j % 2 == 0:
                rod((.165*sin(a), y+.242*s, .81+.165*cos(a)),
                    (.62*sin(a), y+.242*s, .81+.62*cos(a)), .071, 'horn', .039, 7)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'SoulCart'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', soul_cart)
    export_realm.reset()
    model = soul_cart()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'SoulCart', 'NGT_U01_')
    entry.update(Pivots=PIVOTS, Palette={**EXTRA, **NIGHT})
    (export_realm.OUT/'SoulCart.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
