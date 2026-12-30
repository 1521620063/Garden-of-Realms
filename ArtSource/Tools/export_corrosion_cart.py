"""NGT_U08. Torsion cart with a sealed acid jar and split cradle, metre space."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, PALETTE

COLORS = dict(NIGHT, acid='86E468')
PALETTE.update(COLORS)
PIVOTS = dict(Body=(0, 0, .92), Wheel=(1.42, 1.39, .78), Arm=(.49, 0, 2.29),
              Winch=(1.38, 0, 1.38), Latch=(1.15, 0, 1.77),
              Jar=(-2.46, 0, 3.10), Lid=(-2.73, 0, 3.64))


def corrosion_cart():
    m = Model('NGT_U08_Mesh')
    m.sockets = dict(Sling=PIVOTS['Jar'])
    m.colliders = [((0, 0, 1.11), (4.28, 2.97, 2.22))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    box((0, 0, .92), (4.37, 2.19, .43), 'basalt', .13, taper=.94)
    for x in (-1.42, 1.42):
        rod((x, -1.52, .78), (x, 1.52, .78), .18, 'ironrust', n=8)
    for s in (-1, 1):
        y = s*.93
        box((-.04, y, 1.16), (4.61, .33, .31), 'dusk', .08)
        for x in (-1.17, 1.96):
            rod((x, y, 1.23), (.49, y, 2.29), .204, 'basalt', .159, 8)
            rod((x, y*1.19, 1.23), (.49, y*1.19, 2.29), .073, 'horn', .046, 6)
        rod((.49, y, 2.29), (.49, s*1.29, 2.29), .369, 'ironrust', .206, 8)
        box((-.99, y, 1.46), (1.02, .44, .134), 'lamp', .04, (0, -.25, 0))
        rod((.49, y, 2.31), (.29, y, 2.95), .149, 'horn', .017, 7)
        rod((1.68, y, 1.19), (2.49, y*.48, 1.76), .176, 'dusk', .067, 7)
        for x in (-1.42, 1.42):
            m.part = 'Wheel' if s == 1 and x > 0 else f'Wheel{s}_{x}'
            yc = s*1.39
            rod((x, yc-.19, .78), (x, yc+.19, .78), .78, 'graphite', n=24)
            rod((x, yc+.18*s, .78), (x, yc+.224*s, .78), .641, 'basalt', n=16)
            rod((x, yc+.21*s, .78), (x, yc+.353*s, .78), .281, 'ironrust', .157, 8)
            for i in range(6):
                a = tau*i/6
                rod((x+.19*cos(a), yc+.24*s, .78+.19*sin(a)),
                    (x+.667*cos(a), yc+.24*s, .78+.667*sin(a)), .067, 'dusk', .049, 6)
        m.part = 'Body'
    rod((.49, -1.1, 2.29), (.49, 1.1, 2.29), .165, 'graphite')
    m.part = 'Winch'
    rod((1.38, -1.15, 1.38), (1.38, 1.15, 1.38), .265, 'ironrust', n=12)
    for i in range(6):
        y = -.53+i*.19
        rod((1.38, y, 1.38), (1.38, y+.133, 1.38), .31, 'horn', n=10)
    for s in (-1, 1):
        rod((1.38, s*1.09, 1.38), (1.62, s*1.09, 1.81), .076, 'graphite')
        rod((1.62, s*1.09, 1.81), (1.62, s*1.45, 1.81), .081, 'horn')
    m.part = 'Latch'
    box((1.15, 0, 1.77), (.32, 1.08, .193), 'ironrust', .052)
    for s in (-1, 1):
        rod((1.15, s*.439, 1.77), (1.29, s*.439, 2.40), .093, 'horn', .063, 7)
    m.part = 'Arm'
    rod((1.32, 0, 2.19), (-2.46, 0, 2.62), .298, 'dusk', .198, 8)
    for s in (-1, 1):
        rod((.51, s*.26, 2.29), (-2.46, s*.623, 2.78), .124, 'horn', .079, 7)
    for i in range(4):
        x = -.15-.436*i
        rod((x, 0, 2.36-.114*x), (x-.13, 0, 2.38-.114*x), .291, 'ironrust', n=8)
    rod((-2.46, 0, 2.49), (-2.46, 0, 2.69), .53, 'basalt', .68, 10)
    for i in range(8):
        a = tau*i/8
        rod((-2.46+.551*cos(a), .551*sin(a), 2.59),
            (-2.46+.723*cos(a), .723*sin(a), 3.29), .081, 'horn', .039, 6)
    m.part = 'Jar'
    ball((-2.46, 0, 3.10), (.612, .612, .548), 'acid')
    for z, r in ((2.87, .563), (3.36, .546), (3.54, .351)):
        rod((-2.46, 0, z), (-2.46, 0, z+.081), r, 'basalt', n=12)
    m.part = 'Lid'
    rod((-2.46, 0, 3.59), (-2.46, 0, 3.73), .394, 'ironrust', .337, 8)
    box((-2.46, 0, 3.758), (.413, .413, .12), 'acid', .03, (0, 0, .785))
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'CorrosionCart'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', corrosion_cart)
    export_realm.reset()
    model = corrosion_cart()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'CorrosionCart', 'NGT_U08_')
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'CorrosionCart.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
