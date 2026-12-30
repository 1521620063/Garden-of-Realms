"""Tianqiong flight deck with two recessed hangars. Metres, +X forward."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Deck=(0, 0, 0), Top=(2.7, 0, 2.15), Bottom=(2.7, 0, .52),
              Door=(0, 2.07, 1.78), Engine=(-4.36, 1.42, 1.23),
              Beacon=(1.54, 2.03, 1.94), Light=(0, 1.8, 1.31))


def skycarrier():
    m = Model('FED_U15_Mesh')
    m.sockets = dict(GunTop=(4.43, 0, 2.42), GunBottom=(4.43, 0, .25), Hangar=(0, 2.07, 1.31))
    m.colliders = [((0, 0, 1.26), (9.85, 3.72, 1.71))]
    m.part = 'Deck'
    box, rod = m.box, m.rod
    box((0, 0, 1.14), (10.84, 2.82, 1.21), 'graphite', .43, taper=1.03)
    box((0, 0, 1.69), (10.82, 3.14, .54), 'ceramic', .26, taper=.95)
    box((-.06, 0, 1.98), (10.19, 2.51, .109), 'steel', .06, taper=.98)
    box((-.65, 0, 2.046), (7.8, 1.14, .065), 'graphite')
    box((5.17, 0, 1.37), (.86, 1.80, .92), 'ceramic', .19, taper=.85)
    box((5.587, 0, 1.47), (.081, 1.21, .22), 'lamp')
    for i in range(8):
        box((-4.19+i*.79, 0, 2.09), (.47, .087, .037), 'white', .01)
    for i in range(4):
        box((-3.75+i*.26, 0, 2.09), (.096, 1.03, .046), 'orange', .012)
    box((-.91, .89, 2.37), (2.07, .69, .73), 'ceramic', .11, taper=.76)
    box((-.72, .89, 2.79), (1.47, .76, .31), 'glass', .08, taper=1.08)
    box((-.72, .89, 2.99), (1.71, .79, .14), 'steel')
    rod((-1.06, .89, 3.01), (-1.06, .89, 3.62), .092, 'track', .06)
    box((-1.06, .89, 3.63), (.39, .47, .12), 'lamp')
    for s in (1, -1):
        m.part = 'Deck'
        y = s*1.42
        box((0, s*1.73, 1.31), (5.13, .87, 1.13), 'graphite', .13)
        box((0, s*1.8, 1.85), (5.18, .75, .23), 'ceramic', .07)
        box((0, s*1.83, .78), (4.88, .74, .17), 'orange')
        box((.28, s*1.18, 2.057), (8.26, .135, .067), 'lamp')
        for x in (-2.45, 2.45):
            box((x, 2.13*s, 1.29), (.27, .34, 1.29), 'steel', .09)
        for x in (3.24, 4.27):
            box((x, s*1.46, 1.39), (.82, .69, .68), 'steel', .11, taper=.89)
            box((x, s*1.74, 1.42), (.57, .18, .18), 'orange')
        for x in (-3.41, -3.12):
            box((x, s*.77, 2.072), (.13, .47, .069), 'white')
        box((-3.97, y, 1.23), (2.78, 1.43, 1.58), 'steel', .26)
        box((-3.96, y, 2.04), (2.44, 1.17, .22), 'ceramic', .105)
        for i in range(4):
            box((-4.76+i*.26, y, 2.16), (.135, .89, .066), 'track')
        m.part = 'Engine' if s > 0 else 'OtherEngine'
        rod((-4.36, y, 1.23), (-5.74, y, 1.23), .57, 'graphite', .712, 16)
        rod((-5.5, y, 1.23), (-5.66, y, 1.23), .735, 'orange', n=16)
        rod((-5.74, y, 1.23), (-5.81, y, 1.23), .55, 'glass', n=16)
        rod((-5.81, y, 1.23), (-6.05, y, 1.23), .405, 'lamp', .205, 12)
        m.part = 'Door' if s > 0 else 'OtherDoor'
        for i in range(5):
            x = (i-2)*.91
            box((x, 2.18*s, 1.33), (.87, .19, .883), 'ceramic', .063)
            box((x, 2.28*s, 1.34), (.74, .056, .28), 'steel', .019)
            box((x, 2.31*s, 1.34), (.45, .055, .083), 'orange', .016)
        for i in range(3):
            m.part = 'Beacon' if s == 1 and i == 0 else f'Marker{s}_{i}'
            box((1.54*(1-i), 2.03*s, 1.94), (.98, .276, .152), 'lamp')
    for sign, name in ((1, 'Top'), (-1, 'Bottom')):
        m.part = name
        z = PIVOTS[name][2]
        rod((2.7, 0, z-.132*sign), (2.7, 0, z+.18*sign), .63, 'graphite', .541, 12)
        z += sign*.27
        box((2.7, 0, z), (1.24, 1.09, .49), 'ceramic', .104)
        for dy in (-.235, .235):
            rod((3.16, dy, z), (4.42, dy, z), .126, 'steel', .086)
            rod((4.11, dy, z), (4.29, dy, z), .134, 'orange')
    m.part = 'Light'
    m.ball((0, 1.8, 1.31), (.172, .14, .13), 'lamp')
    box((-.184, 1.8, 1.31), (.25, .097, .087), 'white', .024)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SkyCarrier'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', skycarrier)
    model = skycarrier()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {k: v for k, v in model.sockets.items()
                   if name == {'GunTop': 'Top', 'GunBottom': 'Bottom', 'Hangar': 'Deck'}[k]}
        export_piece(model, name, [name], pivot, 'SkyCarrier', 'FED_U15_', sockets)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT / 'SkyCarrier.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
