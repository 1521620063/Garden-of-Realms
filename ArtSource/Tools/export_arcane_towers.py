"""Arcane Council reservoir and ground prism. Metres, +X is the firing axis."""
import json
from math import cos, sin, pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_collector import EXTRA
from export_parts import export_piece
from realm_geometry import Model, prism
from mathutils import Matrix, Vector


def radial(angle, radius, z):
    return radius*cos(angle), radius*sin(angle), z


def plinth(code, half, height):
    m = Model(code)
    m.part = 'Base'
    m.colliders = [((0, 0, height/2), (2*half-.2, 2*half-.2, height))]
    m.box((0, 0, .14), (2*half, 2*half, .28), 'stone', .1)
    m.box((0, 0, .32), (2*half-.12, 2*half-.12, .13), 'indigo')
    m.box((0, 0, .41), (2*half-.4, 2*half-.4, .09), 'white')
    for i in range(4):
        a = i*pi/2
        m.box(radial(a, half-.12, .41), (.14, half*.97, .09), 'lamp', .025, (0, 0, a))
        m.rod(radial(a+pi/4, 1.414*half-.35, .25),
              radial(a+pi/4, 1.414*half-.35, .53), .27, 'stone', .21, 8)
    r = half*.83
    m.rod((0, 0, .43), (0, 0, .64), r*1.08, 'stone', r, 16)
    m.rod((0, 0, .64), (0, 0, height), r*.9, 'indigo', r*.88, 16)
    m.rod((0, 0, height-.12), (0, 0, height+.07), r*.99, 'white', r*.94, 16)
    for i in range(8):
        a = i*pi/4
        def wall(offset, z):
            return radial(a+offset, r*.905, z)
        apex = wall(0, height-.115)
        for side in [-.32, .32]:
            knee = wall(side, height*.64+.17)
            m.rod(wall(side, .6), knee, .075, 'stone', n=6)
            m.rod(knee, apex, .08, 'stone', n=6)
        if i % 2 == 0:
            m.rod(wall(0, .52+.26*height), wall(0, .55+.45*height), .11, 'crystal', .02, 4)
    return m


MIRROR_TILT = -.78


def reservoir():
    m = plinth('ARC_B04_Mesh', 2.91, 1.85)
    m.sockets = dict(Reservoir=(0, 0, 4.22))
    m.colliders.append(((0, 0, 4.06), (3.15, 3.15, 4.44)))
    pivots = dict(Base=(0, 0, 0), Dial=(0, 0, 4.22), Gauge=(1.92, 0, 4.22))
    m.rod((0, 0, 1.87), (0, 0, 6.49), 1.14, 'crystal', n=12)
    for i in range(6):
        a = (i+.5)*pi/3
        m.rod(radial(a, 1.32, 1.86), radial(a, 1.32, 6.4), .225, 'white', .17, 8)
        for z in [2.42, 3.79, 4.65, 5.98]:
            m.rod(radial(a, 1.32, z-.11), radial(a, 1.32, z+.11), .25, 'gold', n=8)
    for i, (r, z) in enumerate([(2.17, 2.13), (1.81, 4.22), (2.31, 6.31)]):
        m.part = f'Ring{i}'
        pivots[m.part] = (0, 0, z)
        for low, high, radius, material in [(-.3, -.17, r-.1, 'gold'), (-.17, .19, r, 'indigo'),
                                           (.19, .31, r+.06, 'white')]:
            m.rod((0, 0, z+low), (0, 0, z+high), radius, material, n=24)
        if i != 1:
            for j in range(12):
                a = j*tau/12
                m.box(radial(a, r-.03, z), (.21, .67, .31), 'stone', .04, (0, 0, a))
    m.part = 'Dial'
    for j in range(30):
        a = j*tau/30
        m.box(radial(a, 1.84, 4.22), (.11, .065, .38 if j % 5 == 0 else .21), 'gold', .013, (0, 0, a))
    # One reusable light. The runtime places a copy at each charged division.
    m.part = 'Gauge'
    m.box(pivots['Gauge'], (.09, .23, .29), 'amber', .022)
    m.part = 'Base'
    m.rod((0, 0, 6.54), (0, 0, 7.61), .66, 'indigo', .45, 8)
    m.rod((0, 0, 7.61), (0, 0, 8.43), .48, 'gold', .04, 8)
    for i in range(3):
        angle = i*tau/3
        m.part = f'Mirror{i}'
        center = radial(angle-pi/2, 1.64, 7.79)
        pivots[m.part] = center
        def face(x, y, z):
            return Vector(center) + Matrix.Rotation(angle, 3, 'Z') @ (Matrix.Rotation(MIRROR_TILT, 3, 'X') @ Vector((x, y, z)))
        m.rod(radial(angle-pi/2, 1.64, 6.52), center, .21, 'gold', .14, 8)
        for y, end, r, mat in [(.23, -.06, 1.19, 'gold'), (-.06, -.14, 1.07, 'stone'),
                                (-.14, -.17, .98, 'indigo')]:
            m.rod(face(0, y, 0), face(0, end, 0), r, mat, n=24)
        for side in [-1, 1]:
            m.rod(face(side*.98, 0, 0), face(side*1.34, 0, 0), .175, 'gold', n=8)
        m.rod(face(0, 0, 1.12), face(0, 0, 1.45), .17, 'amber', .03, 6)
    # Symbols are exported facing Blender -Y. Orient each around its own center for the whole mesh.
    for i, symbol in enumerate(('Drop', 'Bolt', 'Frost')):
        m.part = symbol
        pivots[symbol] = (0, 0, 0)
        if i == 0:
            m.ball((0, 0, -.19), (.42, .1, .4), 'crystal')
            tip = [(width*cos(j*tau/12), depth*sin(j*tau/12), z)
                   for width, depth, z in [(.414, .099, -.14), (.014, .009, .69)] for j in range(12)]
            m.add(tip, prism(12, 2), 'crystal')
        elif i == 1:
            points = [(.23, .7), (-.39, -.06), (.01, -.06), (-.24, -.7), (.43, .13), (.04, .13)]
            verts = [(x, y, z) for y in (-.06, .06) for x, z in points]
            m.add(verts, [tuple(reversed(face)) for face in prism(6, 2)], 'amber')
        else:
            for j in range(6):
                a = j*tau/6
                m.rod((0, 0, 0), (.71*cos(a), 0, .71*sin(a)), .07, 'white', n=6)
                for side in [-1, 1]:
                    m.rod((.34*cos(a), 0, .34*sin(a)), (.57*cos(a+side*.33), 0, .57*sin(a+side*.33)),
                          .054, 'crystal', n=5)
    return m, pivots


def prism_tower():
    m = plinth('ARC_B05_Mesh', 1.94, 1.2)
    m.sockets = dict(Muzzle=(1.56, 0, 2.9))
    pivots = dict(Base=(0, 0, 0), Turntable=(0, 0, 1.28), Lens=(0, 0, 2.9))
    m.part = 'Turntable'
    m.rod((0, 0, 1.25), (0, 0, 1.48), 1.23, 'gold', 1.15, 16)
    m.rod((0, 0, 1.48), (0, 0, 1.7), .94, 'indigo', .81, 12)
    for side in [-1, 1]:
        m.rod((0, side*.44, 1.53), (0, side*1.32, 2.06), .18, 'gold', n=8)
        m.rod((0, side*1.32, 2.06), (0, side*1.4, 2.9), .19, 'gold', n=8)
        m.rod((0, side*.76, 2.9), (0, side*1.61, 2.9), .32, 'gold', n=12)
        m.rod((0, side*1.61, 2.9), (0, side*1.7, 2.9), .21, 'indigo', .16, 8)
    # Three vertical sections form a triangular footprint, with a dedicated forward optical cell.
    corners = [(1.31, 0), (-.86, 1.17), (-.86, -1.17)]
    for i, (x, y) in enumerate(corners):
        m.part = f'Facet{i}'
        nx, ny = corners[(i+1) % 3]
        pivots[m.part] = ((x+nx)/3, (y+ny)/3, 2.9)
        verts = [(scale*u, scale*v, z) for z, scale in [(1.85, .67), (2.08, 1.), (3.72, 1.), (3.95, .67)]
                 for u, v in [(0, 0), (x, y), (nx, ny)]]
        m.add(verts, prism(3, 4), ('crystal', 'rune', 'glass')[i])
        for z in [2.08, 3.72]:
            m.rod((x, y, z), (nx, ny, z), .052, 'gold', n=6)
        m.rod((x, y, 2.08), (x, y, 3.72), .056, 'gold', n=6)
    m.part = 'Lens'
    m.rod((1., 0, 2.9), (1.32, 0, 2.9), .44, 'gold', .4, 8)
    m.rod((1.32, 0, 2.9), (1.53, 0, 2.9), .34, 'crystal', .145, 8)
    return m, pivots


def assembled_reservoir():
    m, pivots = reservoir()
    for i, name in enumerate(('Drop', 'Bolt', 'Frost')):
        rotation = Matrix.Rotation(i*tau/3, 3, 'Z') @ Matrix.Rotation(MIRROR_TILT, 3, 'X')
        vertices = m.parts[name][0]
        origin = Vector(pivots[f'Mirror{i}'])*100
        vertices[:] = [origin + rotation @ (v + Vector((0, -22, 0))) for v in vertices]
    return m


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build in [('Reservoir', reservoir), ('Prism', prism_tower)]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        whole = assembled_reservoir if folder == 'Reservoir' else lambda: prism_tower()[0]
        entry = export_realm.export('Civilizations/Arcane', whole)
        model, pivots = build()
        assert set(model.parts) == set(pivots)
        for name, pivot in pivots.items():
            export_realm.reset()
            socket_part = 'Base' if folder == 'Reservoir' else 'Lens'
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         model.sockets if name == socket_part else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        if folder == 'Reservoir':
            entry.update(MirrorTiltRadians=MIRROR_TILT, SymbolOffsetCm=22)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
