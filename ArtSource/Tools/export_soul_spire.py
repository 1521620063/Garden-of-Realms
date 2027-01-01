"""NGT_B09. Tall cut crystal on a two-axis mount. Metres, +X sight and +Z bore."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'SoulSpire'
MUZZLE = dict(Muzzle=(0, 0, 8.60))
PIVOTS = dict(Base=(0, 0, 0), Tower=(0, 0, .21), Crown=(0, 0, 5.23),
              Prism=(0, 0, 6.), Tip=(0, 0, 7.44), FinL=(0, 1.13, 5.28),
              FinR=(0, -1.13, 5.28), Flare=MUZZLE['Muzzle'], Ray=MUZZLE['Muzzle'])


def foot(m):
    box, rod = m.box, m.rod
    m.part = 'Base'
    # Four broad stairways alternate with the seat-coloured corner stones.
    rod((0, 0, 0), (0, 0, .156), 1.93, 'graphite', 1.919, 8)
    rod((0, 0, .15), (0, 0, .21), 1.861, 'dusk', 1.83, 8)
    for i in range(8):
        a = tau*(i+.5)/8
        u, v = cos(a), sin(a)
        box((1.587*u, 1.587*v, .232), (.319, 1.207, .139), 'basalt', .038, (0, 0, a))
        box((1.589*u, 1.589*v, .304), (.206, 1.087, .062), 'lamp', .019, (0, 0, a))


def shaft(m):
    box, rod = m.box, m.rod
    m.part = 'Tower'
    rod((0, 0, .206), (0, 0, .756), 1.395, 'basalt', 1.103, 8)
    rod((0, 0, .717), (0, 0, .913), 1.131, 'ironrust', .994, 8)
    rod((0, 0, .857), (0, 0, 4.347), .932, 'graphite', .502, 8)
    for i in range(4):
        a = tau*i/4

        def pos(r, w, z):
            return (cos(a)*r-sin(a)*w, sin(a)*r+cos(a)*w, z)

        for j in range(3):
            box(pos(1.596-.177*j, 0, .273+.128*j), (.364, .762-.114*j, .133+.239*j),
                'dusk' if j != 1 else 'basalt', .037, (0, 0, a))
        # The narrow blue slit sits inside a raised bone lancet.
        rod(pos(.951, 0, .89), pos(.68, 0, 3.241), .147, 'coldwick', .084, 6)
        for s in (-1, 1):
            points = (pos(1.188, .332*s, .478), pos(1.052, .261*s, 1.196),
                      pos(.696, .173*s, 3.229), pos(.561, 0, 4.181))
            for j, (p, q) in enumerate(zip(points, points[1:])):
                rod(p, q, (.194, .118, .081)[j], 'basalt' if j == 0 else 'horn',
                    (.127, .076, .038)[j], 7)
            rod(pos(1.054, .262*s, 1.183), pos(1.022, .251*s, 1.392),
                .141, 'ironrust', .134, 8)
        # Inverted spurs frame the base of the turntable.
        rod(pos(.616, 0, 4.315), pos(.927, 0, 4.649), .218, 'basalt', .157, 6)
        rod(pos(.927, 0, 4.61), pos(.801, 0, 4.977), .128, 'stone', .076, 6)
        d = a+tau/8
        x, y = cos(d), sin(d)
        rod((1.26*x, 1.26*y, .207), (.778*x, .778*y, 2.512), .31, 'basalt', .14, 7)
        rod((1.438*x, 1.438*y, .461), (1.004*x, 1.004*y, 2.19), .131, 'dusk', .082, 6)
        rod((1.018*x, 1.018*y, 2.108), (.866*x, .866*y, 2.862), .104, 'stone', .012, 6)
    for bottom, top, r, w, mat in ((3.984, 4.16, .646, .707, 'ironrust'),
                                    (4.138, 4.297, .722, .674, 'dusk'),
                                    (4.29, 4.588, .629, .513, 'basalt'),
                                    (4.552, 4.709, .583, .618, 'coldwick'),
                                    (4.681, 5.014, .672, 1.01, 'graphite'),
                                    (4.987, 5.122, .985, .96, 'dusk'),
                                    (5.099, 5.23, .892, .871, 'ironrust')):
        rod((0, 0, bottom), (0, 0, top), r, mat, w, 8)


def turntable(m):
    m.part = 'Crown'
    box, rod = m.box, m.rod
    rod((0, 0, 5.228), (0, 0, 5.432), .962, 'graphite', .883, 12)
    rod((0, 0, 5.427), (0, 0, 5.505), .836, 'dusk', .784, 12)
    for s in (-1, 1):
        # The gimbal turns independently of the two foldable pinnacles.
        box((0, .662*s, 5.682), (.557, .264, .691), 'basalt', .053, taper=.892)
        rod((0, .275*s, 6.), (0, .812*s, 6.), .135, 'ironrust', n=8)
        rod((0, .54*s, 6.), (0, .748*s, 6.), .238, 'graphite', n=8)
        rod((0, .744*s, 6.), (0, .819*s, 6.), .189, 'stone', .149, 8)
        box((0, .931*s, 5.277), (.736, .421, .176), 'graphite', .042)
        rod((-.471, 1.13*s, 5.28), (.471, 1.13*s, 5.28), .124, 'ironrust', n=8)
        rod((.482, s*.408, 5.432), (1.193, 0, 5.391), .096, 'horn', .052, 7)
        box((-.847, s*.232, 5.396), (.563, .161, .159), 'dusk', .032)
    rod((.897, 0, 5.397), (1.47, 0, 5.485), .148, 'coldwick', .021, 5)


def pinnacles(m):
    rod = m.rod
    for s, name in ((1, 'FinL'), (-1, 'FinR')):
        m.part = name
        x, y, z = PIVOTS[name]
        # Sweep the tips fore and aft so the two can cross when folding inward.
        root = (x, y, z)
        bend = (s*.196, s*1.287, 5.856)
        edge = (s*.284, s*1.235, 6.502)
        tip = (s*.285, s*1.021, 7.164)
        rod((-.239, y, z), (.239, y, z), .15, 'basalt', n=8)
        rod(root, bend, .153, 'graphite', .201, 6)
        rod(bend, edge, .237, 'basalt', .152, 6)
        rod(edge, tip, .166, 'stone', .012, 6)
        rod((s*.221, s*1.263, 6.149), (s*.242, s*1.25, 6.289), .219, 'ironrust', .197, 6)
        rod((s*.185, s*1.419, 5.729), (s*.261, s*1.397, 6.376), .091, 'dusk', .058, 6)
        rod((s*.261, s*1.397, 6.354), (s*.287, s*1.371, 6.761), .064, 'horn', .009, 6)


def crystal(m):
    rod = m.rod
    m.part = 'Prism'
    m.ball((0, 0, 6.), (.383, .385, .381), 'graphite')
    rod((0, 0, 6.124), (0, 0, 6.324), .351, 'ironrust', .433, 8)
    rod((0, 0, 6.302), (0, 0, 6.406), .433, 'basalt', .412, 8)
    # A stepped fracture plane follows the same vertices on the two fragments.
    seam = (7.463, 7.32, 7.547, 7.421, 7.367, 7.56)
    for name, sections in (
            ('Prism', ((.28, 6.374), (.384, 6.921), (.336, seam))),
            ('Tip', ((.336, seam), (.209, 7.864), (.013, 8.60)))):
        m.part = name
        points = [(r*cos(j*tau/6), r*sin(j*tau/6), h[j] if isinstance(h, tuple) else h)
                  for r, h in sections for j in range(6)]
        faces = prism(6, len(sections))
        # Triangulate the cap explicitly because its perimeter is not planar.
        cap = faces.pop(1 if name == 'Prism' else 0)
        points.append((0, 0, 7.44))
        faces += [(i, j, 18) for i, j in zip(cap, cap[1:]+cap[:1])]
        m.add(points, faces, 'coldwick')
    m.part = 'Prism'
    for j in range(3):
        a = j*tau/3
        rod((.321*cos(a), .321*sin(a), 6.326), (.435*cos(a), .435*sin(a), 6.791),
            .091, 'stone', .047, 6)
        rod((.435*cos(a), .435*sin(a), 6.761), (.39*cos(a), .39*sin(a), 7.06),
            .058, 'horn', .009, 6)
    m.part = 'Flare'
    m.ball((0, 0, 8.60), (.249, .249, .313), 'coldwick')
    for j in range(6):
        a = j*tau/6
        r = .563 if j % 3 else .791
        rod((0, 0, 8.6), (r*cos(a), r*sin(a), 8.51), .126, 'coldwick', .005, 5)
    m.part = 'Ray'
    rod((0, 0, 8.6), (0, 0, 9.6), .079, 'coldwick', .049, 8)


def soul_spire():
    m = Model('NGT_B09_Mesh')
    m.sockets = dict(PIVOTS, **MUZZLE)
    m.colliders = [((0, 0, .62), (3.32, 3.32, 1.24)), ((0, 0, 3.07), (1.49, 1.49, 3.66))]
    foot(m)
    shaft(m)
    turntable(m)
    pinnacles(m)
    crystal(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', soul_spire)
    model = soul_spire()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {'Base': model.sockets, 'Prism': MUZZLE}.get(name)
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B09_', sockets)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'SoulSpire.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
