"""BAY southern ridge, in metres. Blender +Y maps to UE -Y.

Place Road, Rock, Rails and Beacons at UE (-19500, 0, 0) cm, identity rotation
and scale. The full mesh is for inspection only. No gameplay collisions.
"""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayRidge'
PAINT = dict(ridgeRoad='9DA8A6', ridgeWear='A5AEAC', ridgeGrout='859593',
             ridgeCurb='BDBEB1', ridgeGneiss='637482', ridgeBlue='536578',
             ridgeSlate='788895', ridgeVein='909D9F', ridgeShade='435768',
             ridgePine='406856', ridgeSage='789565', ridgeNeedle='508063',
             ridgeIron='364957', ridgeEnamel='438378', ridgeBrass='BD8C54',
             ridgeLamp='FFCC74')
PALETTE.update(PAINT)
PIVOTS = dict.fromkeys(('Road', 'Rock', 'Rails', 'Beacons'), (0, 0, 0))
OUTCROPS = ((-10, 9, 3.4, 3.20), (-11, 19, 4.4, 2.75),
            (12, 11, 4.0, 2.30), (11, 23, 3.0, 1.85))


def grade(y):
    return 4-max(0, abs(y)-14)*(4/14)


def slab(m, x0, x1, y0, y1, top, base, color, foundation=False):
    # Winding follows +Z. Every perimeter vertex at a grade break is shared in
    # position by the next panel. The piers below the road keep a level footing.
    points = [(x, y, base if foundation and layer == 0 else grade(y)+z)
              for layer, z in enumerate((base, top))
              for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    m.add(points, prism(4, 2), color)


def road(m):
    m.part = 'Road'
    for y in range(-28, 28, 2):
        # One continuous travel plane. Tonal joints have no lip or overlaid faces.
        slab(m, -7, 7, y, y+2, -.163, -2, 'ridgeBlue' if y % 6 else 'ridgeGneiss', True)
        slab(m, -7, 7, y, y+2, -.057, -.163, 'ridgeShade')
        for s in (-1, 1):
            for a, b, shade in ((0, 3.08, 'ridgeRoad'), (3.08, 5.93, 'ridgeWear'),
                                (5.93, 6.12, 'ridgeGrout'), (6.12, 7, 'ridgeCurb')):
                x0, x1 = sorted((a*s, b*s))
                if a >= 5.93:
                    slab(m, x0, x1, y, y+1.959, 0, -.057, shade)
                    slab(m, x0, x1, y+1.959, y+2, 0, -.057, 'ridgeGrout')
                elif (y+int(a)+s) % 4 == 1:
                    slab(m, x0, x1, y, y+1.973, 0, -.057, shade)
                    slab(m, x0, x1, y+1.973, y+2, 0, -.057, 'ridgeGrout')
                else:
                    slab(m, x0, x1, y, y+2, 0, -.057, shade)


def ledge(m, x, y, r, bottom, top, taper, phase, shade, cap=False):
    # Broken strata are clipped to the vertical edge of the pass. Nothing from
    # this group enters the 14 m road prism, even at the ends of either slope.
    side = 1 if x > 0 else -1
    points = []
    for level, radius in ((0, r), (1, r*taper)):
        for i in range(9):
            a = tau*i/9+phase
            u = radius*(.957+.081*cos(5*a+phase))*cos(a)
            v = radius*(.89+.058*sin(3*a))*sin(a)
            z = top if level else bottom
            dz = (.166*sin(2*a+phase)+.073*cos(3*a))*min(1, r*.51)
            if cap:
                dz *= .15
            points.append((side*max(7.007, abs(x)+side*u), y+v, z+dz))
    m.add(points, prism(9, 2), shade)


def rock(m):
    m.part = 'Rock'
    for side in (-1, 1):
        # Narrow folded bands butt directly against the road's dressed stone.
        for j in range(14):
            y = -28+4*j
            end = y+4
            for a, b in ((y, y+2), (y+2, end)):
                shoulder = side*(7.65+.397*sin(j*4.43+side))
                x0, x1 = sorted((side*7.001, shoulder))
                slab(m, x0, x1, a, b, -.276, -2, 'ridgeSlate' if j % 2 else 'ridgeGneiss', True)
                slab(m, x0, x1, a, b, -.258, -.352, 'ridgePine' if j % 3 else 'ridgeVein')
        for i, (x, dist, r, z) in enumerate(OUTCROPS):
            y = side*dist
            f = (i+1)*.413+.279*side
            strata = ((-2.2, z-2.16, 1.026, 'ridgeShade'),
                      (z-2.35, z-1.488, 1, 'ridgeBlue'),
                      (z-1.603, z-1.292, .953, 'ridgeVein'),
                      (z-1.464, z-.542, .988, 'ridgeGneiss'),
                      (z-.686, z-.299, .874, 'ridgeSlate'),
                      (z-.408, z, .787, 'ridgeBlue'))
            for k, (bottom, top, scale, shade) in enumerate(strata):
                ledge(m, x, y, r*scale, bottom, top, .895, f+.079*k, shade)
            # Moss pads and short wind-pruned pines. Low enough to keep the
            # foreground from obscuring units at the normal 55 degree camera.
            ledge(m, x, y, r*.601, z-.274, z+.018, .85, f+.282, 'ridgePine')
            for t in (-1, 1):
                px, py = x+.198*r*t, y+side*r*(.088-.139*t)
                h = (.683+.28*sin(i+side+1.81*t))*(1.28 if x > 0 else .967)
                ledge(m, px, py, .719, z-.162, z+.044, .89, f+t, 'ridgeSage', True)
                m.rod((px, py, z-.038), (px, py, z+.74*h), .064, 'ridgeShade', .039, 6)
                for a, b, radius, hue in ((.112, .717, .432, 'ridgePine'),
                                          (.371, .891, .343, 'ridgeNeedle'),
                                          (.596, 1.17, .253, 'ridgePine')):
                    m.rod((px, py, z+a*h), (px+.038, py, z+b*h), h*radius, hue, .018, 7)
            for n in range(3):
                a = f+tau*n/3
                px = x+cos(a)*r*.719
                py = y+sin(a)*r*.678
                ledge(m, px, py, r*.293, z-1.518, z-.482+.121*n, .66,
                      f+.214*n, 'ridgeSlate' if n % 2 else 'ridgeGneiss')


def railing(m):
    m.part = 'Rails'
    rod = m.rod
    for side in (-1, 1):
        x = side*6.6
        for y in range(-28, 29, 2):
            low = grade(y)
            if abs(y) not in (12, 26):
                # Plumb posts, even where the rails follow the inclined deck.
                u = y-.162*(1 if y > 0 else -1) if abs(y) == 28 else y
                z = grade(u)
                rod((x, u, z-.096), (x, u, z+.17), .194, 'ridgeIron', .161, 6)
                rod((x, u, z+.163), (x, u, z+.682), .122, 'ridgeEnamel', .094, 6)
                rod((x, u, z+.612), (x, u, z+.742), .14, 'ridgeBrass', .119, 6)
            if y == 28:
                continue
            high = grade(y+2)
            for height, radius, mat in ((.26, .049, 'ridgeEnamel'), (.632, .077, 'ridgeIron')):
                rod((x, y, low+height), (x, y+2, high+height), radius, mat, n=6)
            if y % 4:
                rod((x, y+.098, low+.286), (x, y+1.902, high+.621),
                    .042, 'ridgeIron', n=5)


def lantern(m, x, y):
    m.part = 'Beacons'
    z = grade(y)
    rod = m.rod

    def band(low, high, lower, upper, mat):
        rod((x, y, z+low), (x, y, z+high), lower, mat, upper, 8)

    band(-.129, .211, .386, .358, 'ridgeIron')
    band(.181, .703, .341, .254, 'ridgeEnamel')
    band(.633, .751, .29, .281, 'ridgeBrass')
    band(.728, 1.742, .202, .157, 'ridgeIron')
    band(1.697, 1.891, .194, .39, 'ridgeEnamel')
    band(1.854, 1.99, .421, .384, 'ridgeBrass')
    band(1.952, 2.603, .279, .331, 'ridgeLamp')
    for i in range(4):
        a = tau*(i+.5)/4
        rod((x+.31*cos(a), y+.31*sin(a), z+1.923),
            (x+.377*cos(a), y+.377*sin(a), z+2.657), .038, 'ridgeIron', n=5)
    band(2.571, 2.674, .486, .448, 'ridgeIron')
    band(2.654, 2.929, .443, .116, 'ridgeEnamel')
    band(2.896, 3.053, .117, .061, 'ridgeBrass')


def ridge():
    m = Model('BAY_Ridge_Mesh')
    m.sockets = PIVOTS.copy()
    road(m)
    rock(m)
    railing(m)
    for x in (-6.6, 6.6):
        for y in (-26, -12, 12, 26):
            lantern(m, x, y)
    return m


if __name__ == '__main__':
    model = ridge()
    out = export_realm.OUT/FOLDER
    out.mkdir(exist_ok=True)
    export_realm.reset()
    # The working road datum is Z=0. Keep the submerged footing below it rather
    # than recentering the source so all four parts retain their shared origin.
    sources = export_realm.create(model, True)
    export_realm.helper_objects(model)
    # Steady warm glass in the source scene. UE assigns this named material
    # during import independently of the FBX shader.
    glass = bpy.data.materials['ridgeLamp']
    bsdf = glass.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Emission Color'].default_value = glass.diffuse_color
    bsdf.inputs['Emission Strength'].default_value = .5
    costs = {o.name: len(o.data.loop_triangles) for o in sources}
    vertices = [v for vs, _, _ in model.parts.values() for v in vs]
    size = [round(max(v[i] for v in vertices)-min(v[i] for v in vertices), 3) for i in range(3)]
    blend = model.key+'.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(out/blend), compress=True)
    export_realm.reset()
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Ridge_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Ridge_',
                     model.sockets if name == 'Road' else None)
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='common ground datum on ridge centre line',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 Triangles=sum(costs.values()), PartTriangles=costs, Collision=[], Bones=[],
                 LOD=[1., .52, .23], OriginUEcm=(-19500, 0, 0), RoadWidthCm=1400,
                 CrestHeightCm=400, CrestLengthCm=2800, BeaconCount=8,
                 ReferenceOnly=True, License='Original Garden of Realms project geometry')
    (out/'BayRidge.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
