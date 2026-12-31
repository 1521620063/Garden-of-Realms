"""TAI_B11. A crown of swords surrounding a rising jade disc, in metres."""
import json
from math import cos, pi, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Exit=(0, -7.5, 0), AirExit=(0, -7.5, 12))
PIVOTS = dict(Base=(0, 0, 0), Lower=(0, .6, .38), Upper=(0, .6, 1.38),
              StepsL=(-.76, -1.7, 2.4), StepsR=(.76, -1.7, 2.4),
              GateL=(-.69, -1.33, 2.48), GateR=(.69, -1.33, 2.48),
              Lift=(0, .6, 2.48), Ring=(0, .6, 5.04))


def tribulation_altar():
    m = Model('TAI_B11_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, .6, 1.22), (5.6, 5.6, 2.44))]
    box, rod = m.box, m.rod

    def disk(z, h, r, mat, end=None):
        rod((0, .6, z), (0, .6, z+h), r, mat, end, 16)

    m.part = 'Base'
    disk(0, .28, 4.39, 'graphite', 4.34)
    disk(.28, .12, 4.34, 'patina')
    for i in range(8):
        a = (i+.5)*pi/4
        x, y = 4.09*cos(a), .6+4.09*sin(a)
        rod((x, y, .21), (x, y, .86), .43, 'slate', .34, 8)
        rod((x, y, .86), (x, y, 1.01), .39, 'gold', .38, 8)
        rod((x, y, 1.01), (x, y, 1.36), .33, 'lamp', .21, 8)
    for name, z, radius in [('Lower', .38, 3.83), ('Upper', 1.38, 2.93)]:
        m.part = name
        disk(z, .69, radius, 'slate', radius-.26)
        disk(z+.69, .12, radius-.25, 'patina', radius-.08)
        disk(z+.81, .19, radius-.08, 'stone')
        disk(z+1, .045, radius-.33, 'steel')
        for i in range(13):
            a = (i-2)*pi/8
            x, y = (radius-.04)*cos(a), .6+(radius-.04)*sin(a)
            box((x, y, z+.43), (.32, .44, .84), 'graphite', .06, (0, -.19, a))
            box((x+.12*cos(a), y+.12*sin(a), z+.53), (.12, .24, .41), 'mint', .03, (0, -.19, a))
    for sign, side in ((-1, 'L'), (1, 'R')):
        m.part = 'Steps'+side
        for i in range(10):
            y, z = -1.88-.3*i, 2.42-.232*i
            box((.76*sign, y, z-.16), (1.51, .34, .32), 'stone', .035)
            box((1.46*sign, y, z+.04), (.21, .34, .34), 'patina')
        rod((sign*1.34, -1.84, 2.09), (sign*1.34, -4.49, .15), .14, 'steel', n=6)
        m.part = 'Gate'+side
        for i in range(5):
            a = (i+.5)*.145
            x, y = sign*2.04*sin(a), .6-2.04*cos(a)
            h = 1.91-.19*i
            box((x, y, 2.45+h/2), (.295, .41, h), 'patina', .04, (0, 0, sign*a))
            box((x, y, 2.47+h), (.31, .45, .15), 'gold', .03, (0, 0, sign*a))
            box((x*1.11, .6+(y-.6)*1.11, 2.67+h/2), (.1, .06, h*.57), 'mint', .01, (0, 0, sign*a))
    m.part = 'Lift'
    disk(2.41, .24, 1.23, 'patina', 1.63)
    disk(2.65, .11, 1.66, 'gold')
    disk(2.76, .15, 1.58, 'mint', 1.51)
    disk(2.91, .064, 1.26, 'glass')
    for i in range(8):
        a = i*pi/4
        box((.84*cos(a), .6+.84*sin(a), 2.98), (.67, .092, .065), 'silk', .01, (0, 0, a))
    disk(2.97, .14, .42, 'mint', .28)

    m.part = 'Ring'
    m.arc((0, .6, 5.04), 3.32, .21, 'mint', segments=32)
    m.arc((0, .6, 4.78), 3.28, .075, 'gold', segments=32)
    for i in range(8):
        a = (i+.5)*pi/4
        u, v = cos(a), sin(a)

        def point(r, z):
            return (r*u, .6+r*v, z)

        rod(point(3.18, 4.09), point(3.36, 5.41), .16, 'lacquer', .12, 8)
        m.ball(point(3.18, 4.09), (.23, .23, .24), 'gold', detail=1)
        box(point(3.38, 5.39), (.42, 1.44, .22), 'gold', .05, (0, .16, a))
        for s in (-1, 1):
            rod(point(3.39, 5.38), (3.42*u-.83*s*v, .6+3.42*v+.83*s*u, 5.69), .145, 'patina', .052, 6)
        rod(point(3.39, 5.43), point(3.89, 7.67), .41, 'silk', .21, 4)
        rod(point(3.89, 7.67), point(4.11, 8.61), .21, 'mint', .012, 4)
        rod(point(3.77, 5.49), point(4.08, 7.67), .07, 'patina', .03, 6)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'TribulationAltar'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', tribulation_altar)
    model = tribulation_altar()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'TribulationAltar', 'TAI_B11_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'TribulationAltar.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
