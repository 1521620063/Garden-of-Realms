"""BAY warm sandstone quay and matte copper coin. Original project geometry.

Place Paving and Inlay at (0, +/-6000, 0) UE cm. Both models have zero pivot.
The landscape and route query bodies stay in the level. No new collision.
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

FOLDER = 'BayPlaza'
PAINT = dict(plazaSand='C9AD8D', plazaSun='D0B797', plazaOchre='B99A7C',
             plazaGrout='9C8774', plazaPale='D8BE9B', plazaCopper='A96D4F',
             plazaWorn='BF8962', plazaPatina='80796C')
PALETTE.update(PAINT)
PIVOTS = dict(Paving=(0, 0, 0), Inlay=(0, 0, 0))


def course(m, inner, outer, low, high, count, steps, colors, joint=.035, shift=0):
    """A course of individually jointed wedge stones with a softly worn edge."""
    for index in range(count):
        start = tau*(index+shift)/count
        end = start+tau/count
        points = []
        for z, inset in ((low, 0), (high-.008, 0), (high, .012)):
            for r, reverse in ((outer-inset, False), (inner+inset, True)):
                gap = (joint*.5+inset)/r
                for k in range(steps+1):
                    t = (steps-k if reverse else k)/steps
                    a = start+gap+(end-start-2*gap)*t
                    points.append((r*cos(a), r*sin(a), z))
        m.add(points, prism(2*(steps+1), 3), colors[index % len(colors)])


def paving(m):
    m.part = 'Paving'
    # Keep the outside diameter exact and ease the approach to the road at the
    # perimeter. The hidden bearing surface closes all the radial paving joints.
    m.rod((0, 0, 0), (0, 0, .184), 20, 'plazaGrout', 20, 120)
    m.rod((0, 0, .179), (0, 0, .227), 20, 'plazaOchre', 19.87, 120)
    m.rod((0, 0, .221), (0, 0, .246), 18.801, 'plazaGrout', 18.791, 120)
    tiles = ('plazaSand', 'plazaSun', 'plazaSand', 'plazaSand', 'plazaOchre', 'plazaSun')
    course(m, 18.808, 19.866, .224, .25, 60, 2, ('plazaOchre', 'plazaSand', 'plazaOchre'))
    course(m, 18.371, 18.763, .241, .272, 48, 3, ('plazaPale',), shift=.5)
    course(m, 15.823, 18.315, .239, .28, 48, 3, tiles)
    course(m, 13.278, 15.758, .239, .28, 40, 3, tiles[::-1], shift=.5)
    course(m, 11.067, 13.216, .239, .28, 36, 4, tiles, shift=.25)
    m.rod((0, 0, .242), (0, 0, .281), 11, 'plazaGrout', n=120)
    m.rod((0, 0, .278), (0, 0, .312), 10, 'plazaGrout', n=120)
    course(m, 8.953, 9.974, .303, .34, 36, 4, ('plazaOchre', 'plazaSand'), shift=.5)
    course(m, 4.208, 8.913, .303, .34, 24, 5, ('plazaSun', 'plazaSand'), shift=.5)
    m.rod((0, 0, .306), (0, 0, .349), 4.20, 'plazaPatina', n=72)
    m.rod((0, 0, .341), (0, 0, .362), 3.629, 'plazaSand', n=72)


def relief(m, angle, outline, z0, z1, material):
    base = [(u, v, h) for h in (z0, z1) for u, v in outline]
    m.add(base, prism(len(outline), 2), material, rot=(0, 0, angle))


def coin(m):
    m.part = 'Inlay'
    # The coin stops 9 m short of the perimeter. Muted copper is opaque and
    # non-emissive to keep it distinct from the two changing underpass signals.
    course(m, 10.824, 10.986, .273, .31, 24, 5, ('plazaWorn',))
    course(m, 10.236, 10.779, .273, .314, 48, 3, ('plazaCopper', 'plazaWorn'), shift=.5)
    course(m, 10.051, 10.192, .273, .31, 24, 5, ('plazaCopper',))
    course(m, 3.689, 4.183, .331, .38, 24, 3, ('plazaWorn', 'plazaCopper'))
    course(m, 2.849, 3.028, .351, .377, 12, 6, ('plazaCopper',))
    # Twelve blunt rays and interleaved small paired rivets. No arrows or labels.
    for i in range(12):
        a = tau*i/12
        relief(m, a, ((4.975, -.25), (5.16, -.425), (7.668, -.425),
                      (8.525, -.193), (8.525, .193), (7.668, .425),
                      (5.16, .425), (4.975, .25)), .329, .369, 'plazaCopper')
        relief(m, a, ((5.283, -.092), (7.632, -.092), (8.123, 0),
                      (7.632, .092), (5.283, .092)), .365, .38, 'plazaWorn')
        mid = a+tau/24
        for distance, r in ((5.754, .115), (6.182, .173)):
            x, y = distance*cos(mid), distance*sin(mid)
            m.rod((x, y, .331), (x, y, .365), r, 'plazaWorn', r*.9, 8)
    # Square opening of an old coin, filled flush with cut stone.
    relief(m, 0, ((-1.617, -1.617), (1.617, -1.617),
                  (1.617, 1.617), (-1.617, 1.617)), .351, .371, 'plazaCopper')
    relief(m, 0, ((-1.233, -1.233), (1.233, -1.233),
                  (1.233, 1.233), (-1.233, 1.233)), .368, .378, 'plazaPale')


def plaza():
    model = Model('BAY_Plaza_Mesh')
    model.sockets = PIVOTS.copy()
    paving(model)
    coin(model)
    return model


if __name__ == '__main__':
    model = plaza()
    out = export_realm.OUT/FOLDER
    out.mkdir(exist_ok=True)
    export_realm.reset()
    # This ground medallion is intentionally shallower than the height threshold
    # used by the general whole-model helper. Do not rescale it.
    sources = export_realm.create(model, True)
    export_realm.helper_objects(model)
    costs = {o.name: len(o.data.loop_triangles) for o in sources}
    verts = [v for vs, _, _ in model.parts.values() for v in vs]
    size = [round(max(v[i] for v in verts)-min(v[i] for v in verts), 3) for i in range(3)]
    assert size == [4000., 4000., 38.]
    blend = model.key+'.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(out/blend), compress=True)
    export_realm.reset()
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Plaza_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Plaza_',
                     model.sockets if name == 'Paving' else None)
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='common ground centre of the quay circle',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 Triangles=sum(costs.values()), PartTriangles=costs, Collision=[], Bones=[],
                 LOD=[1., .52, .23], OriginUEcm=((0, -6000, 0), (0, 6000, 0)),
                 RadiusCm=2000, RayCount=12, ReferenceOnly=True,
                 License='Original Garden of Realms project geometry')
    (out/'BayPlaza.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
