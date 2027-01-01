"""BAY old-road tide shutters, in metres. Export from a background Blender.

Frame is ground-centred. Fit any one face at (0,0,120) cm, rotate on its local
Y axle. The inspection spread lays out all three states without overlapping.
It does not contain the existing span lamp or change any of its materials.
"""
import json
from math import hypot
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayShutter'
AXLE = 1.2
PIVOTS = dict(Frame=(0, 0, 0), Stop=(-2.66, 0, AXLE), Warn=(2.66, 0, AXLE), Go=(0, 0, AXLE))
PAINT = dict(tideBoardIron='35536B', tideBoardShadow='172A3A', tideBoardSteel='7593A2',
             tideBoardBrass='CF9959', tideBoardEnamel='102339', tideBoardRim='FBF9E8',
             tideBoardClay='AA392D', tideBoardSand='FFBD44', tideBoardMint='54F498')
PALETTE.update(PAINT)


def bracket(m):
    # Shallow drain pan. The swept disc of a blade clears the pan and both sills.
    m.box((0, 0, .034), (2.3, 2.3, .068), 'tideBoardIron', .027)
    m.box((0, 0, .067), (2.174, 2.104, .036), 'tideBoardShadow', .013)
    for s in (-1, 1):
        m.box((s*1.105, 0, .127), (.09, 2.265, .174), 'tideBoardSteel', .019)
        m.box((0, s*1.064, .118), (2.18, .164, .156), 'tideBoardIron', .028)
        # Two tapered cheek plates, each with a through pin and a bronze bushing.
        m.box((0, s*1.064, .694), (.698, .166, 1.178), 'tideBoardIron', .032, taper=.504)
        m.box((0, s*1.094, .605), (.458, .104, .878), 'tideBoardSteel', .014, taper=.521)
        m.box((0, s*1.061, .232), (.841, .177, .169), 'tideBoardShadow', .032)
        for y0, y1, r, color, n in ((.984, 1.121, .204, 'tideBoardIron', 12),
                                     (.964, 1.139, .146, 'tideBoardBrass', 12),
                                     (.962, 1.15, .079, 'tideBoardSteel', 8)):
            m.rod((0, s*y0, AXLE), (0, s*y1, AXLE), r, color, n=n)
        for k in (-1, 1):
            m.box((k*.928, s*1.063, .203), (.296, .166, .076), 'tideBoardSteel', .015)
            m.rod((k*.926, s*1.063, .224), (k*.926, s*1.063, .265), .051,
                  'tideBoardBrass', n=6)
            for j in range(4):
                m.box((k*(.213+j*.201), s*.763, .086), (.079, .361, .037),
                      'tideBoardIron', .009)


def stamp(m, polygon, z, height, material):
    m.add([(x, y, h) for h in (z, z+height) for x, y in polygon],
          prism(len(polygon), 2), material)


def blade(m):
    # The lipped dark back and the pressed enamel face straddle the local Y axle.
    m.box((0, 0, -.011), (2.08, 1.92, .119), 'tideBoardIron', .043)
    m.box((0, 0, -.059), (1.931, 1.794, .05), 'tideBoardShadow', .018)
    m.box((0, 0, .045), (2.026, 1.864, .048), 'tideBoardRim', .018)
    m.box((0, 0, .061), (1.879, 1.717, .041), 'tideBoardEnamel', .016)
    for s in (-1, 1):
        m.box((s*.657, 0, -.084), (.076, 1.694, .041), 'tideBoardSteel', .013)
        for t in (-1, 1):
            m.rod((s*.853, t*.773, .073), (s*.853, t*.773, .091), .032,
                  'tideBoardSteel', n=6)
    if m.part == 'Stop':
        # Local X is horizontal on the screen at either bank after the root yaw.
        m.box((0, 0, .086), (1.766, .687, .024), 'tideBoardClay', .009)
        m.box((0, 0, .099), (1.624, .493, .028), 'tideBoardRim', .011)
    elif m.part == 'Warn':
        # A narrow waist between two broad cups survives a greyscale reduction.
        outline = ((-.681, -.649), (.681, -.649), (.681, -.532), (.119, -.037),
                   (.119, .037), (.681, .532), (.681, .649), (-.681, .649),
                   (-.681, .532), (-.119, .037), (-.119, -.037), (-.681, -.532))
        stamp(m, outline, .077, .036, 'tideBoardSand')
        for s in (-1, 1):
            m.box((0, s*.68, .091), (1.488, .134, .033), 'tideBoardRim', .01)
    else:
        arrow = ((-.824, -.258), (.015, -.258), (.015, -.713), (.862, 0),
                 (.015, .713), (.015, .258), (-.824, .258))
        stamp(m, arrow, .077, .036, 'tideBoardMint')


def shutter():
    m = Model('BAY_Shutter_Mesh')
    m.sockets = PIVOTS.copy()
    for part, pivot in PIVOTS.items():
        m.part = part
        if part == 'Frame':
            bracket(m)
        else:
            blade(m)
            vs = m.parts[part][0]
            assert max(hypot(v.x, v.z) for v in vs) < 105
            assert max(abs(v.y) for v in vs) <= 96.001
        for v in m.parts[part][0]:
            v += export_realm.cm(pivot)
    return m


if __name__ == '__main__':
    export_realm.reset()
    model = shutter()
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
    export_piece(model, 'Mesh', list(PIVOTS), (0, 0, 0), FOLDER, 'BAY_Shutter_', model.sockets)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'BAY_Shutter_')
    entry = dict(MeshKey=model.key, Source=blend, Folder='Environment/Bay', Scale=100,
                 Forward='+X', Up='+Z', Pivot='Frame at ground centre, faces on local Y axle',
                 Socket=model.sockets, Pivots=PIVOTS, Palette=PAINT, SizeCm=size,
                 PartSizeCm=sizes, PartMaterials=slots, Triangles=sum(costs.values()),
                 PartTriangles=costs, Collision=[], Bones=[], LOD=[1., .52, .23],
                 ReferenceOnly=True, FaceRelativeCm=[0, 0, 100*AXLE], FaceAxis='Y',
                 FaceRestPitchDeg=0, Arrow='+X', States=['Stop', 'Warn', 'Go'],
                 FrameUEcm=[[-1630, -2925, 0], [-1630, 2925, 0]], FrameYawDeg=[90, -90],
                 License='Original Garden of Realms project geometry')
    (out/'BayShutter.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
