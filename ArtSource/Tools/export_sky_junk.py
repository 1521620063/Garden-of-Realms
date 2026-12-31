"""TAI_U11, a jade-keel flying junk. Pivots in metres, Blender -Y becomes UE +Y."""
import json
from math import cos, pi, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, prism

PIVOTS = dict(Hull=(0, 0, .92), Sail=(-.72, 0, 1.6), Top=(-.72, 0, 3.49),
              Pennant=(-.72, 0, 5.64), Rudder=(-3.44, 0, 1.07),
              Bow=(2.14, 0, 2.15), Lid=(3.19, 0, 2.35), Side=(.16, -.99, 1.31))


def hull(m):
    m.part = 'Hull'
    # Stations follow the sheer of the raised bow and stern.
    stations = [(-3.55, .48, .41), (-3.13, .89, .26), (-1.82, 1.12, .07),
                (.2, 1.15, 0), (1.96, .94, .04), (3.04, .62, .13),
                (3.74, .29, .31), (4.32, .032, .66)]
    for bottom, top, a, b, mat in [(0, .19, .12, .32, 'mint'), (.19, .71, .32, .86, 'glass'),
                                   (.71, .795, .86, .913, 'gold'), (.795, 1.06, .913, 1., 'graphite'),
                                   (1.06, 1.15, 1., .99, 'wood')]:
        verts = [(x, w*y, z+h) for x, w, z in stations
                 for y, h in [(-a, bottom), (a, bottom), (b, top), (-b, top)]]
        m.add(verts, prism(4, len(stations)), mat)
    for s in (-1, 1):
        for (x, w, z), (u, v, h) in zip(stations, stations[1:]):
            m.rod((x, s*w, z+1.16), (u, s*v, h+1.16), .064, 'bark', n=7)
            m.rod((x, s*w*.82, z+.61), (u, s*v*.82, h+.61), .053, 'mint', n=6)
        for x, w, z in stations[1:-1]:
            m.rod((x, s*w*.33, z+.19), (x, s*w*1.014, z+1.19), .061, 'bark', .076, 6)
        for i in range(3):
            m.box((-1.63+i*.4, s*1.108, .963), (.284, .105, .186), 'lamp', .019)
        m.rod((3.28, s*.57, 1.37), (4.39, 0, 1.89), .082, 'mint', .027, 7)
        m.rod((-.72, 0, 4.63), (-2.83, s*.85, 1.5), .021, 'gold', n=5)
        m.rod((-.72, 0, 4.63), (1.52, s*.89, 1.24), .021, 'gold', n=5)
        m.box((-2.68, s*.79, 1.66), (1.61, .127, .337), 'glass', .042, (0, .11, 0))
        m.box((-2.68, s*.79, 1.85), (1.7, .185, .076), 'mint', .02, (0, .11, 0))
    m.box((-2.58, 0, 1.49), (1.72, 1.49, .42), 'bark', .067, taper=.9)
    m.box((-2.54, 0, 1.714), (1.82, 1.54, .09), 'wood', .026)
    for x in (-3.1, -2.37):
        m.box((x, 0, 1.79), (.111, 1.45, .099), 'gold', .018)
    m.rod((-.72, 0, 1.17), (-.72, 0, 5.82), .116, 'bark', .059, 10)
    for z in (1.36, 1.55, 3.49, 5.49, 5.76):
        m.rod((-.72, 0, z-.058), (-.72, 0, z+.058), .145, 'gold', n=10)
    m.ball((-.72, 0, 5.89), (.134, .134, .173), 'mint')
    m.rod((-3.44, 0, .37), (-3.44, 0, 1.7), .129, 'gold', n=8)
    m.part = 'Rudder'
    m.box((-4.02, 0, .78), (1.26, .157, .98), 'glass', .057, (0, -.21, 0), .83)
    m.box((-4.12, 0, 1.18), (1.47, .213, .166), 'mint', .033, (0, -.21, 0))
    m.box((-4.05, 0, .51), (1.2, .18, .113), 'gold', .023, (0, -.21, 0))


def canvas(m):
    # Cambered cloth panels with closed edges for two-sided visibility.
    rows = [(1.73, -2.67, .12), (2.31, -2.84, .29), (2.91, -2.91, .46),
            (3.49, -2.78, .58), (4.14, -2.53, .54), (4.78, -2.15, .35), (5.39, -1.61, -.04)]

    def point(row, t, d=0):
        z, left, right = row
        x = left+(right-left)*t
        y = .36*(x+.72) - .38*sin(pi*t)
        return (x, y+d, z+.19*t)

    for i, row in enumerate(rows):
        m.part = 'Top' if i >= 4 else 'Sail'
        if i:
            for j in range(6):
                verts = [point(section, t, d) for section in (rows[i-1], row)
                         for t, d in [(j/6, -.029), ((j+1)/6, -.029), ((j+1)/6, .029), (j/6, .029)]]
                mat = 'glass' if j == 0 else 'mint' if j == 5 else 'lamp' if i == 6 else 'white'
                m.add(verts, prism(4, 2), mat)
        for j in range(6):
            m.rod(point(row, j/6), point(row, (j+1)/6), .042, 'bark', n=6)
        for t in (0, 1):
            m.ball(point(row, t), (.076, .076, .076), 'gold', detail=1)
    # Keep the jade emblem on the lower panel, including when the upper sail tears free.
    m.part = 'Sail'

    def mark(x, z, face):
        # Follow the same piecewise linear surface as the battens.
        def offset(row):
            _, left, right = row
            u = (x-left)/(right-left)*6
            index = max(0, min(5, int(u)))
            a = point(row, index/6)
            b = point(row, (index+1)/6)
            return tuple(a[k]+(b[k]-a[k])*(u-index) for k in (1, 2))

        for lower, upper in zip(rows, rows[1:]):
            y0, z0 = offset(lower)
            y1, z1 = offset(upper)
            if z <= z1:
                return (x, y0+(y1-y0)*(z-z0)/(z1-z0)+face*.064, z)
        raise ValueError((x, z))

    for face in (-1, 1):
        def stroke(points, radius, material):
            curve = [mark(x, z, face) for x, z in points]
            for a, b in zip(curve, curve[1:]):
                m.rod(a, b, radius, material, n=6)

        angles = [pi*(.68+1.64*i/18) for i in range(19)]
        stroke([(-1.25+.505*cos(t), 2.951+.489*sin(t)) for t in angles], .084, 'glass')
        stroke([(-1.25, 3.45), (-1.25, 3.18), (-1.25, 2.92), (-1.25, 2.53)], .039, 'gold')
        for s in (-1, 1):
            stroke([(-1.25+s*x, z) for x, z in [(0, 2.23), (.53, 2.23), (.78, 2.34),
                                                   (.71, 2.5), (.54, 2.47), (.49, 2.36)]], .071, 'glass')
    m.part = 'Pennant'
    m.box((-1.16, 0, 5.69), (.91, .067, .245), 'signal', .02, (0, .08, 0))
    m.box((-1.91, -.106, 5.716), (.73, .061, .174), 'signal', .019, (0, -.166, .31), .75)


def battery(m):
    m.part = 'Hull'
    m.box((2.27, 0, 1.486), (1.43, 1.49, .58), 'glass', .057, taper=.86)
    m.box((2.45, 0, 1.819), (1.54, 1.506, .112), 'gold', .034)
    m.box((2.48, 0, 1.929), (1.57, 1.498, .148), 'bark', .03)
    for i in (-1, 0, 1):
        y = i*.47
        m.part = 'Bow' if not i else 'BowOuter'
        m.rod((2.14, y, 2.15), (3.06, y, 2.15), .17, 'graphite', .126, 10)
        m.rod((2.91, y, 2.15), (3.11, y, 2.15), .181, 'gold', n=10)
        m.rod((3.11, y, 2.15), (3.12, y, 2.15), .111, 'graphite', n=10)
        m.part = 'Lid' if not i else 'LidOuter'
        m.box((3.19, y, 2.15), (.092, .425, .397), 'glass', .019)
        m.box((3.248, y, 2.15), (.036, .184, .184), 'mint', .011, (pi/4, 0, 0))
        m.rod((3.19, y-.215, 2.35), (3.19, y+.215, 2.35), .051, 'gold', n=7)
    for s in (-1, 1):
        m.part = 'Side' if s < 0 else 'SideFar'
        m.ball((.16, s*.99, 1.31), (.32, .29, .31), 'glass')
        m.rod((.16, s*1.07, 1.31), (.16, s*1.89, 1.31), .225, 'graphite', .155, 10)
        m.rod((.16, s*1.69, 1.31), (.16, s*1.774, 1.31), .211, 'mint', n=10)
        m.rod((.16, s*1.85, 1.31), (.16, s*1.993, 1.31), .217, 'gold', n=10)
        m.rod((.16, s*1.993, 1.31), (.16, s*2., 1.31), .146, 'graphite', n=10)


def build():
    m = Model('TAI_U11_Mesh')
    m.sockets = dict(GunBow=(3.12, 0, 2.15), GunSide=(.16, -2., 1.31))
    m.colliders = [((0, 0, .87), (6.94, 1.79, 1.52))]
    hull(m)
    canvas(m)
    battery(m)
    return m


if __name__ == '__main__':
    folder = 'SkyJunk'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    for name, pivot in PIVOTS.items():
        sockets = {'Gun'+name: model.sockets['Gun'+name]} if name in ('Bow', 'Side') else {}
        export_piece(model, name, [name], pivot, folder, 'TAI_U11_', sockets)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'SkyJunk.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
