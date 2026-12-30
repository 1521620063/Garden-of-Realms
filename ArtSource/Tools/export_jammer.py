"""FED_U13 six-wheel interference vehicle. Metres, +X forward."""
from math import cos, sin, tau
from pathlib import Path
import sys
import json

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 0), Wheel=(1.46, 1.03, .51), Gun=(1.17, -.92, 1.43),
              Dish=(-.61, 0, 2.62), Antenna=(1.08, .81, 1.47), Contact=(.21, 0, 2.76))


def jammer():
    m = Model('FED_U13_Mesh')
    m.sockets = dict(Muzzle=(2.38, -.92, 1.43), Emitter=(-.61, 0, 3.16))
    m.colliders = [((0, 0, .87), (3.95, 2.42, 1.56))]
    box, rod = m.box, m.rod
    box((0, 0, .62), (3.97, 1.74, .64), 'graphite', .13)
    box((0, 0, 1.03), (4.11, 1.90, .48), 'steel', .12, taper=.88)
    box((1.25, 0, 1.34), (1.46, 1.71, .58), 'ceramic', .13, taper=.78)
    box((1.68, 0, 1.56), (.67, 1.28, .34), 'glass', .095, (0, .26, 0), .83)
    box((1.08, 0, 1.64), (.53, 1.30, .06), 'lamp')
    box((2.01, 0, .74), (.21, 1.81, .21), 'graphite')
    for side in (-1, 1):
        box((-.87, side*.75, 1.29), (2.21, .47, .38), 'ceramic', .07, taper=.84)
        box((0, side*1.02, 1.073), (3.74, .24, .096), 'orange')
        box((2.014, side*.57, 1.04), (.12, .37, .18), 'lamp')
        box((-1.99, side*.62, .91), (.11, .27, .12), 'signal')
        for i in range(6):
            box((-1.78 + .165*i, side*.75, 1.485), (.084, .32, .046), 'steel')
        for x in (-1.46, 0, 1.46):
            m.part = 'Wheel' if x > 0 and side > 0 else f'Tyre{x}_{side}'
            y = side*1.03
            rod((x, y-side*.23, .51), (x, y+side*.23, .51), .48, 'graphite', n=20)
            rod((x, y+side*.23, .51), (x, y+side*.27, .51), .324, 'track', n=12)
            rod((x, y+side*.27, .51), (x, y+side*.30, .51), .18, 'ceramic', n=8)
            for i in range(16):
                a = tau*i/16
                box((x+.482*sin(a), y, .51+.482*cos(a)), (.135, .48, .056), 'steel', .01, (0, a, 0))
            box((x, side*1.34, .63), (.075, .035, .22), 'orange', .01)
            m.part = 'Body'
    rod((-.61, 0, 1.19), (-.61, 0, 1.61), .65, 'graphite', .46, 12)
    rod((-.61, 0, 1.61), (-.61, 0, 2.62), .32, 'steel', .19, 10)
    for z in (1.67, 2.29):
        rod((-.61, 0, z), (-.61, 0, z+.09), .335, 'orange')
    m.part = 'Gun'
    box((1.07, -.92, 1.43), (.84, .49, .42), 'graphite', .09)
    rod((1.26, -.92, 1.43), (2.29, -.92, 1.43), .167, 'steel', .14, 12)
    for x in (1.49, 1.68, 1.87):
        rod((x, -.92, 1.43), (x+.09, -.92, 1.43), .184, 'ceramic')
    rod((2.16, -.92, 1.43), (2.36, -.92, 1.43), .167, 'orange')
    rod((2.36, -.92, 1.43), m.sockets['Muzzle'], .10, 'glass')
    m.part = 'Antenna'
    rod((1.08, .81, 1.38), (1.08, .81, 2.51), .082, 'graphite', .044)
    box((1.08, .81, 2.49), (.17, .172, .46), 'orange')
    box((1.08, .81, 2.72), (.13, .14, .12), 'lamp')
    m.part = 'Dish'
    rod((-.61, 0, 2.49), (-.61, 0, 2.68), .69, 'graphite', 1.09, 32)
    rod((-.61, 0, 2.68), (-.61, 0, 2.717), 1.09, 'glass', n=32)
    m.arc((-.61, 0, 2.71), 1.08, .057, 'ceramic', segments=32)
    m.arc((-.61, 0, 2.73), .49, .041, 'orange', segments=24)
    rod((-.61, 0, 2.71), (-.61, 0, 3.06), .204, 'steel', .094)
    rod((-.61, 0, 3.06), m.sockets['Emitter'], .15, 'lamp')
    for i in range(3):
        a = i*tau/3
        m.arc((-.61, 0, 2.75), .96, .042, 'lamp', a-.42, .84, 6)
        m.part = 'Contact' if i == 0 else f'Blade{i}'
        box((-.61+.82*cos(a), .82*sin(a), 2.76), (.46, .193, .093), 'ceramic', .032, (0, 0, a))
        box((-.61+.68*cos(a), .68*sin(a), 2.816), (.104, .18, .035), 'orange', .01, (0, 0, a))
        m.part = 'Dish'
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Jammer'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', jammer)
    model = jammer()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {key: value for key, value in model.sockets.items()
                   if name == {'Muzzle': 'Gun', 'Emitter': 'Dish'}[key]}
        export_piece(model, name, [name], pivot, 'Jammer', 'FED_U13_', sockets)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT / 'Jammer.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
