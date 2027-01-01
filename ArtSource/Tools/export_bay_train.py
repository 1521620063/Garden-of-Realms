"""BAY departure shuttle and repeatable track. Build in a background Blender.

The car set follows local +X. The assembled reference centres on the middle
coach, with one track module below it. The Cab FBX also carries the Coach and
Tail sockets relative to the cab. Each car origin sits on the top of the rails.
"""
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayTrain'
LENGTH = 10
HALF_GAUGE = 1.18
RAIL_TOP = .22
PIVOTS = dict(Cab=(LENGTH, 0, RAIL_TOP), Coach=(0, 0, RAIL_TOP),
              Tail=(-LENGTH, 0, RAIL_TOP), Rails=(0, 0, 0))
PAINT = dict(trainIce='E2EEF1', trainSteel='486579', trainShadow='1A3346',
             trainWindow='28788D', trainSky='86D9DC', trainOchre='F48932',
             trainCream='FFE7A4', trainSill='858A87', trainHead='BDCED5',
             trainTail='E66045')
PALETTE.update(PAINT)


def slab(m, pos, size, color, angle=0):
    x, y, z = (v*.5 for v in size)
    points = [(a*x, b*y, h) for h in (-z, z)
              for a, b in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    m.add(points, prism(4, 2), color, pos, (0, 0, angle))


def shell(m, slices, color):
    # Each transverse ring has a flat sill, clipped corners and a shallow crown.
    points = []
    for x, w, floor, roof, toe, shoulder in slices:
        points.extend((x, y, z) for y, z in (
            (-w + toe, floor), (w - toe, floor), (w, floor + toe),
            (w, roof - shoulder), (w - shoulder, roof), (-w + shoulder, roof),
            (-w, roof - shoulder), (-w, floor + toe)))
    m.add(points, prism(8, len(slices)), color)


def tracks(m):
    # A flush crossing supports road traffic between the rails and along both
    # outer shoulders. The rail heads stand two millimetres above the paving.
    slab(m, (0, 0, .082), (10, 3.08, .164), 'trainSill')
    for s in (-1, 1):
        y = s*HALF_GAUGE
        slab(m, (0, y, .188), (10, .202, .048), 'trainShadow')
        slab(m, (0, y, .207), (10, .144, .026), 'trainHead')
    for x in (-3.75, -1.25, 1.25, 3.75):
        slab(m, (x, 0, .191), (2.5, 2.17, .054), 'trainSill')
        for s in (-1, 1):
            slab(m, (x, s*1.406, .191), (2.5, .268, .054), 'trainSteel')
            slab(m, (x, s*1.406, .217), (.154, .102, .004), 'trainHead')


def running_gear(m):
    # Rotationally symmetric treads are enclosed by a pair of fixed fairings.
    # Each axle is centred over both rail heads without an animated wheel texture.
    m.box((0, 0, .848), (8.225, 2.288, .408), 'trainShadow', .092)
    for d in (-1, 1):
        x = d*2.87
        m.box((x, 0, .623), (2.316, 1.944, .434), 'trainSteel', .074)
        for k in (-1, 1):
            a = x+k*.663
            m.rod((a, -1.16, .394), (a, 1.16, .394), .112, 'trainShadow', n=8)
            for s in (-1, 1):
                m.rod((a, s*1.074, .394), (a, s*1.287, .394), .394, 'trainSteel', n=20)
        for s in (-1, 1):
            m.box((x, s*1.317, .596), (2.391, .174, .584), 'trainShadow', .076)
            m.box((x, s*1.415, .637), (2.084, .079, .295), 'trainSteel', .032)
            for k in (-1, 1):
                a = x+k*.663
                m.rod((a, s*1.355, .464), (a, s*1.488, .464), .181, 'trainSteel', n=8)
                m.rod((a, s*1.472, .464), (a, s*1.504, .464), .088, 'trainShadow', n=8)
    for s in (-1, 1):
        m.box((0, s*1.132, .646), (2.709, .408, .563), 'trainSteel', .048)
        for k in range(-2, 3):
            slab(m, (k*.426, s*1.345, .604), (.155, .029, .217), 'trainShadow')


def doors(m, x, side):
    s = side
    m.box((x, s*1.552, 1.986), (1.372, .058, 2.22), 'trainShadow', .019)
    for k in (-1, 1):
        u = x+k*.319
        slab(m, (u, s*1.589, 1.967), (.614, .028, 2.104), 'trainOchre')
        m.box((u, s*1.604, 2.344), (.477, .034, .917), 'trainShadow', .015)
        slab(m, (u, s*1.627, 2.438), (.397, .014, .608), 'trainWindow')
        slab(m, (u, s*1.628, 2.717), (.397, .018, .069), 'trainSky')
        slab(m, (u, s*1.609, 1.118), (.548, .024, .094), 'trainCream')
    slab(m, (x, s*1.531, .904), (1.429, .214, .1), 'trainSteel')


def window(m, x, width, side, warm):
    s = side
    m.box((x, s*1.568, 2.287), (width, .071, .9), 'trainWindow', .03)
    slab(m, (x, s*1.609, 2.559), (width-.043, .021, .21),
         'trainCream' if warm else 'trainSky')
    slab(m, (x, s*1.611, 1.926), (width-.11, .024, .051), 'trainSteel')


def join(m, sign):
    # Bellows terminate at the coupling plane. A narrow steel band caps each end.
    d = sign
    m.box((d*4.797, 0, 1.963), (.406, 2.502, 2.404), 'trainShadow', .083)
    for x in (4.733, 4.834, 4.936):
        m.box((x*d, 0, 1.998), (.048, 2.569, 2.448), 'trainSteel', .016)
    m.box((d*4.601, 0, 2.037), (.124, 2.927, 2.692), 'trainSteel', .049)


def roof(m, x, passenger):
    # A run of glazed clerestory panels and a ventilated equipment hood.
    m.box((x, 0, 3.377), (3.261, 1.61, .173), 'trainSteel', .067, taper=.94)
    count = 4 if passenger else 7
    pitch = 3.075/count
    for i in range(count):
        u = x+(i-(count-1)*.5)*pitch
        if passenger:
            m.box((u, 0, 3.454), (pitch-.088, 1.414, .103), 'trainWindow', .043)
            slab(m, (u, .513, 3.51), (pitch-.151, .185, .017), 'trainSky')
        else:
            slab(m, (u, 0, 3.467), (pitch-.128, 1.28, .047), 'trainShadow')
            slab(m, (u-.108, 0, 3.495), (.071, 1.29, .026), 'trainIce')


def wing(m, x):
    # Bilateral flying egret stamped on the roof. The open V reads in plan view.
    for s in (-1, 1):
        outline = ((.632, 0), (.026, .448), (-.793, .967),
                   (-.416, .266), (-.15, 0))
        edge = [(x+a, b*s) for a, b in (outline if s > 0 else reversed(outline))]
        m.add([(a, b, z) for z in (3.334, 3.388) for a, b in edge],
              prism(len(edge), 2), 'trainOchre')


def car(m):
    lead, tail = m.part == 'Cab', m.part == 'Tail'
    rear = -4.96 if tail else -4.624
    end = 1.826 if lead else 4.624
    running_gear(m)
    # The cab tapers from the passenger saloon into an overhanging prow.
    hull = [(x, 1.552, .756, 3.365, .228, .296) for x in (rear, end)]
    if lead:
        hull += [(2.82, 1.522, .749, 3.19, .22, .279),
                 (4.29, 1.39, .739, 2.263, .183, .216),
                 (4.891, 1.013, .943, 1.943, .149, .162),
                 (5, .646, 1.064, 1.746, .112, .132)]
    shell(m, hull, 'trainIce')
    belt = [(x, 1.573, 1.729, 2.882, .066, .086) for x in (rear+.08, end)]
    if lead:
        belt += [(2.656, 1.567, 1.72, 2.903, .067, .091),
                 (3.94, 1.457, 1.74, 2.255, .054, .097)]
    shell(m, belt, 'trainShadow')
    length, mid = end-rear, (end+rear)*.5
    if not tail:
        join(m, -1)
    if not lead:
        join(m, 1)
    for s in (-1, 1):
        slab(m, (mid, s*1.547, 1.554), (length-.123, .037, .137), 'trainOchre')
        slab(m, (mid, s*1.536, 1.037), (length-.084, .074, .217), 'trainSteel')
        slab(m, (mid, s*1.061, 3.366), (length-.318, .094, .045), 'trainSteel')
        if lead:
            doors(m, -3.565, s)
            for i in range(4):
                window(m, -2.227+i*1.086, .953, s, i in (0, 3))
            window(m, 2.027, 1.027, s, False)
        else:
            for i in range(5):
                window(m, -2.15+i*1.075, .948, s, (i % 2 == 0) == tail)
            for x in (-3.527, 3.527):
                doors(m, x, s)
    if lead:
        # Swept visor and paired amber markers, with a narrow centre post.
        shell(m, [(1.726, 1.014, 3.192, 3.382, .045, .081),
                  (2.68, 1.327, 2.784, 3.272, .082, .122),
                  (3.951, 1.282, 2.234, 2.557, .079, .096),
                  (4.423, 1.122, 2.035, 2.237, .05, .067)], 'trainShadow')
        for s in (-1, 1):
            m.box((3.349, s*.61, 2.916), (1.574, 1.075, .118),
                  'trainWindow', .048, (0, .52, 0))
            m.box((2.795, s*.61, 3.274), (.198, 1.007, .052),
                  'trainSky', .019, (0, .52, 0))
            m.box((4.63, s*1.209, 1.71), (.75, .116, .361), 'trainShadow', .047,
                  (0, .042, -s*.563))
            m.box((4.674, s*1.276, 1.726), (.565, .078, .174), 'trainCream', .027,
                  (0, .042, -s*.563))
            m.box((3.082, s*1.508, 1.548), (2.397, .055, .138),
                  'trainOchre', .022, (0, .014, -s*.085))
        roof(m, -2.518, False)
        wing(m, .538)
    else:
        roof(m, -2.025, not tail)
        roof(m, 2.025, True)
        if tail:
            m.box((-4.958, 0, 2.269), (.071, 2.789, 1.23), 'trainShadow', .025)
            m.box((-4.988, 0, 2.274), (.024, 1.951, .822), 'trainWindow', .009)
            for s in (-1, 1):
                slab(m, (-4.996, s*1.168, 2.284), (.008, .151, .759), 'trainTail')
                slab(m, (-4.974, s*.821, 1.26), (.042, .878, .208), 'trainOchre')


def train():
    m = Model('BAY_Train_Mesh')
    m.sockets = PIVOTS.copy()
    for part, pivot in PIVOTS.items():
        m.part = part
        if part == 'Rails':
            tracks(m)
        else:
            car(m)
        points = m.parts[part][0]
        assert max(abs(p.x) for p in points) <= 500.01, part
        assert max(abs(p.y) for p in points) <= 165, part
        assert abs(min(p.z for p in points)) < .001, part
        assert max(p.z for p in points) <= 355, part
        for v in points:
            v += export_realm.cm(pivot)
    return m


if __name__ == '__main__':
    export_realm.reset()
    model = train()
    out = export_realm.OUT/FOLDER
    out.mkdir(exist_ok=True)
    sources = export_realm.create(model, True)
    export_realm.helper_objects(model)
    export_realm.bpy.context.view_layer.update()
    costs = {o.name: len(o.data.loop_triangles) for o in sources}
    sizes = {o.name: [round(v, 3) for v in o.dimensions] for o in sources}
    slots = {o.name: len(o.data.materials) for o in sources}
    vertices = [v for vs, _, _ in model.parts.values() for v in vs]
    size = [round(max(v[i] for v in vertices)-min(v[i] for v in vertices), 3) for i in range(3)]
    blend = model.key+'.blend'
    export_realm.bpy.ops.wm.save_as_mainfile(filepath=str(out/blend), compress=True)
    export_realm.reset()
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Train_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Train_',
                     {k: PIVOTS[k] for k in ('Coach', 'Tail')} if name == 'Cab' else None)
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='cars on rail heads, track at ground centre',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 PartSizeCm=sizes, PartMaterials=slots, Triangles=sum(costs.values()),
                 PartTriangles=costs, Collision=[], Bones=[], LOD=[1., .52, .23],
                 ReferenceOnly=True, TrackLengthCm=100*LENGTH, RailCenterSpacingCm=200*HALF_GAUGE,
                 RailTopCm=100*RAIL_TOP, CabSocketsCm=dict(Coach=[-1000, 0, 0], Tail=[-2000, 0, 0]),
                 StationCenterUEcm=[-10500, 0, 0], StationYawDeg=90,
                 License='Original Garden of Realms project geometry')
    (out/'BayTrain.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
