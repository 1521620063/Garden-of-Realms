"""BAY permanent salt crossing. Run in background Blender, factory startup.

World origin UE (12500, 0, 10) cm on BAY_Road. The underlying road stays in
place. Local Blender +Y is UE -Y. No collision and no tide-dependent geometry.
"""
import json
from math import cos, pi, sin
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayCauseway'
PAINT = dict(saltLime='D0CEC0', saltPearl='DAD7CA', saltAsh='C7C6B9',
             saltJoint='B2B3A9', saltCoping='E1DED0', saltPale='E5E2D4',
             saltBed='989E97', saltCopper='33796F', saltVerdigris='6AB3A0',
             saltDepth='254E50', saltBronze='BC905B')
PALETTE.update(PAINT)
PIVOTS = dict(Paving=(0, 0, 0), Edges=(0, 0, 0),
              NorthMarkers=(7.5, 0, 0), SouthMarkers=(-7.5, 0, 0))
ROWS = (-27, -16, -4, 4, 16, 27)


def sett(m, x, y, z, width, length, height, mat, bevel):
    """Octagonal footprint with a single chamfered top and a flat bearing face."""
    w, d = width*.5, length*.5
    verts = []
    for rise, inset in ((0, 0), (height-bevel, 0), (height, bevel)):
        a, b, r = w-inset, d-inset, 2*bevel
        verts.extend((x+u, y+v, z+rise) for u, v in (
            (a, b-r), (a-r, b), (-a+r, b), (-a, b-r),
            (-a, -b+r), (-a+r, -b), (a-r, -b), (a, -b+r)))
    m.add(verts, prism(8, 3), mat)


def deck(m):
    m.part = 'Paving'
    # A single subdued bed beneath staggered limestone courses. No crosswalk,
    # centre-line paint, threshold or permanent marker at the optional rich mine.
    m.box((0, 0, .009), (16, 56, .018), 'saltJoint', .007)
    colors = ('saltLime', 'saltPearl', 'saltLime', 'saltLime', 'saltAsh', 'saltLime')
    for col in range(6):
        x = -5.75+col*2.3
        distances = [-28]+[v+(2 if col % 2 else 0) for v in range(-28, 28, 4)
                            if -28 < v+(2 if col % 2 else 0) < 28]+[28]
        for row, (a, b) in enumerate(zip(distances, distances[1:])):
            tone = colors[(col*2+row*5+row//3) % len(colors)]
            sett(m, x, (a+b)*.5, .013, 2.273, b-a-.032, .027, tone, .011)


def edges(m):
    m.part = 'Edges'
    for s in (-1, 1):
        for i in range(28):
            y = -27+2*i
            sett(m, s*7.509, y, .014, .981, 1.976, .157,
                 'saltCoping' if i % 3 else 'saltPale', .028)
            sett(m, s*6.96, y, .016, .101, 1.984, .043, 'saltBed', .009)
            # Shallow drain slots alternate with interlocking stone shoulders.
            if i % 3 == 1:
                for j in range(3):
                    m.box((s*7.763, y-.222+.222*j, .171), (.267, .078, .011),
                          'saltBed', .004)
        for y in ROWS:
            # A pair of worn bronze straps keys the gauge pedestal into the curb.
            for t in (-1, 1):
                m.box((s*7.508, y+t*.592, .173), (.933, .074, .025), 'saltBronze', .01)


def gauge(m, x, y):
    """Masonry plinth, copper tide scales on two faces and an open split finial."""
    rod, box = m.rod, m.box
    rod((x, y, .131), (x, y, .268), .482, 'saltBed', .454, 8)
    rod((x, y, .245), (x, y, .751), .443, 'saltCoping', .332, 8)
    rod((x, y, .737), (x, y, .819), .398, 'saltBronze', .375, 8)
    rod((x, y, .801), (x, y, 1.027), .356, 'saltCopper', .272, 8)
    box((x, y, 1.454), (.424, .35, .96), 'saltDepth', .049)
    for s in (-1, 1):
        u = x+s*.246
        rod((u, y, .922), (u, y, 1.929), .068, 'saltVerdigris', .047, 7)
        # Both bank-facing panels carry only physical notches. No letters or status lights.
        v = y+s*.186
        for j in range(5):
            width = (.317, .17, .223, .17, .317)[j]
            box((x+(width-.317)*s*.5, v, 1.14+j*.154), (width, .039, .042),
                'saltCoping' if j % 2 == 0 else 'saltVerdigris', .007)
    rod((x, y, 1.868), (x, y, 1.963), .327, 'saltBronze', .368, 8)
    rod((x, y, 1.954), (x, y, 2.058), .412, 'saltCopper', .388, 8)
    # Raised wave crests curl outboard. The gap down the middle remains open.
    for s in (-1, 1):
        p = (x+s*.081, y, 2.013)
        for i in range(4):
            angle = (i+1)*pi/8
            q = (x+s*(.077+.311*sin(angle)), y, 2.025+.374*(1-cos(angle)))
            rod(p, q, .094-i*.011, 'saltVerdigris', .087-i*.014, 7)
            p = q
        rod(p, (x+s*.324, y, 2.536), .048, 'saltCopper', .019, 6)
    rod((x, y, 2.032), (x, y, 2.252), .112, 'saltBronze', .091, 6)
    rod((x, y, 2.221), (x, y, 2.426), .151, 'saltCopper', .022, 5)


def causeway():
    m = Model('BAY_Causeway_Mesh')
    m.sockets = PIVOTS.copy()
    deck(m)
    edges(m)
    for s, side in ((1, 'North'), (-1, 'South')):
        for i, y in enumerate(ROWS, 1):
            m.part = f'{side}Gauge{i}'
            m.sockets[m.part] = (7.5*s, -y, 0)
            gauge(m, 7.5*s, -y)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Environment/Bay', causeway)
    model = causeway()
    for name, pivot in PIVOTS.items():
        groups = [name]
        if name.endswith('Markers'):
            side = name.removesuffix('Markers')
            groups = [f'{side}Gauge{i}' for i in range(1, 7)]
        export_realm.reset()
        export_piece(model, name, groups, pivot, FOLDER, 'BAY_Causeway_',
                     model.sockets if name == 'Paving' else None)
    entry.update(Pivots=PIVOTS, Palette=PAINT, OriginUEcm=(12500, 0, 10),
                 Pivot='centre of the permanent crossing at existing road level',
                 Surface='existing BAY_Road', Collision=[], MarkerCount=12)
    (export_realm.OUT/'BayCauseway.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
