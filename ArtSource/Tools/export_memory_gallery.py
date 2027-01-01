"""NGT_B06. Five linked archivolts, reading lamps and an inclined manuscript."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'MemoryGallery'
CENTRES = (2.72, 1.36, 0., -1.36, -2.72)
PIVOTS = dict(Base=(0, 0, 0))
PIVOTS.update({f'Arch{i}': (1.28, y, .24) for i, y in enumerate(CENTRES, 1)})
PIVOTS.update({f'Light{i}': (-2.07, y, 1.65) for i, y in enumerate(CENTRES, 1)})
PIVOTS.update(Scroll=(-.57, 3.08, 1.49), Roller=(-.57, -3.08, 1.49), Seal=(-.57, -1.76, 1.49))
SLOPE = .36


def foundation(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    box((0, 0, .091), (7.86, 7.86, .182), 'graphite', .082)
    box((0, 0, .199), (7.696, 7.703, .082), 'basalt', .031)
    box((1.837, 0, .289), (3.571, 7.139, .114), 'graphite', .042)
    for y in CENTRES:
        for i in range(4):
            box((-3.513+.317*i, y, .275+i*.065), (.351, 1.336, .101+i*.13), 'dusk', .033)
        box((-1.458, y, .516), (2.216, 1.336, .59), 'basalt', .084)
        box((-1.485, y, .825), (2.254, 1.341, .13), 'dusk', .041)
    for s in (-1, 1):
        box((.047, s*3.688, .247), (7.33, .163, .106), 'graphite', .029)
        for x in (-2.357, .077, 2.511):
            box((x, s*3.681, .31), (1.989, .099, .05), 'lamp', .019)
        box((-3.746, s*1.742, .239), (.116, 3.328, .096), 'lamp', .022)
        box((3.724, s*1.742, .236), (.102, 3.328, .09), 'lamp', .018)
        for x in (-2.48, -1.69, -.90):
            box((x, s*3.365, .606), (.799, .293, .761), 'graphite', .067, taper=.88)
            box((x, s*3.365, 1.027), (.738, .327, .149), 'ironrust', .044)
        rod((-3.113, s*3.364, .252), (-3.113, s*3.364, .934), .235, 'basalt', .176, 8)
        rod((-3.113, s*3.364, .911), (-3.113, s*3.364, 1.457), .181, 'horn', .013, 4)


def vault(m, index, y):
    m.part = f'Arch{index}'
    rod, box = m.rod, m.box
    # Dark stone behind the ivory arch keeps the opening visible from above.
    box((3.026, y, 1.811), (.531, 1.358, 3.042), 'basalt', .064)
    box((2.76, y, 1.953), (.121, 1.097, 2.572), 'graphite', .044)
    for j in range(-1, 2):
        h = 2.068-abs(j)*.369
        box((2.664, y+j*.261, .751+h*.5), (.116, .145, h), 'dusk', .042)
    box((1.829, y, .424), (2.687, 1.345, .177), 'basalt', .059)
    for s in (-1, 1):
        v = y+.565*s
        box((.926, v, 1.546), (.694, .219, 2.545), 'basalt', .033, taper=.814)
        box((.725, v, .792), (.816, .223, .933), 'graphite', .037, taper=.814)
        box((.553, v, 1.872), (.134, .125, 1.78), 'stone', .033, taper=.736)
        for z, mat in ((1.217, 'dusk'), (2.662, 'ironrust')):
            box((.815, v, z), (.839, .224, .219), mat, .037)
        box((2.123, v, 2.568), (1.968, .181, .263), 'graphite', .053)
        # Extrude the arch ring on a sequence of bevelled cross sections.
        curve = [(s*.558, 2.722), (s*.509, 3.156), (s*.36, 3.537),
                 (s*.188, 3.806), (0., 4.048)]
        for j, ((a, b), (c, d)) in enumerate(zip(curve, curve[1:])):
            dy, dz = c-a, d-b
            length = (dy*dy+dz*dz)**.5
            ny, nz = s*dz/length, -s*dy/length
            # A small overlap on each radial joint keeps the front bead continuous.
            vertices = []
            for value, height in ((a-.036*dy/length, b-.036*dz/length),
                                  (c+.036*dy/length, d+.036*dz/length)):
                for x, distance in ((.553, -.079), (.636, -.144), (3.02, -.144), (3.067, -.079),
                                    (3.067, .101), (2.972, .156), (.629, .156), (.553, .091)):
                    vertices.append((x, y+value+distance*ny, height+distance*nz))
            faces = prism(8, 2)
            if s < 0:
                faces = [tuple(reversed(f)) for f in faces]
            m.add(vertices, faces, 'basalt' if j % 2 else 'graphite')
            rod((.543, y+a, b), (.543, y+c, d), .093, 'stone', .091, 7)
            rod((2.511, y+a+.119*ny, b+.119*nz),
                (2.511, y+c+.119*ny, d+.119*nz), .064, 'dusk', n=6)
        # Short spurs flank the vaulted roof.
        rod((.95, v, 2.614), (.95, v, 3.414), .104, 'graphite', .063, 6)
    box((1.807, y, 4.135), (2.737, .226, .222), 'dusk', .042)
    box((1.863, y, 4.249), (2.562, .128, .096), 'ironrust', .028)
    box((.509, y, 4.044), (.356, .307, .462), 'ironrust', .062, taper=1.22)
    rod((.486, y, 4.202), (.486, y, 4.639), .157, 'stone', .008, 4)
    rod((3.117, y, 3.258), (3.117, y, 4.289), .202, 'graphite', .104, 6)
    rod((3.117, y, 4.244), (3.117, y, 4.531), .109, 'horn', .016, 6)


def lamps(m, index, y):
    m.part = 'Base'
    rod, box = m.rod, m.box
    x = -2.07
    rod((x, y, .872), (x, y, .989), .433, 'graphite', .38, 8)
    rod((x, y, .962), (x, y, 1.226), .279, 'basalt', .191, 8)
    rod((x, y, 1.201), (x, y, 1.347), .201, 'ironrust', .413, 8)
    # Open ivory pages wrap around a dark iron burner.
    for s in (-1, 1):
        box((x, y+s*.232, 1.342), (.717, .528, .103), 'graphite', .029, (s*.279, 0, 0))
        box((x, y+s*.233, 1.396), (.64, .498, .087), 'stone', .022, (s*.279, 0, 0))
        rod((x, y+s*.426, 1.437), (x+.093, y+s*.354, 1.687), .069, 'horn', .021, 6)
    rod((x, y, 1.381), (x, y, 1.527), .211, 'graphite', .245, 8)
    # The wick can fade independently of the pages.
    m.part = f'Light{index}'
    m.ball((x, y, 1.659), (.237, .214, .206), 'coldwick')
    rod((x, y, 1.665), (x+.124, y-.04, 2.061), .212, 'coldwick', .017, 7)


def lectern(m):
    box, rod = m.box, m.rod
    x, _, z = PIVOTS['Scroll']
    c, s = cos(SLOPE), sin(SLOPE)
    rot = (0, -SLOPE, 0)

    def point(u, y, h):
        return (x+c*u-s*h, y, z+s*u+c*h)

    m.part = 'Base'
    for y in CENTRES:
        box((-.519, y, .875), (.702, .711, .739), 'basalt', .089)
        box((-.862, y, .964), (.173, .391, .31), 'ironrust', .043)
    box(point(0., 0., -.156), (1.399, 6.717, .244), 'graphite', .047, rot)
    for k in (-1, 1):
        box(point(k*.637, 0., -.021), (.096, 6.542, .064), 'dusk', .019, rot)
        box(point(0., k*3.337, -.032), (1.569, .178, .158), 'ironrust', .031, rot)
    for y, name, h in ((3.418, 'Base', .104), (-3.08, 'Roller', .167)):
        m.part = name
        rod(point(-.704, y, h), point(.704, y, h), .147, 'horn', n=10)
        for k in (-1, 1):
            rod(point(k*.598, y, h), point(k*.74, y, h), .152, 'ironrust', n=8)
            rod(point(k*.73, y, h), point(k*.892, y, h), .096, 'graphite', .054, 7)
    m.part = 'Scroll'
    box(point(0., 0., -.007), (1.073, 6.16, .059), 'stone', .016, rot)
    for k in (-1, 1):
        box(point(k*.473, 0., .028), (.037, 6.123, .024), 'ironrust', .007, rot)
    for i in range(26):
        y = 2.88-i*.227
        if -2.252 < y < -1.271:
            continue
        span = (.69, .42, .721, .565, .624, .72)[i % 6]
        h = .378-.5*span
        box(point(h, y, .034), (span, .067, .032), 'ironrust' if i % 6 == 0 else 'graphite', .009, rot)
    m.part = 'Seal'
    y = PIVOTS['Seal'][1]
    rod(point(0., y, .019), point(0., y, .128), .372, 'ironrust', .35, 12)
    rod(point(0., y, .118), point(0., y, .164), .292, 'graphite', .268, 12)
    # Crossed bone quills and the light of the archivists.
    for k in (-1, 1):
        rod(point(-.177, y+k*.129, .17), point(.129, y-k*.144, .17), .031, 'stone', .052, 6)
    rod(point(.139, y, .155), point(.139, y, .222), .067, 'coldwick', .054, 6)


def memory_gallery():
    m = Model('NGT_B06_Mesh')
    m.sockets = dict(PIVOTS, Lab=PIVOTS['Seal'])
    m.colliders = [((0, 0, .68), (7.78, 7.78, 1.36)), ((1.88, 0, 2.61), (2.96, 6.84, 2.50))]
    foundation(m)
    for index, y in enumerate(CENTRES, 1):
        vault(m, index, y)
        lamps(m, index, y)
    lectern(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', memory_gallery)
    model = memory_gallery()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B06_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'MemoryGallery.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
