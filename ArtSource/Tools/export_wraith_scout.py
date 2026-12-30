"""NGT_U02. Hooded ground spirit with a lancet lantern, metre space."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from math import cos, sin, tau
from export_soul_cart import NIGHT
from realm_geometry import Model, PALETTE, prism

PALETTE['veil'] = '8377A8'
PIVOTS = dict(Body=(0, 0, 1.2), Hood=(.04, 0, 1.89), Hem=(.32, 0, 1.2),
              Sleeve=(0, .44, 1.77), Lantern=(.65, .79, 1.27),
              Hand=(.69, -.63, 1.51), Bolt=(.69, -.63, 1.51))


def wraith_scout():
    m = Model('NGT_U02_Mesh')
    m.sockets = dict(Hand_R=PIVOTS['Hand'], Sensor=PIVOTS['Lantern'])
    m.colliders = [((0, 0, 1.23), (.95, 1.13, 2.46))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    rod((0, 0, .78), (0, 0, 1.81), .444, 'basalt', .38, 10)
    rod((0, 0, 1.14), (0, 0, 1.26), .461, 'ironrust', .438, 10)
    ball((0, 0, 1.76), (.463, .706, .296), 'dusk')
    for s in (-1, 1):
        box((-.08, s*.527, 1.875), (.821, .408, .231), 'horn', .088, (-s*.41, -.14, 0), .79)
        rod((-.488, .707*s, 1.895), (.36, .452*s, 1.76), .131, 'basalt', .042, 6)
        rod((.381, .377*s, 1.783), (.432, 0, 1.457), .047, 'horn', .031, 6)
        box((-.083, s*.574, 2.005), (.491, .218, .087), 'lamp', .031, (-s*.36, -.14, 0))
    m.part = 'Hood'
    ball((-.065, 0, 2.211), (.513, .477, .51), 'basalt')
    rod((-.087, 0, 2.483), (-.52, 0, 2.86), .348, 'dusk', .045, 8)
    ball((.32, 0, 2.211), (.19, .344, .349), 'graphite')
    for s in (-1, 1):
        rod((.324, s*.338, 2.014), (.381, s*.312, 2.386), .05, 'horn', .056, 7)
        rod((.381, s*.312, 2.386), (.42, 0, 2.64), .056, 'horn', .032, 7)
        ball((.494, s*.115, 2.26), (.041, .074, .035), 'coldwick', detail=1)
    for i in range(6):
        a = i*tau/6
        m.part = 'Hem' if not i else f'Hem{i}'
        vertices = []
        for z, r, width in ((.03, .675, .048), (.362, .588, .306), (1.2, .32, .208)):
            for x, y in ((r-.045, -width), (r+.045, -width), (r+.045, width), (r-.045, width)):
                vertices.append((x*cos(a)-y*sin(a), x*sin(a)+y*cos(a), z))
        m.add(vertices, prism(4, 3), 'veil')
    for s in (1, -1):
        m.part = 'Sleeve' if s == 1 else 'OtherSleeve'
        rod((0, s*.44, 1.77), (.65, s*.79, 1.74), .149, 'basalt', .212, 8)
        rod((.52, s*.72, 1.746), (.59, s*.758, 1.74), .218, 'ironrust', .222, 8)
    m.part = 'Lantern'
    x, y = .65, .79
    rod((x, y, .932), (x, y, 1.003), .174, 'ironrust', .245, 6)
    rod((x, y, 1.004), (x, y, 1.461), .19, 'coldwick', .151, 6)
    for j in range(6):
        a = j*tau/6
        rod((x+.219*cos(a), y+.219*sin(a), .98),
            (x+.19*cos(a), y+.19*sin(a), 1.468), .026, 'basalt', n=5)
    rod((x, y, 1.46), (x, y, 1.65), .267, 'horn', .061, 6)
    rod((x, y, 1.65), (x, y, 1.775), .046, 'ironrust')
    m.part = 'Hand'
    ball((.69, -.63, 1.51), (.164, .152, .129), 'horn')
    for j in (-1, 0, 1):
        rod((.754, -.63+.072*j, 1.48), (.907, -.63+.083*j, 1.55), .043, 'horn', .023, 6)
    m.part = 'Bolt'
    ball((.844, -.63, 1.608), (.136, .126, .136), 'coldwick')
    rod((.84, -.63, 1.608), (.559, -.63, 1.608), .113, 'coldwick', .005, 7)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'WraithScout'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', wraith_scout)
    export_realm.reset()
    model = wraith_scout()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'WraithScout', 'NGT_U02_')
    entry.update(Pivots=PIVOTS, Palette={**NIGHT, "veil": PALETTE["veil"]})
    (export_realm.OUT/'WraithScout.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
