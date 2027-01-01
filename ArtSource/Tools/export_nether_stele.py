"""NGT_B10. Boundary stones, hanging name bands and a swivelling search glass."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NetherStele'
SENSOR = (0, 0, 5.75)
PIVOTS = dict(Base=(0, 0, 0), Stone=(0, 0, .23), WingL=(0, 1.97, .23), WingR=(0, -1.97, .23),
              Head=(0, 0, 4.57), Mirror=SENSOR, Light=SENSOR,
              RibbonL=(-.76, 1.13, 3.94), RibbonR=(-.76, -1.13, 3.94),
              BorderL=(0, 0, .27), BorderR=(0, 0, .27))


def ground(m):
    m.part = 'Base'
    box = m.box
    box((0, 0, .084), (5.86, 5.86, .168), 'graphite', .073)
    box((0, 0, .191), (5.732, 5.732, .078), 'basalt', .029)
    for t in (-1, 1):
        box((t*2.737, 0, .253), (.151, 2.367, .082), 'lamp', .026)
        for s in (-1, 1):
            box((t*2.671, s*2.666, .262), (.313, .311, .139), 'dusk', .035, (0, 0, tau/8))
            box((t*2.676, s*2.668, .344), (.174, .174, .063), 'lamp', .018, (0, 0, tau/8))
    # Raised marks sit just above the paving. They spread from the centre of the tile.
    for s, name in ((1, 'BorderL'), (-1, 'BorderR')):
        m.part = name
        for t in (-1, 1):
            path = [(t*1.114, s*.276, .274), (t*1.379, s*.739, .274),
                    (t*1.379, s*1.359, .274), (t*2.194, s*1.977, .274),
                    (t*2.194, s*2.442, .274), (t*1.911, s*2.738, .274),
                    (t*.158, s*2.738, .274)]
            for a, b in zip(path, path[1:]):
                m.rod(a, b, .064, 'coldwick', n=6)
            for k in (1, 3, 5):
                box(path[k], (.217, .217, .107), 'stone', .026, (0, 0, tau/8))
            for i in range(3):
                u = t*(1.085+.27*i)
                m.rod((u, s*1.892, .272), (u+t*.219, s*2.243, .272), .064, 'coldwick', n=6)
            m.rod((t*.159, s*2.731, .271), (0, s*2.507, .271), .07, 'coldwick', n=6)


def marker(m):
    box, rod = m.box, m.rod
    m.part = 'Stone'
    box((0, 0, .359), (1.973, 2.248, .276), 'graphite', .067)
    box((0, 0, .546), (1.745, 2.097, .168), 'dusk', .041)
    box((0, 0, .854), (1.581, 1.937, .489), 'basalt', .075, taper=.846)
    box((0, 0, 1.129), (1.354, 1.764, .158), 'ironrust', .037)
    box((0, 0, 2.862), (1.062, 1.708, 3.391), 'basalt', .077, taper=.769)
    for t in (-1, 1):
        # Recessed face and repeated raised tally strokes on the central marker.
        box((t*.483, 0, 2.749), (.124, 1.063, 2.807), 'graphite', .039, (0, -.033*t, 0))
        for i in range(7):
            z = 1.689+i*.247
            u = t*(.584-.033*(z-1.69))
            w = (.396, .714, .53, .383, .721, .642, .412)[i]
            box((u, .352-w*.5, z), (.062, w, .071), 'dusk' if i % 3 else 'horn', .013, (0, -.033*t, 0))
        for s in (-1, 1):
            knee = (t*.514, s*.447, 3.567)
            rod((t*.713, s*.548, 1.124), knee, .096, 'horn', .054, 6)
            rod(knee, (t*.464, 0, 4.061), .063, 'stone', .042, 6)
            box((t*.59, s*.677, 1.717), (.276, .29, 1.231), 'graphite', .043, (0, -.09*t, 0), .775)
            rod((t*.501, s*.669, 2.221), (t*.493, s*.646, 2.861), .137, 'dusk', .029, 5)
        rod((t*.452, 0, 3.698), (t*.591, 0, 3.698), .153, 'ironrust', .104, 4)
    box((0, 0, 4.296), (1.343, 1.684, .218), 'dusk', .047)
    box((0, 0, 4.479), (1.185, 1.512, .195), 'graphite', .041)
    for s in (-1, 1):
        rod((-.389, s*.532, 4.277), (-.76, s*.905, 3.94), .097, 'graphite', .083, 8)
        rod((-.76, s*.821, 3.94), (-.76, s*1.493, 3.94), .076, 'ironrust', n=8)
        m.ball((-.76, s*1.49, 3.94), (.106, .113, .106), 'stone', detail=1)


def satellite(m, s, side):
    m.part = 'Wing'+side
    box, rod = m.box, m.rod
    y = s*1.97
    box((0, y, .357), (1.513, 1.097, .269), 'graphite', .063)
    box((0, y, .578), (1.294, .916, .226), 'dusk', .044, taper=.845)
    box((0, y, 1.539), (1.014, .837, 1.826), 'basalt', .069, taper=.757)
    box((0, y, 2.361), (.941, .808, .161), 'ironrust', .039)
    box((0, y, 2.627), (.947, .825, .418), 'graphite', .057, (s*.253, 0, 0), .806)
    box((0, y, 2.859), (.811, .691, .153), 'stone', .035, (s*.253, 0, 0))
    for t in (-1, 1):
        box((t*.466, y, 1.526), (.116, .421, 1.475), 'graphite', .029, (0, -.064*t, 0))
        for i in range(4):
            box((t*(.559-.019*i), y, 1.136+.252*i), (.066, .271-.059*(i % 2), .079),
                'horn', .017, (0, -.064*t, 0))
        rod((t*.516, y+s*.313, .605), (t*.368, y+s*.274, 2.339), .102, 'dusk', .064, 6)
        rod((t*.471, y-s*.271, .683), (t*.381, y-s*.237, 2.343), .068, 'horn', .028, 6)


def bands(m, side):
    m.part = 'Ribbon'+side
    x, y, z = PIVOTS[m.part]
    rod = m.rod
    # Solid folded cloth with deep forked ends and inset bars on the reading face.
    rod((x, y-.219, z), (x, y+.219, z), .089, 'graphite', n=8)

    def strip(h, t=0):
        return x-.053-.115*sin(h*tau/2.791)-.179*h, y+t*.106, z-h

    for t in (-1, 1):
        sections = [strip(i*.302, t) for i in range(8)]
        verts = [(u+a, v+b, w) for u, v, w in sections
                 for a, b in ((.026, -.109), (.026, .109), (-.026, .109), (-.026, -.109))]
        # The lower corners extend past the centre slit.
        for i in range(4):
            if (verts[-4+i][1]-y)*t > .1:
                u, v, w = verts[-4+i]
                verts[-4+i] = (u-.061, v, w-.21)
        m.add(verts, [tuple(reversed(f)) for f in prism(4, 8)], 'ironrust')
        for p, q in zip(sections, sections[1:]):
            rod((p[0], p[1]+t*.091, p[2]), (q[0], q[1]+t*.091, q[2]), .024, 'horn', n=5)
    for i in range(6):
        h = .31+i*.299
        u, _, w = strip(h)
        m.box((u-.034, y, w), (.046, .249-.07*(i % 2), .061), 'coldwick', .012)


def watch(m):
    box, rod = m.box, m.rod
    m.part = 'Head'
    box((0, 0, 4.676), (1.026, 1.372, .228), 'ironrust', .043)
    box((0, 0, 4.864), (1.309, 1.616, .186), 'graphite', .043)
    rod((0, 0, 4.909), (0, 0, 5.043), .566, 'dusk', .46, 8)
    rod((0, 0, 5.015), (0, 0, 5.126), .203, 'ironrust', .137, 8)
    m.part = 'Mirror'
    rod((0, 0, 5.058), (0, 0, 5.406), .187, 'graphite', .129, 8)
    # The mirror has its own moving bezel. Its light can be removed on destruction.
    rod((-.321, 0, 5.75), (.088, 0, 5.75), .327, 'basalt', .619, 12)
    rod((.024, 0, 5.75), (.141, 0, 5.75), .612, 'ironrust', .639, 12)
    rod((.128, 0, 5.75), (.175, 0, 5.75), .57, 'graphite', .558, 12)
    for i in range(12):
        a = i*tau/12
        v, w = cos(a), sin(a)
        rod((-.302, .304*v, 5.75+.304*w), (.129, .586*v, 5.75+.586*w),
            .047, 'dusk', .056, 6)
        if not i % 3:
            rod((.122, .541*v, 5.75+.541*w), (.219, .661*v, 5.75+.661*w),
                .088, 'stone', .039, 4)
    # A raised rear sight keeps the current direction legible in the overhead view.
    box((-.498, 0, 5.764), (.518, .309, .292), 'graphite', .059)
    rod((-.429, 0, 5.811), (-.946, 0, 5.989), .182, 'horn', .019, 5)
    m.part = 'Light'
    m.ball((.183, 0, 5.75), (.246, .484, .484), 'coldwick')
    m.ball((.389, 0, 5.75), (.062, .089, .216), 'graphite')


def nether_stele():
    m = Model('NGT_B10_Mesh')
    m.sockets = dict(PIVOTS, Sensor=SENSOR)
    m.colliders = [((0, 0, .215), (5.73, 5.73, .43)), ((0, 0, 2.505), (1.274, 1.663, 4.15))]
    ground(m)
    marker(m)
    for s, side in ((1, 'L'), (-1, 'R')):
        satellite(m, s, side)
        bands(m, side)
    watch(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', nether_stele)
    model = nether_stele()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B10_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'NetherStele.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
