"""BAY south woods. Run in background Blender. Each FBX has its own ground pivot.

Metres in this file and in Pivots, centimetres in the exported FBX. The combined
mesh is an inspection sheet only. Its spacing does not prescribe game placement.
"""
import json
from math import cos, pi, radians, sin, tau
from pathlib import Path
from random import Random
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from bay_village_letters import NAMES
from bay_village_tags import lettering
from mathutils import Euler, Vector
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayForest'
PIVOTS = dict(Fir=(-3.48, 6, 0), Pine=(3.48, 6, 0), Trail=(0, 0, 0),
              Glade=(0, -12.5, 0), Sign=(0, 6, 0))
PAINT = dict(groveBark='805033', groveWood='C58B52', groveOchre='EBB65A',
             groveFir='224B40', groveNeedle='42725A', groveTip='67955E',
             grovePine='285957', groveBough='43867B', groveShoot='77A989',
             groveGrass='899C4D', groveLime='B3BE63', groveFlint='DBD2B4',
             groveSoil='A28760', groveVerge='988C51', groveDust='BFA575',
             groveTrack='AB8F63', groveEnamel='193F40', groveChalk='FFF2C9')
PALETTE.update(PAINT)

# URealmCivilizationComponent::MovementRate and InWoodland, local ground frame.
HALF_LENGTH, HALF_WIDTH, WOODLAND_RADIUS = 20., 4., 7.5


def radial(angle, r, z):
    return (r*cos(angle), r*sin(angle), z)


def mound(m, x, y, a, b, high, mat, sides=8, phase=0):
    # Faceted, off-centre crest. Base vertices remain on the ground plane.
    p = [(x+.098*a, y-.122*b, high)]
    for i in range(sides):
        angle = phase+i*tau/sides
        r = .897+.103*sin(angle*3+1.87)
        p.append((x+a*r*cos(angle), y+b*r*sin(angle), 0))
    m.add(p, [tuple(range(sides, 0, -1))]+[(0, i+1, (i+1) % sides+1)
          for i in range(sides)], mat)


def ground(m, phase):
    mound(m, 0, 0, 1.32, 1.15, .166, 'groveGrass', 12, phase)
    for i in range(4):
        a = phase+i*1.72
        x, y = .94*cos(a), .77*sin(a)
        mound(m, x, y, .38, .272, .108, 'groveLime', 7, a+.3)
        # Angular blades grow in threes at the changing edge of the turf.
        for j in (-1, 0, 1):
            h = .395-abs(j)*.112
            m.add([(-.054, 0, .032), (.049, 0, .032), (0, .084, .052),
                   (.198*j, .111, h)], [(2, 1, 0), (0, 1, 3), (1, 2, 3), (2, 0, 3)],
                  'groveLime', (x+.067*j, y, 0), (0, 0, a))
        for j in range(2):
            t = a+.451+j*.241
            r = .225-.075*j
            m.ball((1.067*cos(t), .937*sin(t), r*.405), (r, r*.72, r*.405),
                   'groveFlint', (0, 0, t+.57), 1)


def trunk(m, phase):
    # Narrow the stem in stages so it can be seen between the bottom boughs.
    rings = ((0, .363), (.395, .221), (1.61, .161), (3.44, .108), (5.52, .036))
    m.add([radial(phase+i*tau/7, r, z) for z, r in rings for i in range(7)],
          prism(7, len(rings)), 'groveBark')
    for i in range(4):
        a = phase+i*tau/4
        m.rod(radial(a, .112, .541), radial(a, .725, .084), .132, 'groveBark', .067, 4)


def spray(m, angle, length, z, spread, rise, color):
    # Two notches cut into each bough. A raised rib gives each half its own light.
    outline = ((.0, 0, .97), (.335, -.97, .592), (.798, -1.037, .018),
               (.679, -.421, .236), (1, 0, 0), (.672, .394, .224),
               (.814, 1.01, .035), (.347, .98, .571))
    points = [(u*length, v*spread, z+w*rise) for u, v, w in outline]
    points.extend([(.44*length, .021, z+.891*rise), (.432*length, 0, z+.24*rise)])
    faces = [(8, i, (i+1) % 8) for i in range(8)]
    faces += [(9, (i+1) % 8, i) for i in range(8)]
    m.add(points, faces, color, rot=(0, 0, angle))


def fir(m):
    ground(m, .26)
    trunk(m, .38)
    # Broad low skirt, then a steeper spire. Rotate the whorls to break up seams.
    tiers = ((8, 1.78, 1.344, 1.41), (8, 1.541, 2.151, 1.354),
             (7, 1.288, 2.932, 1.262), (6, 1.026, 3.644, 1.127),
             (5, .789, 4.264, 1.033), (5, .549, 4.836, .926))
    for layer, (count, radius, h, rise) in enumerate(tiers):
        for i in range(count):
            phase = layer*1.871+i*tau/count
            r = radius if layer == 0 else radius*(1+.041*sin(phase*3.59))
            z = h+.079*sin(i*2.341+layer*.412)
            color = 'groveFir' if layer < 2 else 'groveNeedle'
            if i % 3 == 1 or layer == 5:
                color = 'groveTip' if layer >= 3 else 'groveNeedle'
            spray(m, phase, r, z, r*sin(pi/count)*1.125, rise, color)
            if layer == 0:
                m.rod((0, 0, z+.786), radial(phase, .99, z+.405), .074, 'groveBark', .034, 4)
    points = [radial(i*tau/10, .315 if i % 2 else .218, 5.172 if i % 2 else 5.44)
              for i in range(10)] + [(0, 0, 6), (0, 0, 5.126)]
    m.add(points, [(10, i, (i+1) % 10) for i in range(10)] +
          [(11, (i+1) % 10, i) for i in range(10)], 'groveTip')


def fan(m, x, y, z, a, w, h, tone):
    # Pines have a spreading fan of upturned needles, with an uneven scalloped lip.
    points = []
    for i in range(12):
        angle = i*tau/12
        r = 1 if i % 2 == 0 else .635
        points.append((w*r*cos(angle), w*r*sin(angle)*.947, h*(.137*sin(angle*3+.139))))
    points.extend([(-.108*w, .036*w, h), (-.162*w, 0, -.36*h)])
    m.add(points, [(12, i, (i+1) % 12) for i in range(12)] +
          [(13, (i+1) % 12, i) for i in range(12)], tone, (x, y, z), (0, 0, a))


def pine(m):
    ground(m, 1.384)
    trunk(m, .664)
    for layer, (count, r, w, z, h) in enumerate(((4, 1.058, .755, 2.179, 1.01),
                                                (5, .922, .791, 3.131, 1.127),
                                                (4, .668, .729, 3.971, 1.063),
                                                (3, .412, .671, 4.803, .812))):
        for i in range(count):
            a = layer*1.786 + i*tau/count
            height = z+.173*sin(i*5.12+layer*1.135)
            x, y, _ = radial(a, r, height)
            # A fork peeks out below the fan and supports a second tuft.
            m.rod((0, 0, height-.705), (x, y, height+.022), .104, 'groveBark', .05, 4)
            tone = 'grovePine' if layer < 2 else 'groveBough'
            if i % 3 == 0:
                tone = 'groveBough' if layer < 2 else 'groveShoot'
            fan(m, x, y, height, a, w, h, tone)
            if layer < 2 and i % 2 == 0:
                bx, by, bz = radial(a+.66, .99*r, height-.226)
                m.rod((.414*x, .414*y, height-.407), (bx, by, bz), .058, 'groveBark', .036, 4)
                fan(m, bx, by, bz, a+.29, w*.71, h*.675, 'groveBough')
    fan(m, 0, 0, 5.176, .673, .543, .824, 'groveShoot')


def glade(m):
    # The circular woodland and the long haul route have separate gameplay limits.
    # Leave the strip under the road level so the two parts can share a centre.
    sides = 96
    rng = Random(331)
    points = [(0, 0, .012), (0, 0, 0)]
    faces, colors = [], []
    for i in range(sides):
        a = i*tau/sides
        inner = 5.57+.238*sin(5*a)+rng.uniform(-.173, .173)
        middle = 6.84+.137*sin(6*a)+rng.uniform(-.113, .113)
        points.extend([radial(a, r, .012) for r in (inner, middle, WOODLAND_RADIUS)])
        points.append(radial(a, WOODLAND_RADIUS, 0))
    for i in range(sides):
        p, q = 2+4*i, 2+4*((i+1) % sides)
        faces.extend(((0, p, q), (p, p+1, q+1, q), (p+1, p+2, q+2, q+1),
                      (p+2, p+3, q+3, q+2), (1, q+3, p+3)))
        colors.extend(('groveGrass', 'groveLime' if i % 7 != 1 else 'groveGrass',
                       'groveGrass' if i % 5 else 'groveLime', 'groveGrass', 'groveGrass'))
    m.add(points, faces, 'groveGrass')
    m.parts[m.part][2][:] = colors
    # Separated arcs of pale stones mark the outer limit of the mossy clearing.
    for i in range(sides):
        a = i*tau/sides
        r = rng.uniform(6.98, 7.223)
        if abs(r*sin(a)) < HALF_WIDTH+.292 or i % 7 in (1, 4):
            continue
        length = rng.uniform(.147, .247)
        m.ball(radial(a, r, .014), (length*.718, length, .013),
               'groveFlint', (0, 0, a+.127), 1)
        if i % 3 == 0:
            m.ball(radial(a+.035, r-.291, .014), (.123, .084, .012),
                   'groveFlint', (0, 0, a-.347), 1)
        for j in (-1, 1):
            theta = a+j*.049
            scale = rng.uniform(.121, .264)
            m.ball(radial(theta, r-.871, .014), (scale*.422, scale, .011),
                   'groveGrass', (0, 0, theta+j*.581), 1)


def trail(m):
    # Model one sealed sheet with winding bands instead of stacking road decals.
    # Its entire top stays flush, including the path between the two worn tracks.
    rng = Random(775)
    edges = ('groveGrass', 'groveLime', 'groveVerge', 'groveSoil', 'groveTrack',
             'groveDust', 'groveTrack', 'groveSoil', 'groveVerge', 'groveLime', 'groveGrass')
    points, faces, colors = [], [], []
    n = len(edges)+1
    steps = 64
    for i in range(steps+1):
        x = (i*2/steps-1)*HALF_LENGTH
        bias = .122*sin(x*.61)+.083*cos(1.115*x)
        # Flare both mouths. Keep the soil and strips clear of the long edges.
        mouth = max(0, abs(x)-16.5)/3.5
        spans = (1.159, 1.724, 2.34, 2.882, 3.368, HALF_WIDTH)
        def bank(side):
            return [bias+side*(w+rng.uniform(-.147, .147)+(.27-.038*j)*mouth)
                    for j, w in enumerate(spans[:-1])] + [side*HALF_WIDTH]
        ys = bank(-1)[::-1]+bank(1)
        assert all(b > a for a, b in zip(ys, ys[1:]))
        points.extend((x, y, .013) for y in ys)
        if not i:
            continue
        for j, color in enumerate(edges):
            v = n*(i-1)+j
            faces.append((v, v+n, v+n+1, v+1))
            if j in (0, 10) and i % 5 == 0:
                color = 'groveLime'
            elif j in (1, 9) and i % 4 == 1:
                color = 'groveGrass'
            elif j in (4, 6) and (i < 4 or i > steps-3):
                color = 'groveDust'
            colors.append(color)
    boundary = ([i*n for i in range(steps)]+[n*steps+j for j in range(n-1)] +
                [n*(i+1)-1 for i in range(steps, 0, -1)]+list(range(n-1, 0, -1)))
    first = len(points)
    points.extend((points[v][0], points[v][1], 0) for v in boundary)
    middle = len(points)
    points.append((0, 0, 0))
    for i, v in enumerate(boundary):
        j = (i+1) % len(boundary)
        faces.extend(((v, first+i, first+j, boundary[j]), (first+j, first+i, middle)))
        colors.extend(('groveGrass', 'groveSoil'))
    m.add(points, faces, 'groveSoil')
    m.parts[m.part][2][:] = colors
    # A shallow bed of flint, with moss encroaching from both sides of the trail.
    for side in (-1, 1):
        for i in range(42):
            x = -19.31+.94*i+rng.uniform(-.213, .213)
            y = side*rng.uniform(2.807, 3.528)
            a = rng.uniform(-.53, .53)
            for j in range(1+i % 3):
                r = rng.uniform(.088, .241)
                m.ball((x+.138*j, y+.154*sin(i+j), .0145), (r, r*.594, .013),
                       'groveFlint' if (i+j) % 3 == 1 else 'groveVerge', (0, 0, a), 1)
            if i % 2 == 1:
                for j in (-1, 0, 1):
                    m.add([(-.099, -.033, .012), (.163, 0, .012), (-.099, .033, .012),
                           (0, 0, .027)], [(2, 1, 0), (0, 1, 3), (1, 2, 3), (2, 0, 3)],
                          'groveLime', (x-.245, y+.047*j, 0), (0, 0, a+.477*j))
        # Broken stone thresholds mark the ends without putting a bar across the lane.
        for start in (-1, 1):
            for i in range(4):
                x, y = start*(19.748-.046*i), side*(2.014+i*.487)
                m.ball((x, y, .0146), (.163, .241, .014), 'groveFlint', (0, 0, .129*i), 1)


def plate(m, points, thickness, material, center, rot):
    m.add([(x, y, z) for z in (0, thickness) for x, y in points],
          prism(len(points), 2), material, center, rot)


def walker(m, anchor, rot, scale):
    # Hand-drawn profile with a bent forward knee, swinging arms and a day pack.
    body = [(-.076, -.038), (-.151, -.172), (-.274, -.293), (-.192, -.351),
            (-.061, -.238), (.012, -.131), (.104, -.192), (.147, -.359),
            (.244, -.342), (.192, -.134), (.049, -.028), (.078, .086),
            (.155, .003), (.257, .098), (.212, .158), (.165, .119),
            (.079, .222), (-.057, .221), (-.141, .142), (-.199, -.015),
            (-.123, -.037), (-.063, .091)]
    plate(m, [(x*scale, y*scale) for x, y in body], .016, 'groveChalk', anchor, rot)
    head = [((.047+.093*cos(i*pi/6))*scale, (.343+.093*sin(i*pi/6))*scale)
            for i in range(12)]
    plate(m, head, .016, 'groveChalk', anchor, rot)
    pack = [(-.245, .061), (-.175, .055), (-.154, .127), (-.101, .206),
            (-.183, .246), (-.207, .221)]
    plate(m, [(x*scale, y*scale) for x, y in pack], .016, 'groveOchre', anchor, rot)


def sign(m):
    # Low-raked enamel face, seven unlettered ash tags and two strapped posts.
    for side in (-1, 1):
        x = side*.836
        m.box((x, .235, .138), (.582, .683, .276), 'groveFlint', .052, taper=.817)
        m.box((x, .235, 1.263), (.269, .261, 2.264), 'groveBark', .025)
        for z in (.421, 1.846):
            m.box((x, .235, z), (.317, .304, .104), 'groveEnamel', .012)
        for s in (-1, 1):
            m.rod((x, .235, 1.782), (x, .235+s*.523, 2.437+s*.155),
                  .093, 'groveBark', .086, 5)
    rot = Euler((radians(19), 0, 0)).to_matrix()
    base = Vector((0, .278, 2.501))

    def local(x, y, z):
        return base+rot @ Vector((x, y, z))

    m.box(base, (2.738, 1.435, .237), 'groveBark', .061, rot)
    m.box(local(0, 0, .096), (2.664, 1.382, .104), 'groveWood', .048, rot)
    m.box(local(0, 0, .145), (2.524, 1.24, .063), 'groveEnamel', .025, rot)
    for x, y, s in ((-.927, -.093, .873), (-.447, .067, .946), (.066, -.078, 1.065)):
        walker(m, local(x, y, .174), rot, s)
    arrow = ((.409, -.112), (.81, -.112), (.81, -.366), (1.191, 0),
             (.81, .366), (.81, .112), (.409, .112))
    plate(m, arrow, .019, 'groveOchre', local(0, 0, .174), rot)
    tags = Euler((radians(57), 0, 0)).to_matrix()
    for i in range(7):
        x = (i-3)*.334
        top = local(x, -.673, -.006)
        center = top+tags @ Vector((0, -.443-(i % 2)*.043, 0))
        bolt = center+tags @ Vector((0, .209, 0))
        m.rod(top, bolt, .034, 'groveEnamel', n=6)
        m.box(center, (.273, .562, .084), 'groveWood' if i % 2 else 'groveOchre', .023, tags)
        m.rod(bolt, bolt+tags @ Vector((0, 0, .057)), .037, 'groveEnamel', n=8)
        lettering(m, NAMES[i], center, tags, 'groveEnamel', vertical=True)
    vs = m.parts[m.part][0]
    offset = .5*(max(v.y for v in vs)+min(v.y for v in vs))
    for v in vs:
        v.y -= offset


def forest():
    m = Model('BAY_Forest_Mesh')
    m.sockets = PIVOTS.copy()
    for part, builder in (('Fir', fir), ('Pine', pine), ('Trail', trail),
                          ('Glade', glade), ('Sign', sign)):
        m.part = part
        builder(m)
        points = m.parts[part][0]
        for axis in (0, 1):
            assert abs(max(v[axis] for v in points)+min(v[axis] for v in points)) < .01, part
        assert abs(min(v.z for v in points)) < .001, part
        if part in ('Fir', 'Pine'):
            assert max(v.xy.length for v in points) <= 190 and max(v.z for v in points) == 600
        elif part == 'Sign':
            assert max(v.z for v in points) <= 320 and max(v.x for v in points) <= 140
        elif part in ('Trail', 'Glade'):
            assert max(v.z for v in points) <= 3
        for v in points:
            v += export_realm.cm(PIVOTS[part])
    return m


if __name__ == '__main__':
    model = forest()
    out = export_realm.OUT/FOLDER
    out.mkdir(exist_ok=True)
    export_realm.reset()
    sources = export_realm.create(model, True)
    export_realm.helper_objects(model)
    export_realm.bpy.context.view_layer.update()
    costs = {o.name: len(o.data.loop_triangles) for o in sources}
    assert max(costs['Fir'], costs['Pine']) <= 1200, costs
    sizes = {o.name: [round(v, 3) for v in o.dimensions] for o in sources}
    assert sizes['Trail'][:2] == [4000, 800] and sizes['Glade'][:2] == [1500, 1500]
    slots = {o.name: len(o.data.materials) for o in sources}
    vertices = [v for vs, _, _ in model.parts.values() for v in vs]
    size = [round(max(v[i] for v in vertices)-min(v[i] for v in vertices), 3) for i in range(3)]
    blend = model.key+'.blend'
    export_realm.bpy.ops.wm.save_as_mainfile(filepath=str(out/blend), compress=True)
    export_realm.reset()
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Forest_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Forest_')
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='individual ground centre',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 PartSizeCm=sizes, PartMaterials=slots,
                 Triangles=sum(costs.values()), PartTriangles=costs,
                 Collision=[], Bones=[], LOD=[1., .52, .23], ReferenceOnly=True,
                 TrailSizeCm=[200*HALF_LENGTH, 200*HALF_WIDTH],
                 WoodlandRadiusCm=100*WOODLAND_RADIUS, WoodlandLayer=0,
                 GroundDeltaExclusiveCm=1, WoodlandCenterFromStartCm=6600,
                 TrailDirection='local +X from start to expansion mine',
                 SignArrow='+X', VillageNames=NAMES,
                 License='Original Garden of Realms project geometry')
    (out/'BayForest.json').write_text(json.dumps(entry, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')