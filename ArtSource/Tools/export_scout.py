"""Build FED_U02 in metres. Source and playable pieces share one geometry definition."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model


EYE = (-.61, .64, 2.07)
GUN = (.74, -.45, 1.26)
ANTENNA = (-1.12, -.52, 1.12)
AXLE = .92
TRACK = .86
RADIUS = .42


def scout():
    m = Model('FED_U02_Mesh')
    box, rod = m.box, m.rod
    m.sockets = {'Sensor': EYE, 'Gun': GUN}
    m.colliders = [((0, 0, .73), (2.83, 1.84, 1.39))]
    # Low tapered pod between two exposed equipment rails.
    box((0, 0, .52), (2.72, 1.22, .43), 'graphite', .11, taper=.94)
    box((.04, 0, .82), (2.82, 1.36, .37), 'ceramic', .14, taper=.89)
    box((.12, 0, 1.12), (1.32, 1.16, .54), 'glass', .15, taper=.68)
    box((.03, 0, 1.39), (.91, .75, .10), 'ceramic')
    box((.03, 0, 1.45), (.59, .33, .04), 'lamp')
    box((-1.02, 0, 1.02), (.60, 1.10, .16), 'steel')
    for i in range(5):
        box((-1.24 + i * .11, 0, 1.12), (.055, .86, .09), 'graphite')
    for s in (-1, 1):
        box((0, .68*s, .9), (2.67, .12, .16), 'steel')
        box((.93, s*.39, 1.02), (.58, .10, .10), 'track')
        box((1.39, s*.42, .78), (.12, .32, .15), 'lamp')
        box((-1.37, s*.4, .74), (.12, .24, .13), 'signal')
        box((0, s*.81, .53), (.74, .35, .21), 'steel')
        box((0, s*.96, .59), (.52, .13, .14), 'orange')
        for end in (-1, 1):
            box((end*AXLE, s*.82, .96), (.94, .52, .14), 'ceramic', .06)
            box((end*AXLE, s*1.06, .95), (.62, .075, .10), 'lamp')
    for x in (-AXLE, AXLE):
        rod((x, -.93, RADIUS), (x, .93, RADIUS), .13, 'steel')
    # Offset fork and rear antenna break the roof line in the overhead view.
    rod((-.73, .45, 1.02), EYE, .13, 'steel', .095, n=8)
    rod((-.61, .64, 1.72), EYE, .15, 'orange')
    m.part = 'Antenna'
    rod(ANTENNA, (-1.32, -.55, 1.98), .046, 'graphite', .023)
    m.ball((-1.32, -.55, 1.98), (.065,)*3, 'orange', detail=1)
    m.part = 'Sensor'
    box(EYE, (.59, .89, .5), 'graphite', .12)
    box((-.65, .64, 2.33), (.52, .93, .11), 'ceramic')
    for s in (-1, 1):
        box((-.58, .64+s*.46, 2.08), (.41, .09, .38), 'orange')
    rod((-.4, .64, 2.07), (-.23, .64, 2.07), .226, 'steel', n=16)
    rod((-.23, .64, 2.07), (-.17, .64, 2.07), .17, 'lamp', n=16)
    for s, name in [(-1, 'Left'), (1, 'Right')]:
        m.part = name
        box((-.14, .64+s*.115, 2.07), (.075, .225, .42), 'ceramic', .025)
        box((-.098, .64+s*.177, 2.07), (.024, .072, .32), 'glass', .01)
    m.part = 'Gun'
    box(GUN, (.51, .32, .29), 'steel', .065)
    rod((.94, -.45, 1.27), (1.46, -.45, 1.27), .078, 'graphite', n=8)
    box((1.47, -.45, 1.27), (.17, .20, .20), 'steel')
    for x in (-AXLE, AXLE):
        for side in (-1, 1):
            m.part = f'Wheel_{x}_{side}'
            def hub(d):
                return (x, (TRACK+d)*side, RADIUS)
            rod(hub(-.19), hub(.19), .389, 'graphite', n=20)
            rod(hub(.19), hub(.21), .275, 'steel', n=12)
            rod(hub(.21), hub(.235), .16, 'ceramic', n=6)
            box((x, (TRACK+.24)*side, .50), (.065, .03, .17), 'orange')
            for i in range(16):
                angle = tau*i/16
                box((x+.396*sin(angle), TRACK*side, RADIUS+.396*cos(angle)),
                    (.103, .41, .048), 'track', .012, (0, angle, 0))
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Scout'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', scout)
    export_realm.reset()
    model = scout()
    pivots = {'Body': (0, 0, 0), 'Sensor': EYE, 'Left': EYE, 'Right': EYE, 'Gun': GUN,
              'Wheel': (AXLE, TRACK, RADIUS), 'Antenna': ANTENNA}
    for name, pivot in pivots.items():
        part = f'Wheel_{AXLE}_1' if name == 'Wheel' else name
        export_piece(model, name, [part], pivot, 'Scout', 'FED_U02_')
    entry['Pivots'] = pivots
    (export_realm.OUT/'Scout.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
