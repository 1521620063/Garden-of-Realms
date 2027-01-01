"""NGT_B12. The illuminated book of the dead, five seals and a lancet screen."""
import json
from math import cos, radians, sin, tau
from pathlib import Path
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'SoulPalace'
SIDES = ((-1, 'L'), (1, 'R'))
BOOK = (0, -1.28, 4.38)
EMITTER = (0, 2.69, 8.55)
PIVOTS = dict(Base=(0, 0, 0), Hall=(0, 0, .24), Frame=(0, 2.69, 4.20),
              PaneL=(-1.98, 2.69, 5.65), PaneM=(0, 2.69, 6.24), PaneR=(1.98, 2.69, 5.65),
              LeafL=BOOK, LeafR=BOOK, Seal1=BOOK, Seal2=BOOK, Seal3=BOOK, Seal4=BOOK,
              Seal5=BOOK, Beacon=EMITTER)


def foundation(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    box((0, 0, .082), (9.86, 9.86, .164), 'graphite', .071)
    box((0, 0, .209), (9.675, 9.675, .093), 'basalt', .039)
    for s, _ in SIDES:
        box((s*4.716, -.462, .259), (.191, 5.716, .067), 'lamp', .018)
        box((s*1.926, 4.629, .277), (3.245, .239, .083), 'lamp', .029)
        for t, _ in SIDES:
            x, y = s*4.29, t*4.292
            box((x, y, .318), (.731, .731, .169), 'dusk', .047, (0, 0, tau/8))
            box((x, y, .428), (.423, .423, .089), 'lamp', .026, (0, 0, tau/8))
    for i in range(6):
        y, high = -4.698+.332*i, .357+.136*i
        box((0, y, (high+.24)*.5), (6.851-.314*i, .453, high-.239), 'graphite', .033)
        box((0, y-.117, high), (5.951-.311*i, .088, .044), 'lamp' if not i else 'dusk', .013)
    # The two lines of lights stop short of the stair.
    for s, _ in SIDES:
        for j in range(4):
            x, y = s*4.16, -3.212+j*1.377
            rod((x, y, .242), (x, y, .568), .307, 'basalt', .226, 8)
            rod((x, y, .561), (x, y, .739), .223, 'lamp', .181, 8)
            rod((x, y, .726), (x, y, .928), .246, 'graphite', .041, 8)


def nave(m):
    m.part = 'Hall'
    box, rod = m.box, m.rod
    box((0, .43, .633), (7.54, 6.931, .837), 'basalt', .136, taper=.933)
    box((0, .43, 1.051), (7.286, 6.69, .201), 'dusk', .064)
    box((0, .43, 1.211), (7.035, 6.554, .179), 'graphite', .048)
    # The triple altar carries the book over the descending nave arches.
    box((0, -1.173, 2.334), (2.779, 2.84, 2.242), 'basalt', .127, taper=.803)
    box((0, -1.28, 3.411), (3.368, 3.357, .36), 'dusk', .106, taper=1.14)
    box((0, -1.28, 3.758), (4.218, 3.787, .386), 'graphite', .101)
    box((0, -1.28, 4.004), (4.391, 3.962, .153), 'ironrust', .037)
    box((0, -1.28, 4.167), (.093, 3.904, .206), 'basalt', .054)
    rod((0, -3.512, 4.38), (0, .962, 4.38), .155, 'horn', n=10)
    for j in range(3):
        x = (j-1)*.729
        box((x, -2.566, 2.224), (.485, .223, 1.763), 'graphite', .059, (.073, 0, 0))
        for i in range(5):
            box((x, -2.729+.02*i, 1.622+.243*i), (.285-.069*(i % 2), .238, .069),
                'horn' if i else 'coldwick', .016)
    for s, _ in SIDES:
        # Flying buttresses sweep in from the two side aisles.
        for j in range(3):
            y = -2.221+j*1.504
            x = s*3.046
            box((x, y, 1.542), (.954, 1.027, .603), 'basalt', .138, taper=.781)
            rod((x, y, 1.784), (x, y, 2.85), .392, 'graphite', .295, 8)
            rod((x, y, 2.792), (x, y, 3.034), .42, 'dusk', .331, 8)
            rod((x, y, 3.009), (x, y, 3.782), .244, 'horn', .023, 5)
            a = (s*3.039, y, 2.312)
            b = (s*2.443, y, 3.166)
            c = (s*1.464, y, 3.724)
            for u, v in ((a, b), (b, c)):
                rod(u, v, .25, 'basalt', .213, 8)
                rod((u[0], y-.208, u[2]), (v[0], y-.208, v[2]), .106, 'stone', .065, 6)
            rod((s*3.341, y, 1.792), (s*3.327, y, 2.817), .096, 'coldwick', .043, 5)
    # Reinforced rear wall rises separately from the glass screen.
    box((0, 2.572, 2.68), (6.436, 2.023, 2.91), 'basalt', .109, taper=.944)
    box((0, 2.638, 3.828), (6.845, 2.263, .374), 'dusk', .084)
    box((0, 2.672, 4.095), (7.115, 2.399, .241), 'graphite', .065)
    for s, _ in SIDES:
        for t in range(3):
            x = s*(.521+t*1.02)
            box((x, 3.482, 2.556), (.619, .423, 2.287), 'graphite', .088)
            rod((x, 3.681, 1.782), (x, 3.617, 3.503), .138, 'horn', .027, 5)
        box((s*3.368, 2.647, 2.637), (.799, 1.66, 2.812), 'graphite', .096, taper=.737)
        for j in range(4):
            box((s*3.716, 2.659, 1.634+.531*j), (.176, 1.303-.155*j, .135),
                'dusk', .037, (0, -s*.046, 0))


def screen(m):
    m.part = 'Frame'
    box, rod = m.box, m.rod
    box((0, 2.689, 4.284), (6.722, 1.379, .221), 'basalt', .047)
    for s, _ in SIDES:
        for x, high in ((s*.997, 7.67), (s*2.989, 6.663)):
            box((x, 2.687, (high+4.34)*.5), (.388, .935, high-4.34), 'graphite', .064)
            for y in (2.246, 3.112):
                rod((x, y, 4.357), (x, y, high-.081), .132, 'horn', .058, 7)
            for z in (4.508, high-.27):
                box((x, 2.67, z), (.523, 1.069, .224), 'dusk', .047)
            rod((x, 2.68, high-.226), (x, 2.68, high+.16), .327, 'basalt', .203, 6)
            rod((x, 2.68, high+.147), (x, 2.68, high+.918), .223, 'stone', .009, 5)
        # Outer hooks turn back towards the screen like the ends of a pair of scrolls.
        a = (s*3.172, 2.672, 4.271)
        b = (s*3.797, 2.672, 5.558)
        c = (s*3.792, 2.672, 6.589)
        d = (s*3.378, 2.672, 7.331)
        rod(a, b, .358, 'dusk', .251, 7)
        rod(b, c, .275, 'graphite', .183, 7)
        rod(c, d, .187, 'horn', .021, 6)
        rod((s*3.094, 2.675, 5.958), (s*3.773, 2.675, 5.554), .164, 'ironrust', .138, 6)
    rod((0, 2.69, 8.282), (0, 2.69, 8.501), .476, 'graphite', .301, 8)
    rod((0, 2.69, 8.692), (0, 2.69, 9.381), .265, 'horn', .023, 6)
    for s, _ in SIDES:
        rod((s*.29, 2.69, 8.383), (s*.116, 2.69, 8.856), .084, 'ironrust', .047, 6)
    m.part = 'Beacon'
    m.ball(EMITTER, (.283, .341, .278), 'coldwick')


def lancet(m, suffix):
    box, rod = m.box, m.rod
    name = 'Pane'+suffix
    x, y, z = PIVOTS[name]
    top = 8.34 if suffix == 'M' else 7.222
    low = 4.411
    # Stone backing is dark while charging. Independent glazed panels sit in front.
    poly = ((-.757, low), (.757, low), (.757, top-.975), (.619, top-.539),
            (0, top-.101), (-.619, top-.539), (-.757, top-.975))

    def panel(a, b, shade):
        points = [(x+dx, v, h) for v in (a, b) for dx, h in poly]
        m.add(points, [tuple(reversed(f)) for f in prism(len(poly), 2)], shade)

    m.part = 'Frame'
    panel(2.771, 2.977, 'basalt')
    for s, _ in SIDES:
        a = (x+s*.904, y, top-1.047)
        b = (x+s*.702, y, top-.462)
        c = (x, y, top+.054)
        for u, v in ((a, b), (b, c)):
            rod(u, v, .196, 'graphite', .157, 8)
            rod((u[0], y-.232, u[2]), (v[0], y-.232, v[2]), .119, 'stone', .073, 6)
    m.part = name
    panel(2.603, 2.759, 'coldwick')
    # Stone mullions, tracery and floating rose break away with the glazed sheet.
    for s, _ in SIDES:
        rod((x+s*.726, 2.579, low), (x+s*.726, 2.579, top-.921), .066, 'dusk', n=6)
        u = (x+s*.272, 2.57, low+.029)
        v = (x+s*.272, 2.57, top-1.702)
        w = (x, 2.57, top-1.286)
        rod(u, v, .061, 'graphite', n=6)
        rod(v, w, .074, 'graphite', .052, 6)
        rod(v, (x+s*.749, 2.57, top-1.225), .081, 'graphite', .068, 6)
        rod((x+s*.096, 2.591, low+.283), (x+s*.024, 2.598, top-1.649), .054, 'stone', .021, 5)
    z = top-.932
    for i in range(8):
        a, b = i*tau/8, (i+1)*tau/8
        u = (x+.478*cos(a), 2.537, z+.5*sin(a))
        v = (x+.478*cos(b), 2.537, z+.5*sin(b))
        rod(u, v, .079, 'graphite', n=6)
        rod((x, 2.527, z), u, .073, 'ironrust' if i % 2 else 'stone', .044, 5)
    rod((x, 2.619, z), (x, 2.462, z), .178, 'graphite', .151, 8)
    rod((x, 2.475, z), (x, 2.427, z), .127, 'coldwick', .089, 6)
    # Leave clearance inside the stone surround for the panel to break free.
    for v in m.parts[name][0]:
        v.x = x*100+(v.x-x*100)*.87
        v.z = 441.1+(v.z-441.1)*.91


def folio(m, s, side):
    # Work with the flat leaf first. Its uppermost surface stays below the spine
    # so the opposing slabs can close almost vertically without crossing.
    m.part = 'Leaf'+side
    box, rod = m.box, m.rod
    box((s*1.713, 0, -.212), (3.292, 4.735, .132), 'basalt', .055)
    box((s*1.73, 0, -.129), (3.138, 4.556, .117), 'horn', .03)
    box((s*1.698, 0, -.065), (3.009, 4.431, .077), 'stone', .024)
    for t, _ in SIDES:
        box((s*1.738, t*2.292, -.128), (3.207, .149, .147), 'ironrust', .031)
        box((s*3.173, t*2.211, -.117), (.397, .338, .216), 'graphite', .046)
        box((s*2.874, t*1.903, -.034), (.281, .279, .043), 'ironrust', .012, (0, 0, tau/8))
    box((s*.385, 0, -.031), (.117, 4.32, .047), 'ironrust', .014)
    box((s*3.064, 0, -.029), (.061, 4.17, .037), 'dusk', .011)
    for j in range(3):
        y = 1.346-j*1.343
        for i in range(4):
            x = .624
            w = (1.053, 1.207, .812, 1.151)[(i+j) % 4]
            box((s*(x+w*.5), y+.324-i*.206, -.029), (w, .084, .036),
                'graphite' if i else 'ironrust', .011)
        for t in (0, 1):
            a = (2*t+1)*tau/8
            u = 2.453+.363*cos(a)
            v = y+.363*sin(a)
            box((s*u, v, -.035), (.138, .14, .038), 'dusk', .008, (0, 0, a))
    # Five discrete record seals, three in the first column and two in the second.
    seals = (1, 2, 3) if s < 0 else (4, 5)
    for row, number in enumerate(seals):
        m.part = 'Seal'+str(number)
        x, y = s*2.452, 1.346-row*1.343
        rod((x, y, -.032), (x, y, .054), .481, 'ironrust', .456, 10)
        rod((x, y, .049), (x, y, .089), .389, 'graphite', .378, 8)
        rod((x, y, .083), (x, y, .134), .273, 'coldwick', .221, 4)
        for t, _ in SIDES:
            box((x+t*.162, y-.382, .024), (.192, .424, .065), 'ironrust', .023, (0, 0, t*.186))
    rotation = Matrix.Rotation(radians(-32*s), 3, 'Y')
    for part in ['Leaf'+side]+['Seal'+str(i) for i in seals]:
        for v in m.parts[part][0]:
            v[:] = rotation@v + Vector(BOOK)*100


def soul_palace():
    m = Model('NGT_B12_Mesh')
    m.sockets = dict(PIVOTS, Book=BOOK, Emitter=EMITTER)
    m.colliders = [((0, 0, .115), (9.77, 9.77, .23)),
                   ((0, .412, 1.988), (6.32, 5.308, 3.58)),
                   ((0, 2.668, 5.471), (6.091, 1.213, 3.506))]
    foundation(m)
    nave(m)
    screen(m)
    for suffix in ('L', 'M', 'R'):
        lancet(m, suffix)
    for s, side in SIDES:
        folio(m, s, side)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', soul_palace)
    model = soul_palace()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B12_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'SoulPalace.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
