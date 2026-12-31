"""Arcane Council aviation and air defence. Blender -Y is the outbound flight lane."""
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
from realm_geometry import Model, prism


def segment(m, sign, inner, outer, low, high, mat):
    # A pair of solid rim arcs, leaving both ends of the central lane open.
    vertices, faces = [], []
    n = 18
    for i in range(n+1):
        angle = (0 if sign > 0 else pi) + (2*i/n-1)*1.19
        for r, z in [(outer, low), (outer, high), (inner, high), (inner, low)]:
            vertices.append(radial(angle, r, z))
        if i < n:
            for j in range(4):
                k = (j+1) % 4
                p = i*4
                faces.append((p+j, p+4+j, p+4+k, p+k))
    faces.extend([(0, 1, 2, 3), (4*n+3, 4*n+2, 4*n+1, 4*n)])
    m.add(vertices, faces, mat)


def altar():
    m = Model('ARC_B08_Mesh')
    m.part = 'Base'
    m.sockets = dict(AirExit=(0, -7.5, 12.))
    m.colliders = [((0, 0, .46), (9.55, 9.55, .92)), ((0, 0, 2.), (3.7, 3.7, 2.3))]
    pivots = dict(Base=(0, 0, 0))
    for z, half, h, mat in [(.18, 4.9, .36, 'stone'), (.42, 4.8, .15, 'indigo'), (.55, 4.69, .14, 'white')]:
        m.box((0, 0, z), (half*2, half*2, h), mat, .11)
    m.rod((0, 0, .6), (0, 0, .95), 4.56, 'stone', 4.32, 32)
    ring(m, (0, 0, .99), 4.23, .3, .14, 'gold')
    m.rod((0, 0, .91), (0, 0, 3.94), 1.74, 'crystal', .68, 12)
    for i in range(4):
        a = i*pi/2
        m.box(radial(a, 4.78, .55), (.16, 4.1, .1), 'lamp', .025, (0, 0, a))
        corner = a+pi/4
        for z, end, r, end_r, mat in [(.52, 1.37, .62, .49, 'indigo'), (1.37, 1.51, .56, .56, 'gold'),
                                       (1.51, 2.27, .37, .02, 'crystal')]:
            m.rod(radial(corner, 5.7, z), radial(corner, 5.7, end), r, mat, end_r, 8)
    for i, (z, r) in enumerate([(1.53, 2.57), (2.69, 3.25), (3.96, 3.83)]):
        m.part = f'Deck{i}'
        pivots[m.part] = (0, 0, z)
        for bottom, top, low, high, mat in [(-.41, -.23, r-.53, r-.1, 'gold'),
                                           (-.23, .09, r-.1, r, 'indigo'),
                                           (.09, .23, r, r-.12, 'white')]:
            m.rod((0, 0, z+bottom), (0, 0, z+top), low, mat, high, 32)
        ring(m, (0, 0, z+.24), r-.3, .135, .05, 'gold')
        for j in range(12):
            a = j*pi/6
            m.box(radial(a, r-.03, z-.06), (.13, .38, .22), 'stone', .03, (0, 0, a))
        if i < 2:
            ring(m, (0, 0, z+.28), r-1., .17, .26, 'crystal')
    # Wind rose and a pair of swept gold wings indicate the departure heading.
    m.rod((0, 0, 4.18), (0, 0, 4.23), 3.32, 'indigo', n=32)
    ring(m, (0, 0, 4.25), 2.98, .065, .065, 'gold')
    ring(m, (0, 0, 4.25), .64, .13, .075, 'gold', count=12)
    m.rod((0, 0, 4.23), (0, 0, 4.37), .44, 'crystal', .14, 6)
    for s in (-1, 1):
        for j in range(5):
            start = .38+.23*j
            m.rod((s*start, -.39+.32*j, 4.27), (s*(2.7-.32*j), .06+.51*j, 4.27),
                  .167, 'gold' if j % 2 == 0 else 'white', .022, 5)
        m.rod((0, -2.85, 4.27), (s*.67, -1.47, 4.27), .052, 'gold', .185, 5)
    for s, label in [(-1, 'L'), (1, 'R')]:
        m.part = 'Rim'+label
        pivots[m.part] = (s*4.12, 0, 4.14)
        for inner, outer, low, high, mat in [(3.76, 4.47, 3.86, 4.04, 'gold'),
                                              (3.79, 4.51, 4.04, 4.34, 'stone'),
                                              (3.86, 4.44, 4.34, 4.45, 'indigo')]:
            segment(m, s, inner, outer, low, high, mat)
        for j in range(7):
            a = (0 if s > 0 else pi) + (j-3)*.366
            m.box(radial(a, 4.15, 4.48), (.61, .15, .12), 'gold', .025, (0, 0, a))
        for j in (-1, 1):
            a = (0 if s > 0 else pi)+j*.86
            m.rod(radial(a, 4.12, 4.41), radial(a, 4.12, 5.97), .069, 'gold', .044, 7)
            m.rod(radial(a, 4.12, 5.96), radial(a, 4.12, 6.3), .144, 'crystal', .01, 6)
    for i, a in enumerate((-.86, .86, pi-.86, pi+.86)):
        m.part = f'Flag{i}'
        center = radial(a, 4.12, 5.55)
        pivots[m.part] = center
        # A double-sided pennant with a folded trailing edge, its pivot at the mast.
        outline = [(0, -.54), (1.53, .03), (0, .54)]
        m.add([(x, y, z) for y in (.046, -.046) for x, z in outline], prism(3, 2), 'indigo', center, (0, 0, a))
        for z in (-.53, .53):
            m.rod(radial(a, 4.12, 5.55+z), radial(a, 5.65, 5.58), .049, 'gold', .026, 5)
        m.rod(radial(a, 4.29, 5.56), radial(a, 4.94, 5.58), .169, 'crystal', .015, 6)
    return m, pivots


def spire():
    m = plinth('ARC_B09_Mesh', 1.93, 1.37)
    m.sockets = dict(Muzzle=(.6, 0, 8.2))
    m.colliders.append(((0, 0, 3.17), (1.65, 1.65, 3.66)))
    pivots = dict(Base=(0, 0, 0), Shaft=(0, 0, 1.39), Fork=(0, 0, 5.33))
    m.part = 'Shaft'
    m.rod((0, 0, 1.39), (0, 0, 4.85), 1.17, 'indigo', .61, 8)
    for i in range(6):
        a = i*pi/3
        m.rod(radial(a, 1.05, 1.46), radial(a, .57, 4.71), .244, 'white', .144, 6)
        m.rod(radial(a+pi/6, 1.03, 2.03), radial(a+pi/6, .77, 3.8), .121, 'crystal', .019, 4)
    for r, z, mat in [(1.26, 1.66, 'gold'), (1.17, 2.01, 'stone'), (.82, 4.35, 'gold'), (.88, 4.64, 'white')]:
        m.rod((0, 0, z-.09), (0, 0, z+.09), r, mat, r-.035, 12)
    m.rod((0, 0, 4.71), (0, 0, 5.11), .68, 'indigo', .57, 12)
    m.part = 'Fork'
    m.rod((0, -.84, 5.33), (0, .84, 5.33), .49, 'gold', n=12)
    for s in (-1, 1):
        m.rod((0, s*.84, 5.33), (0, s*.93, 5.33), .36, 'indigo', n=10)
        m.rod((0, s*.93, 5.33), (0, s*1.04, 5.33), .22, 'crystal', .06, 6)
    m.rod((0, 0, 5.46), (.27, 0, 6.56), .36, 'gold', .025, 6)
    for s, side in [(-1, 'L'), (1, 'R')]:
        m.part = 'Arm'+side
        joint = (0, s*.53, 5.33)
        pivots[m.part] = joint
        bend = (.27, s*1.4, 6.32)
        socket = (.42, s*1.33, 7.26)
        m.rod(joint, bend, .32, 'stone', .26, 8)
        m.rod(bend, socket, .29, 'white', .186, 8)
        m.rod((.32, s*.56, 5.41), (.56, s*1.4, 6.31), .075, 'gold', n=6)
        m.ball(bend, (.34, .34, .34), 'gold', detail=1)
        m.rod((.39, s*1.34, 7.), socket, .24, 'indigo', .39, 8)
        m.rod(socket, (.44, s*1.33, 7.37), .41, 'gold', .37, 8)
        m.part = 'Tip'+side
        pivots[m.part] = socket
        m.rod(socket, (.49, s*1.33, 7.69), .28, 'crystal', .373, 6)
        m.rod((.49, s*1.33, 7.69), (.66, s*1.33, 8.61), .373, 'crystal', .012, 6)
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build, anchor in [('SkyAltar', altar, 'Base'), ('StormSpire', spire, 'Fork')]:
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
