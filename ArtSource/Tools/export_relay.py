"""FED_B12 orbital relay in metres. Six copies of one hinged reflector."""
import json
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Mast=(0, 0, 2.12), Head=(0, 0, 7.60),
              Calibration=(0, 0, 2.12), Petal=(.83, 0, 7.60))


def relay():
    m = Model('FED_B12_Mesh')
    m.sockets = dict(Emitter=(0, 0, 9.90))
    m.colliders = [((0, 0, 1.04), (8.88, 8.88, 2.08)), ((0, 0, 4.8), (2.2, 2.2, 5.5))]
    box, rod = m.box, m.rod

    def shaft(lo, hi, radius, mat, end=None):
        rod((0, 0, lo), (0, 0, hi), radius, mat, end=end, n=16)

    def polar(a, radius, z):
        return radius*math.cos(a), radius*math.sin(a), z

    m.part = 'Base'
    box((0, 0, .20), (9.64, 9.64, .40), 'graphite', .55)
    box((0, 0, .50), (9.31, 9.31, .36), 'track', .36, taper=.94)
    box((0, 0, 1.0), (8.63, 8.63, .81), 'steel', .26, taper=.86)
    shaft(1.37, 1.79, 3.54, 'ceramic', 3.13)
    shaft(1.77, 2.14, 2.49, 'graphite', 2.22)
    for i in range(4):
        a = i * math.pi/2
        rot = (0, 0, a)
        box(polar(a, 3.88, 1.13), (1.45, 4.20, 1.09), 'ceramic', .23, rot, taper=.83)
        box(polar(a, 4.52, 1.10), (.21, 3.26, .77), 'graphite', .09, rot)
        for j in range(3):
            x, y, z = polar(a, 4.65, .91 + .2*j)
            box((x,y,z), (.12, 2.99, .079), 'track', .021, rot)
        box(polar(a, 3.83, 1.69), (.65, 2.16, .10), 'glass', .04, rot)
        box(polar(a, 3.83, 1.77), (.18, 1.91, .064), 'lamp', .02, rot)
        a += math.pi/4
        box(polar(a, 5.06, .87), (1.98, 1.60, 1.30), 'graphite', .18, (0,0,a), taper=.89)
        box(polar(a, 5.05, 1.54), (1.64, 1.41, .36), 'ceramic', .11, (0,0,a))
        box(polar(a, 5.61, 1.74), (.14, 1.08, .06), 'orange', .02, (0,0,a))
    m.part = 'Mast'
    for lo, hi, r, mat, end in ((2.12,2.78,1.90,'steel',1.47), (2.76,3.15,1.49,'graphite',1.36),
                                (3.12,5.96,1.20,'steel',1.14), (5.87,6.21,1.27,'graphite',1.27),
                                (6.20,6.97,.98,'track',.98), (6.93,7.60,.99,'steel',1.34)):
        shaft(lo, hi, r, mat, end)
    for i in range(8):
        a = i*math.pi/4
        m.part = 'Mast'
        box(polar(a, 1.22, 4.43), (.26,.46,2.98), 'ceramic', .07, (0,0,a))
        rod(polar(a, 2.08, 2.19), polar(a, 1.22, 3.77), .18, 'track', n=8)
        box(polar(a, 1.04, 6.53), (.17,.37,.62), 'orange', .04, (0,0,a))
        m.part = 'Calibration'
        box(polar(a, 1.38, 4.62), (.10,.17,2.08), 'lamp', .03, (0,0,a))
    m.part = 'Head'
    shaft(7.31,7.68,1.31,'graphite')
    shaft(7.66,7.95,.82,'track',.64)
    shaft(7.95,8.19,.57,'orange',.39)
    shaft(8.17,9.53,.26,'steel',.115)
    shaft(9.51,9.90,.14,'amber',.06)
    # Each panel is a curved sandwich with a separate leading edge and a visible dark joint.
    for i in range(6):
        a = i * math.tau/6
        m.part = 'Petal' if i == 0 else f'Petal{i}'
        rod(polar(a,.84,7.60),polar(a,3.93,8.37),.17,'track',n=8)
        box(polar(a,1.12,7.65), (.69,.65,.55), 'steel', .09, (0,0,a))
        def tile(r0, r1, w, dz, thick, material):
            points = []
            for h in (dz, dz+thick):
                for r, t in ((r0,-w), (r1,-w), (r1,w), (r0,w)):
                    points.append(polar(a+t,r,7.65 + .081*(r-.83)**2 + h))
            faces = [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
            # At maximum pitch the rim is closest to the neighbouring panel.
            angle = math.radians(36)
            for px, py, z in points:
                x = px*math.cos(a) + py*math.sin(a)
                y = py*math.cos(a) - px*math.sin(a)
                radius = .83 + (x-.83)*math.cos(angle) - (z-7.60)*math.sin(angle)
                assert radius*math.tan(math.pi/6) - abs(y) > .06, (r0, x, y, z)
            m.add(points,faces,material)
        for r in (1.14,2.02,2.90,3.78):
            tile(r, r+.88, .32, -.27, .29, 'graphite')
            tile(r+.015, r+.862, .29, .02, .115, 'ceramic')
        tile(4.50,4.68,.32,.10,.12,'white')
        tile(4.65,4.72,.25,-.16,.10,'lamp')
        for s in (-1,1):
            for r in (1.18,2.04,2.90,3.76):
                def edge(t):
                    return polar(a+s*.306,t,7.75+.081*(t-.83)**2)
                rod(edge(r),edge(r+.86),.056,'track',n=6)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Relay'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', relay)
    model = relay()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Relay', 'FED_B12_', model.sockets if name == 'Head' else None)
    entry.update(Pivots=PIVOTS, PanelCount=6)
    (export_realm.OUT/'Relay.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
