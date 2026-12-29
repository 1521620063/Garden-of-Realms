"""ARC_U08. Suspended split dais and high ember. Metres, +X forward."""
from math import cos, sin, pi, tau
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model

PIVOTS = dict(Dais=(0, 1.08, .45), Body=(-.35, 0, .83), Hem=(-.56, 0, 1.97),
              Sleeve=(-.31, .49, 2.56), Core=(.99, 0, 3.92))


def pyromancer():
    m = Model('ARC_U08_Mesh')
    m.sockets = dict(Focus=PIVOTS['Core'])
    m.colliders = [((0, 0, .46), (3.3, 4.85, .81)), ((-.26, 0, 2.01), (1.36, 1.69, 2.26))]
    box, rod = m.box, m.rod
    for s in (1, -1):
        m.part = 'Dais' if s == 1 else 'FarDais'
        box((0, s*.99, .43), (3.35, 2.02, .49), 'indigo', .18, taper=1.08)
        box((0, s*.98, .68), (3.52, 2., .13), 'gold', .05)
        box((0, s*.94, .77), (3.36, 1.91, .16), 'white', .07)
        for j in range(5):
            a = pi*(.12+.19*j)
            x, y = 1.63*cos(a), s*2.08*sin(a)
            box((x, y, .61), (.55, .78, .74), 'stone', .09, (0, 0, s*a), .84)
            box((x, y, 1.), (.39, .64, .09), 'gold', .03, (0, 0, s*a))
            box((x, y, 1.06), (.18, .44, .08), 'rune', .02, (0, 0, s*a))
        rod((0, s*2.14, .01), (0, s*2.14, .52), .11, 'gold', .42, 6)
        rod((0, s*2.14, 1.03), (0, s*2.14, 1.48), .26, 'amber', .01, 5)
        m.part = 'Sleeve' if s == 1 else 'FarSleeve'
        rod((-.31, s*.49, 2.56), (.22, s*.8, 2.25), .23, 'indigo', .29)
        rod((.22, s*.8, 2.25), (.77, s*.65, 2.87), .22, 'white', .37)
        rod((.7, s*.67, 2.79), (.79, s*.65, 2.89), .39, 'gold', .37)
        box((.91, s*.57, 3.), (.39, .25, .19), 'indigo', .05, (0, -.33, 0))
        for j in range(3):
            rod((1.02, s*(.5+.07*j), 3.), (1.17, s*(.46+.07*j), 3.18), .045, 'gold', .03, 5)
    m.part = 'Body'
    rod((-.35, 0, .84), (-.38, 0, 2.02), .76, 'indigo', .34, 10)
    rod((-.38, 0, 1.89), (-.33, 0, 2.64), .34, 'white', .54, 8)
    rod((-.32, 0, 2.51), (-.31, 0, 2.68), .68, 'gold', .59, 8)
    rod((-.38, 0, 1.84), (-.38, 0, 1.98), .41, 'gold', .38, 10)
    box((-.34, 0, 2.96), (.75, .8, .71), 'indigo', .1, taper=.71)
    box((.04, 0, 2.99), (.12, .52, .43), 'graphite', .04)
    box((.11, 0, 3.04), (.06, .41, .075), 'amber', .02)
    rod((-.35, 0, 3.25), (-.76, 0, 3.59), .34, 'white', .035, 6)
    box((.11, 0, 2.39), (.15, .32, .35), 'lamp', .04, (pi/4, 0, 0))
    m.part = 'Hem'
    for j in range(5):
        a = (j-2)*.55
        rod((-.38-.31*cos(a), .31*sin(a), 1.94),
            (-.36-1.08*cos(a), .97*sin(a), .92), .11, 'white' if j%2 else 'indigo', .28, 5)
    m.part = 'Core'
    rod((.99, 0, 3.19), (.99, 0, 3.9), .03, 'signal', .68, 8)
    rod((.99, 0, 3.9), (.85, 0, 4.76), .68, 'orange', .025, 8)
    for j in range(6):
        a = tau*j/6
        x, y = cos(a)*.59, sin(a)*.59
        rod((.99+x, y, 3.77), (.9+y*.4+x, y-x*.4, 4.3+.24*(j%2)), .17, 'amber', .015, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Pyromancer'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', pyromancer)
    export_realm.reset()
    model = pyromancer()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Pyromancer', 'ARC_U08_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Pyromancer.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
