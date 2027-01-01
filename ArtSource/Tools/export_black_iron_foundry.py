"""NGT_B07. Twin flues, open hoist and a square iron die. Metres, exit along -Y."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_night_furnace import curb
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'BlackIronFoundry'
PIVOTS = dict(Base=(0, 0, 0), StackL=(1.62, 2.55, .24), StackR=(1.62, -2.55, .24),
              Bellows=(-3.43, 1.52, .65), Wheel=(-2.30, 0, 3.16), Chain=(-1.85, 0, 3.16),
              Mold=(0, 0, 1.24), Stream=(.92, 0, 3.98), Pool=(0, 0, 1.24),
              GateL=(-1.12, -3.5, .24), GateR=(1.12, -3.5, .24),
              SpillL=(-1.67, 2.35, .52), SpillR=(-1.67, -2.35, .52))


def foundation(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    box((0, 0, .097), (9.86, 7.86, .194), 'graphite', .083)
    box((0, 0, .201), (9.702, 7.673, .078), 'basalt', .027)
    for s in (-1, 1):
        box((s*4.667, 0, .246), (.145, 6.937, .095), 'lamp', .024)
        for x in (-3.135, -.021, 3.109):
            box((x, s*3.741, .249), (2.811, .108, .064), 'lamp', .023)
        # An embedded trolley line runs to the positive Y exit in game space.
        box((s*.958, -2.33, .267), (.199, 2.651, .119), 'graphite', .035)
        box((s*.958, -2.366, .324), (.11, 2.519, .071), 'ironrust', .021)
        box((s*1.244, 2.514, .294), (.418, 1.827, .177), 'dusk', .039)
    for i in range(6):
        box((0, -1.794-.31*i, .264), (2.678, .172, .068), 'dusk', .018)
    for y in (-3.573, -3.413):
        box((0, y, .317), (9.276, .127, .162), 'graphite', .04)
        box((0, y, .398), (9.18, .066, .067), 'ironrust', .019)
    # Recessed side channels for the bright overflow after a lethal hit.
    for name in ('SpillL', 'SpillR'):
        x, y, _ = PIVOTS[name]
        box((x+.294, y, .343), (5.78, .618, .242), 'graphite', .056)
        for s in (-1, 1):
            box((x+.294, y+s*.255, .499), (5.702, .097, .181), 'ironrust', .029)
        for i in range(4):
            box((x-2.369+1.083*i, y, .445), (.119, .746, .183), 'dusk', .041)
        m.part = name
        box((x+.225, y, .506), (5.471, .405, .115), 'amber', .028)
        for i in range(5):
            u = x-2.129+.895*i
            m.ball((u, y, .567), (.337, .179, .138), 'amber', detail=1)
        m.part = 'Base'
    for i in range(3):
        # Pig iron stacked by the cold side of the hoist.
        for j in range(3-i):
            box((-3.59+.372*j+.186*i, -1.205, .321+.161*i),
                (.361, 1.236, .174), 'dusk' if i % 2 else 'graphite', .029, taper=.831)
    for s in (-1, 1):
        box((-3.216, -1.205+.38*s, .732), (.377, .117, .082), 'ironrust', .018)
    box((0, 0, .462), (3.194, 3.151, .456), 'graphite', .078, taper=.864)
    box((0, 0, .734), (2.605, 2.612, .131), 'dusk', .049)
    for s in (-1, 1):
        for t in (-1, 1):
            # Guide rods slide within the corners of the raised die.
            rod((s*1.56, t*1.219, .555), (s*1.56, t*1.219, 2.482), .087, 'ironrust', n=8)
            rod((s*1.56, t*1.219, 2.435), (s*1.56, t*1.219, 2.612), .131, 'horn', .064, 6)
            box((s*1.45, t*1.219, .457), (.413, .393, .414), 'basalt', .057)


def chimneys(m):
    box, rod = m.box, m.rod
    for name in ('StackL', 'StackR'):
        x, y, _ = PIVOTS[name]
        m.part = name
        # Paired tapered shafts with pointed ivory lancets and open brick throats.
        box((x, y, .716), (1.911, 1.497, .965), 'graphite', .113, taper=.892)
        rod((x, y, 1.08), (x, y, 1.422), .841, 'dusk', .781, 8)
        rod((x, y, 1.399), (x, y, 5.356), .742, 'basalt', .503, 8)
        for z, r, h, mat in ((1.452, .813, .186, 'ironrust'), (2.379, .787, .167, 'graphite'),
                              (3.926, .688, .177, 'ironrust'), (4.91, .651, .186, 'dusk')):
            rod((x, y, z), (x, y, z+h), r, mat, r*.959, 8)
        for i in range(4):
            a = i*tau/4
            def point(r, w, z):
                return (x+cos(a)*r-sin(a)*w, y+sin(a)*r+cos(a)*w, z)
            for sign in (-1, 1):
                rod(point(.781, sign*.226, 1.25), point(.581, sign*.177, 3.343),
                    .092, 'graphite', .061, 6)
                rod(point(.598, sign*.179, 3.288), point(.563, 0, 3.851), .079, 'stone', .054, 6)
            rod(point(.711, 0, 1.631), point(.631, 0, 3.292), .105, 'coldwick', .064, 6)
            rod(point(.593, 0, 4.139), point(.536, 0, 4.91), .082, 'horn', .041, 6)
        rod((x, y, 5.324), (x, y, 5.484), .537, 'ironrust', .644, 8)
        rod((x, y, 5.466), (x, y, 5.503), .519, 'graphite', n=8)
        curb(m, (x, y), 5.476, 5.898, .401, .657, 'basalt', 8, .006, .087)
        curb(m, (x, y), 5.867, 6.097, .421, .743, 'dusk', 8, .009, -.054)
        curb(m, (x, y), 6.073, 6.186, .433, .643, 'ironrust', 8, .008)
        for i in range(4):
            a = tau*(i+.5)/4
            u, v = x+.579*cos(a), y+.579*sin(a)
            rod((u, v, 6.138), (u, v, 6.403), .105, 'stone', .009, 4)


        # Narrow both flues across the track so the heavy leaves slide clear.
        for vertex in m.parts[name][0]:
            vertex.y = y*100+(vertex.y-y*100)*.802


def pressure(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    x, y, z = PIVOTS['Bellows']
    box((x, y, .426), (1.99, 1.273, .421), 'graphite', .064, taper=.894)
    box((x, y, .609), (1.77, 1.185, .172), 'dusk', .045)
    rod((x+.62, y, .543), (-1.113, 1.533, .524), .111, 'ironrust', n=8)
    for i in range(4):
        u = x+.863+.314*i
        rod((u, y, .543), (u+.086, y, .543), .157, 'horn', n=8)
    m.part = 'Bellows'
    for i in range(5):
        h = z+i*.243
        box((x, y, h+.071), (1.614, 1.033, .158), 'ironrust', .037, taper=.718)
        box((x, y, h+.184), (1.158, .768, .146), 'basalt', .037, taper=1.378)
    box((x, y, z+1.296), (1.74, 1.107, .172), 'graphite', .048)
    for s in (-1, 1):
        box((x+s*.527, y, z+1.392), (.149, 1.039, .083), 'horn', .023)
    box((x, y, z+1.456), (.423, .653, .212), 'dusk', .053, taper=.744)


def hoist(m):
    box, rod = m.box, m.rod
    x, _, z = PIVOTS['Wheel']
    m.part = 'Base'
    box((x-.56, 0, 1.608), (.274, .584, 2.765), 'basalt', .047)
    for s in (-1, 1):
        rod((x-.461, s*.77, .296), (x-.467, 0, 2.882), .145, 'graphite', .108, 8)
    rod((x-.548, 0, z), (x+.622, 0, z), .187, 'graphite', n=10)
    box((x-.553, 0, z-.123), (.277, .518, .552), 'ironrust', .041)
    box((x+.557, 0, z-.114), (.294, .822, .514), 'ironrust', .039)
    # A ring with a central opening leaves the moving links visible between the spokes.
    m.part = 'Wheel'
    rod((x-.331, 0, z), (x+.141, 0, z), .284, 'ironrust', n=10)
    rod((x-.389, 0, z), (x-.291, 0, z), .168, 'stone', n=6)
    for i in range(12):
        a = i*tau/12
        points = [(x+h, cos(t)*r, z+sin(t)*r) for h in (-.115, .115)
                  for r, t in ((.643, a), (.848, a), (.848, a+tau/12), (.643, a+tau/12))]
        m.add(points, prism(4, 2), 'graphite')
        u, v = cos(a), sin(a)
        box((x, u*.878, z+v*.878), (.291, .224, .192), 'horn', .031, (a, 0, 0))
        rod((x-.154, .737*u, z+.737*v), (x-.101, .737*u, z+.737*v), .062, 'ironrust', n=6)
        if i % 2 == 0:
            rod((x, .193*u, z+.193*v), (x, .713*u, z+.713*v), .098, 'dusk', .076, 6)
    m.part = 'Chain'
    x, _, z = PIVOTS['Chain']
    for k in range(2):
        for i in range(8):
            w = (i % 2)*tau/4
            d = (.097*cos(w), .097*sin(w))
            v = .357*(1 if k else -1)
            h = z-.128-.236*i
            points = [(x+dx*d[0], v+dx*d[1], h+dz)
                      for dx, dz in ((-1, -.093), (-1, .093), (0, .162), (1, .093), (1, -.093), (0, -.162))]
            for p, q in zip(points, points[1:]+points[:1]):
                rod(p, q, .041, 'horn' if i % 3 == 2 else 'ironrust', n=5)


def casting(m):
    box, rod = m.box, m.rod
    m.part = 'Base'
    # High-backed furnace and the descending tap above the receiving cup.
    box((3.126, 0, 1.152), (2.662, 3.038, 1.834), 'graphite', .145, taper=.844)
    box((3.086, 0, 2.883), (2.019, 2.418, 1.982), 'basalt', .099, taper=.744)
    for s in (-1, 1):
        box((2.097, s*.949, 2.868), (.382, .39, 2.215), 'dusk', .052, taper=.774)
        box((1.934, s*.945, 2.842), (.144, .141, 1.392), 'coldwick', .037)
        rod((2.412, s*1.114, 1.501), (1.842, s*2.227, 2.022), .229, 'ironrust', .149, 8)
        box((2.828, s*1.051, 4.008), (1.846, .387, .327), 'ironrust', .056)
    box((2.996, 0, 4.066), (2.307, 2.479, .389), 'graphite', .077)
    for i in range(4):
        box((2.394+i*.408, 0, 4.275), (.19, 1.978, .169), 'dusk', .047)
    box((1.619, 0, 4.284), (1.836, .72, .413), 'ironrust', .051)
    box((1.511, 0, 4.505), (1.342, .339, .076), 'graphite', .021)
    rod((.92, 0, 3.98), (.92, 0, 4.241), .199, 'graphite', .34, 8)
    m.part = 'Mold'
    box((0, 0, .972), (2.661, 2.676, .347), 'basalt', .063)
    box((0, 0, 1.151), (2.792, 2.792, .178), 'graphite', .049)
    box((-1.621, 0, 1.115), (.748, 1.158, .252), 'dusk', .052)
    for s in (-1, 1):
        box((0, 1.286*s, 1.307), (2.741, .161, .212), 'horn', .034)
        box((1.286*s, 0, 1.307), (.161, 2.409, .212), 'horn', .034)
        box((s*1.103, 0, 1.282), (.114, 2.212, .144), 'ironrust', .03)
        for t in (-1, 1):
            box((1.222*s, 1.222*t, 1.364), (.294, .301, .249), 'dusk', .046)
            rod((1.222*s, 1.222*t, 1.466), (1.222*s, 1.222*t, 1.556), .076, 'ironrust', n=6)
    # Split runners lead away from the sprue into a ribbed armour plate.
    lines = [((.893, 0), (-.984, 0))]
    for s in (-1, 1):
        lines += [((.551, 0), (.661, s*.763)), ((.661, s*.763), (-.417, s*.827)),
                  ((-.417, s*.827), (-.973, 0)), ((.012, 0), (-.161, s*.823))]
    for key, h, r, material in (('Mold', 1.24, .149, 'basalt'), ('Pool', 1.337, .089, 'amber')):
        m.part = key
        for a, b in lines:
            rod((*a, h), (*b, h), r, material, n=6)
        rod((.92, 0, h-.043), (.92, 0, h+.087), r*1.37, material, n=8)
    m.part = 'Stream'
    rod(PIVOTS['Stream'], (.92, 0, 2.45), .139, 'amber', .081, 8)
    rod((.92, 0, 2.514), (.92, 0, 2.41), .078, 'amber', .203, 8)


def doors(m):
    box, rod = m.box, m.rod
    for name in ('GateL', 'GateR'):
        m.part = name
        x, y, _ = PIVOTS[name]
        s = -1 if x < 0 else 1
        box((x, y, 1.382), (2.205, .239, 1.977), 'graphite', .063)
        for i in range(5):
            u = x+.416*(i-2)
            box((u, y-.129, 1.377), (.386, .099, 1.771), 'basalt', .024)
        for h in (.526, 1.93, 2.307):
            box((x, y, h), (2.193, .411, .168), 'ironrust', .033)
        for t in (-1, 1):
            for h in (.529, 1.93):
                rod((x+t*.859, y-.272, h), (x+t*.859, y-.156, h), .086, 'stone', n=6)
        box((x+s*.936, y, 1.384), (.284, .472, 2.047), 'dusk', .041)
        rod((x+s*.933, y, 2.347), (x+s*.933, y, 2.898), .174, 'stone', .011, 4)
        for i in range(3):
            u = x+s*(.414-.45*i)
            rod((u, y-.239, .557), (u-.419*s, y-.239, 1.904), .084, 'horn', .057, 7)


def black_iron_foundry():
    m = Model('NGT_B07_Mesh')
    m.sockets = dict(PIVOTS, Exit=(0, -6.50, 0))
    m.colliders = [((0, 0, .88), (9.78, 7.78, 1.76)), ((1.836, 0, 2.881), (2.664, 6.41, 2.242))]
    foundation(m)
    chimneys(m)
    pressure(m)
    hoist(m)
    casting(m)
    doors(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', black_iron_foundry)
    model = black_iron_foundry()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B07_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'BlackIronFoundry.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
