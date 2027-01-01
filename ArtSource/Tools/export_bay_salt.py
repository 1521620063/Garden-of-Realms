"""BAY solar salt pans. Background Blender, centimetre FBX, ground-centred parts.

The combined mesh lays out six samples for review. Each individual mesh is placed
directly on an existing greybox plinth, at the centre of its top face.
"""
import json
from math import cos, pi, sin, tau
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BaySalt'
PAINT = dict(panPond='839DA2', panAqua='87AEAD', panRoad='A6AFAE',
             panPearl='C2C8C1', panAsh='A0B0AC', panGate='507F7C', panWave='9FBAB8')
PALETTE.update(PAINT)
TYPES = ('Pond', 'Aqua', 'Road')
PIVOTS = {zone+kind: (x, (i-1)*16, 0) for zone, x in (('Near', -6.5), ('Outer', 10.5))
          for i, kind in enumerate(TYPES)}
SIZES = {'Near': (20, 15), 'Outer': (12, 11)}


def block(m, x, y, w, d, z0, z1, color, angle=0):
    vertices = [(u*w*.5, v*d*.5, z) for z in (z0, z1)
                for u, v in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    m.add(vertices, prism(4, 2), color, (x, y, 0), (0, 0, angle))


def bloom(m, x, y, radius, angle, color, high):
    # Incomplete polygonal salt rosettes. The darker core is the receding brine.
    sides = 6
    vertices = []
    for z, scale in ((.055, 1), (high, .784)):
        for i in range(sides):
            a = angle+i*tau/sides
            r = radius*scale*(1+.173*sin(i*4.76+angle))
            vertices.append((x+r*cos(a), y+.747*r*sin(a), z))
    m.add(vertices, prism(sides, 2), color)


def current(m, x, y, length, phi, width):
    # A broken glint with tapered ends catches the sun without emissive material.
    points = ((-.5, 0), (-.215, -.81), (.16, -.81), (.5, .7), (.18, .21), (-.242, .37))
    vertices = [(length*u, width*v, z) for z in (.058, .073) for u, v in points]
    m.add(vertices, prism(len(points), 2), 'panWave', (x, y, 0), (0, 0, phi))


def module(m, zone, kind):
    name = zone+kind
    m.part = name
    w, d = SIZES[zone]
    a, b = w*.5-1, d*.5-1
    phase = TYPES.index(kind)
    # Keep the 1 m curb and its tight joints inside the exact instancing bounds.
    block(m, 0, 0, w, d, 0, .038, 'panAsh')
    block(m, 0, 0, w-2, d-2, .034, .06, 'pan'+kind)
    for s in (-1, 1):
        for x, y, u, v in ((0, s*(b+.5), w, 1), (s*(a+.5), 0, 1, d-2)):
            count = max(2, round(max(u, v)/3.6))
            for j in range(count):
                delta = (j+.5)/count-.5
                dx, dy = (delta*u, 0) if u > v else (0, delta*v)
                block(m, x+dx, y+dy, u/count-.037 if u > v else u,
                      v/count-.037 if v > u else v, .031, .093, 'panPearl')
        # Weathered half-buried salt crust, concentrated along opposing shores.
        for j in range(5 if zone == 'Near' else 4):
            t = j+.307*phase+.541*s
            x = s*(a-.398-.188*cos(t*2.96))
            y = s*(b-.72-.719*j)
            bloom(m, x, y, .297+.075*sin(t*3.647), t, 'panPearl', .101)
            bloom(m, x-.482*s, y+.218*s, .149+.046*cos(t*4.112), t+.521, 'panAsh', .083)
        # Short sill and green bronze slats, identical height on both banks.
        x, y = s*(a+.5), s*b*(.53-.411*phase)
        block(m, x, y, .929, 1.581, .084, .104, 'panGate')
        for j in (-1, 0, 1):
            block(m, x, y+j*.417, .772, .176, .101, .132, 'panAsh')
        for t in (-1, 1):
            block(m, x+t*.397, y, .101, 1.386, .102, .146, 'panGate')
    # Vary the rhythm of surface marks between water, brine and the dry silver bed.
    if kind == 'Road':
        for s in (-1, 1):
            for i in range(4):
                x = s*a*(.32+.106*i)
                y = s*b*(.524-.031*i)
                bloom(m, x, y, .353-.041*i, .2+i*.711, 'panPearl', .078+.004*i)
                bloom(m, x+.269*s, y-.316*s, .157, .5+i*.962, 'panAsh', .086)
    else:
        for s in (-1, 1):
            for i in range(5 if phase else 3):
                x = s*a*(.348+.135*cos(i*2.157))
                y = s*(b*.31+i*.372)
                current(m, x, y, a*(.5-.05*i), s*(.042+.081*phase), .05+.009*i)
    # Only the inspection grid contains this offset. export_piece subtracts it.
    px, py, _ = PIVOTS[name]
    for v in m.parts[name][0]:
        v.x += px*100
        v.y += py*100


def salt():
    m = Model('BAY_Salt_Mesh')
    m.sockets = PIVOTS.copy()
    for zone in SIZES:
        for kind in TYPES:
            module(m, zone, kind)
    return m


if __name__ == '__main__':
    model = salt()
    out = export_realm.OUT/FOLDER
    out.mkdir(exist_ok=True)
    export_realm.reset()
    # The general whole-model helper assumes a height above one metre. Keep the
    # thin reference sheet at its true thickness and use the same FBX exporter.
    sources = export_realm.create(model, True)
    export_realm.helper_objects(model)
    costs = {o.name: len(o.data.loop_triangles) for o in sources}
    vertices = [v for vs, _, _ in model.parts.values() for v in vs]
    size = [round(max(v[i] for v in vertices)-min(v[i] for v in vertices), 3) for i in range(3)]
    assert min(v.z for v in vertices) == 0 and size[2] <= 16
    blend = model.key+'.blend'
    export_realm.bpy.ops.wm.save_as_mainfile(filepath=str(out/blend), compress=True)
    export_realm.reset()
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Salt_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Salt_')
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='individual pan centre at plinth top',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 Triangles=sum(costs.values()), PartTriangles=costs, Collision=[], Bones=[],
                 LOD=[1., .52, .23], PanSizeM=SIZES, PlacementUEcm=dict(Near=8, Outer=13),
                 ReferenceOnly=True, License='Original Garden of Realms project geometry')
    (out/'BaySalt.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
