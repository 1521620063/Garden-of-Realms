"""ARC_B10 and ARC_B11. Metres, -Y faces the outbound lane."""
import json
from math import cos, sin, pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_arcane_industry import ring
from export_arcane_towers import plinth, radial
from export_collector import EXTRA
from export_parts import export_piece
from realm_geometry import Model


def sweep(m, point, start, end, inner, outer, low, high, material, steps=24):
    """Closed profile along an open circular rail or gallery."""
    verts, faces = [], []
    for i in range(steps + 1):
        a = start + (end - start)*i/steps
        for radius, h in [(outer, low), (outer, high), (inner, high), (inner, low)]:
            verts.append(point(a, radius, h))
        if i < steps:
            for j in range(4):
                p, q = i*4+j, i*4+(j+1)%4
                faces.append((p, p+4, q+4, q))
    n = steps*4
    faces.extend([(0, 1, 2, 3), (n+3, n+2, n+1, n)])
    m.add(verts, faces, material)


def beacon():
    m = plinth('ARC_B10_Mesh', 2.91, 1.21)
    hub = (0, 0, 3.62)
    m.sockets = dict(Sensor=(2.12, -.94, 3.62))
    pivots = dict(Base=(0, 0, 0), ArcL=hub, ArcR=hub, Lens=(2.12, -.48, 3.62))
    ring(m, (0, 0, 1.33), 2.01, .18, .16, 'gold')
    m.rod((0, 0, 1.26), (0, 0, 1.47), 1.73, 'indigo', 1.54, 24)
    for i in range(13):
        a = i*tau/13
        m.box(radial(a, 1.64, 1.46), (.59, .12, .09), 'gold', .02, (0, 0, a))
    for sign, part in [(-1, 'ArcL'), (1, 'ArcR')]:
        m.part = "Base"
        x = sign*.76
        m.rod((x, 0, 1.35), (x, 0, 1.81), .56, 'stone', .41, 8)
        m.rod((x, -.54, 1.71), (x, .54, 1.71), .33, 'gold', n=10)
        m.rod((x, -.54, 1.71), (x, -.66, 1.71), .24, 'crystal', .08, 6)
        m.part = part

        def rail(a, r, h):
            return sign*r*cos(a), -h, hub[2]+r*sin(a)

        for inner, outer, depth, mat in [(1.76, 2.45, .28, 'white'), (1.84, 2.37, .32, 'indigo'),
                                          (1.72, 1.85, .36, 'gold'), (2.36, 2.49, .35, 'gold')]:
            sweep(m, rail, -1.28, 1.21, inner, outer, -depth, depth, mat)
        for i in range(13):
            a = -1.2+i*.195
            m.rod(rail(a, 1.91, .33), rail(a, 2.3 if i%3 == 0 else 2.15, .33), .051, 'gold', n=5)
        m.rod(rail(1.18, 2.1, 0), rail(1.23, 2.1, 0), .436, 'gold', n=8)
        m.rod(rail(1.23, 2.1, 0), rail(1.42, 2.15, 0), .32, 'crystal', .019, 6)
    m.part = 'Lens'
    x, y, z = pivots['Lens']
    ring(m, (x, y, z), .72, .135, .36, 'gold', vertical=True)
    ring(m, (x, y-.09, z), .59, .14, .27, 'indigo', vertical=True)
    m.rod((x, y+.19, z), (x, y-.2, z), .47, 'glass', .5, 16)
    m.rod((x, y-.2, z), m.sockets['Sensor'], .48, 'crystal', .16, 12)
    for s in (-1, 1):
        m.rod((x, y, z+.62*s), (x, y, z+.86*s), .17, 'stone', .09, 8)
    return m, pivots


def college():
    m = Model('ARC_B11_Mesh')
    m.part = 'Base'
    m.sockets = dict(Exit=(0, -7.5, 0))
    m.colliders = [((0, 0, .2), (9.66, 9.66, .4)), ((0, 1.6, 2.1), (5.8, 3.6, 3.4))]
    pivots = dict(Base=(0, 0, 0), Outer=(0, 0, .41), Inner=(0, 0, .41))
    for z, half, height, mat in [(.1, 4.91, .2, 'stone'), (.24, 4.82, .1, 'indigo'),
                                  (.35, 4.72, .12, 'white')]:
        m.box((0, 0, z), (half*2, half*2, height), mat, .07)
    for i in range(4):
        a = i*pi/2
        m.box(radial(a, 4.78, .32), (.12, 3.81, .11), 'lamp', .015, (0, 0, a))
        for r, end, z, top, mat in [(.49, .39, .4, 1.23, 'indigo'), (.46, .46, 1.23, 1.35, 'gold'),
                                     (.28, .02, 1.35, 1.93, 'crystal')]:
            m.rod(radial(a+pi/4, 5.97, z), radial(a+pi/4, 5.97, top), r, mat, end, 8)
    m.box((0, -2.77, .42), (3.4, 3.91, .07), 'indigo')
    for s in (-1, 1):
        m.box((s*1.54, -2.76, .46), (.12, 3.84, .07), 'gold')
        for i in range(3):
            m.rod((0, -4.47+i*.72, .48), (s*.88, -4.07+i*.72, .48), .074, 'gold', n=5)
    for name, radius, height, half_gap, bays in [('Outer', 4.19, 2.84, .61, 12),
                                                 ('Inner', 2.78, 4.68, .89, 8)]:
        m.part = name
        start, end = -pi/2+half_gap, 3*pi/2-half_gap
        for w, z, top, mat in [(.5, .41, .78, 'stone'), (.41, .78, .91, 'gold'),
                               (.48, height-.56, height-.3, 'white'),
                               (.54, height-.3, height-.18, 'gold'), (.46, height-.18, height+.18, 'indigo'),
                               (.25, height+.18, height+.26, 'gold')]:
            sweep(m, radial, start, end, radius-w, radius+w, z, top, mat, bays*3)
        for i in range(bays+1):
            a = start+(end-start)*i/bays
            m.rod(radial(a, radius, .86), radial(a, radius, height-.54), .285, 'white', .207, 8)
            m.rod(radial(a, radius, height-.83), radial(a, radius, height-.55), .23, 'stone', .4, 8)
            m.rod(radial(a, radius, height+.23), radial(a, radius, height+.4), .27, 'gold', .18, 6)
            if i in (0, bays):
                m.rod(radial(a, radius, height+.39), radial(a, radius, height+1.33), .36, 'crystal', .015, 6)
            if i < bays:
                peak = radial(a+(end-start)/bays*.5, radius, height-.61)
                for angle in (a, a+(end-start)/bays):
                    m.rod(radial(angle, radius, height-1.27), peak, .129, 'stone', n=6)

    # Central portico. The moving leaves can slide behind its side walls.
    m.box((0, -.71, 3.54), (4.59, 1.31, .52), 'indigo', .09)
    m.box((0, -.71, 3.84), (4.7, 1.43, .16), 'gold')
    m.box((0, -.71, 4.04), (4.57, 1.35, .29), 'white', .066, taper=.85)
    for s in (-1, 1):
        m.box((s*1.93, -.68, 1.89), (.63, 1.36, 2.94), 'indigo')
        m.rod((s*1.87, -1.41, .45), (s*1.87, -1.41, 3.38), .23, 'stone', .165, 8)
        m.rod((s*1.65, -1.44, 3.29), (0, -1.44, 3.79), .088, 'gold', n=6)
    for s, label in [(-1, 'GateL'), (1, 'GateR')]:
        m.part = label
        x = s*.8
        pivots[label] = (x, -1., .42)
        m.box((x, -1., 1.86), (1.6, .25, 2.86), 'indigo', .054)
        for side in (-1, 1):
            m.box((x+.71*side, -1.15, 1.86), (.1, .1, 2.82), 'gold')
            m.rod((s*.1, -1.22, 1.84+side*.99), (s*.89, -1.22, 1.84), .088, 'gold', n=6)
        m.rod((s*.13, -1.23, 1.43), (s*.13, -1.23, 2.22), .125, 'crystal', .025, 5)

    # Split the octahedron into closed wedges sharing one spin axis.
    hub = (0, 0, 6.63)
    top, bottom = (0, 0, 8.57), (0, 0, 4.69)
    for i in range(4):
        m.part = f'Stone{i}'
        pivots[m.part] = hub
        a = pi/4+i*pi/2
        left = radial(a, 1.85, hub[2])
        right = radial(a+pi/2, 1.85, hub[2])
        m.add([bottom, top, left, right], [(0, 3, 2), (1, 2, 3), (0, 2, 1), (0, 1, 3)], 'crystal')
        m.rod(left, right, .083, 'gold', n=6)
        m.rod(left, top, .073, 'gold', n=6)
        m.rod(left, bottom, .073, 'gold', n=6)
        m.ball(left, (.14, .14, .14), 'gold', detail=1)
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build, anchor in [('SpatialBeacon', beacon, 'Lens'), ('HighCollege', college, 'Base')]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: build()[0])
        model, pivots = build()
        assert set(model.parts) == set(pivots)
        for name, pivot in pivots.items():
            export_realm.reset()
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         model.sockets if name == anchor else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
