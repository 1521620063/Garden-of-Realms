"""ARC_B06 and ARC_B07. Metres, Blender -Y faces the deployment lane."""
import json
from math import cos, sin, pi, tau
from pathlib import Path
import sys


sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_collector import EXTRA
from export_parts import export_piece
from realm_geometry import Model


def ring(m, center, radius, width, depth, mat, vertical=False, count=32):
    """Hollow masonry or strap, with straight inner walls and no central cap."""
    vertices, faces = [], []
    for i in range(count):
        a = i*tau/count
        for r, h in [(radius, -depth/2), (radius, depth/2),
                     (radius-width, depth/2), (radius-width, -depth/2)]:
            x, y = r*cos(a), r*sin(a)
            vertices.append((x, -h, y) if vertical else (x, y, h))
        for j in range(4):
            k = (j+1) % 4
            p, q = i*4, (i+1) % count*4
            faces.append((p+j, q+j, q+k, p+k))
    m.add(vertices, faces, mat, center)


def foundation(code, half):
    m = Model(code)
    m.part = 'Base'
    m.colliders = [((0, 0, 1.5), (half*2-.5, 6.7, 3.))]
    for z, h, inset, mat in [(.14, .28, 0, 'stone'), (.33, .12, .1, 'gold'), (.46, .16, .2, 'white')]:
        m.box((0, 0, z), (half*2-inset, 7.8-inset, h), mat, .075)
    for side in (-1, 1):
        m.box((side*(half-.28), 0, .53), (.22, 4., .12), 'lamp')
        for y in (-3.51, 3.51):
            x = side*(half-.41)
            m.box((x, y, .66), (.66, .66, .59), 'stone', .06)
            m.box((x, y, .97), (.68, .68, .12), 'gold')
            m.rod((x, y, 1.), (x, y, 1.5), .23, 'crystal', .02, 5)
    return m, dict(Base=(0, 0, 0))


def archive():
    m, pivots = foundation('ARC_B06_Mesh', 3.9)
    hub = (0, 0, 5.88)
    m.sockets = dict(Lab=hub)
    m.rod((0, 0, .5), (0, 0, .82), 3.6, 'stone', 3.52, 32)
    m.rod((0, 0, .8), (0, 0, 3.3), 2.36, 'indigo', n=24)
    m.rod((0, .59, 2.8), (0, .59, 5.89), .45, 'stone', .22, 10)
    for i in range(8):
        a = tau*i/8
        def at(offset, radius, z):
            return (cos(a+offset)*radius, sin(a+offset)*radius, z)
        m.part = 'Base'
        for z, end, r, mat in [(.74, 1.01, .36, 'gold'), (1., 2.59, .25, 'white'),
                                (2.54, 2.81, .33, 'stone')]:
            m.rod(at(-pi/8, 3.18, z), at(-pi/8, 3.18, end), r, mat, n=8)
        for side in (-1, 1):
            m.rod(at(side*pi/8, 3.18, 2.63), at(side*.12, 3.18, 3.25), .18, 'stone', n=6)
        m.part = f'Shelf{i}'
        pivots[m.part] = at(0, 2.47, .8)
        m.box(at(0, 2.43, 1.99), (.26, 1.85, 2.38), 'wood', .03, (0, 0, a))
        for j in range(4):
            z = .87+.55*j
            m.box(at(0, 2.58, z), (.42, 1.91, .085), 'gold', .01, (0, 0, a))
            for k in range(6):
                h = .32+.055*((k+i+j) % 3)
                m.rod(at((k-2.5)*.105, 2.61, z), at((k-2.5)*.105, 2.61, z+h),
                      .165, ('indigo', 'hide', 'glass', 'wood')[(i+j+k) % 4], n=4)
    m.part = 'Roof'
    pivots[m.part] = (0, 0, 3.42)
    for r, w, z, d, mat in [(3.54, 1.03, 3.21, .19, 'stone'), (3.61, 1.14, 3.35, .12, 'gold'),
                             (3.49, .98, 3.5, .2, 'indigo'), (2.83, .34, 3.65, .23, 'white')]:
        ring(m, (0, 0, z), r, w, d, mat)
    for i in range(8):
        a = (i+.5)*pi/4
        x, y = 3.19*cos(a), 3.19*sin(a)
        m.rod((x, y, 3.56), (x, y, 3.83), .21, 'gold', .16, 6)
        m.rod((x, y, 3.78), (x, y, 4.23), .18, 'crystal', .01, 6)
    m.part = 'Wheel'
    pivots[m.part] = hub
    m.rod((0, .82, hub[2]), (0, -.51, hub[2]), .48, 'gold', n=12)
    m.rod((0, -.51, hub[2]), (0, -.76, hub[2]), .36, 'crystal', .03, 6)
    for y in (-.21, .21):
        ring(m, (0, y, hub[2]), 2.36, .16, .13, 'gold', True)
    for i in range(8):
        a = pi/2+i*pi/4
        x, z = 2.28*cos(a), hub[2]+2.28*sin(a)
        m.rod(hub, (x, 0, z), .11, 'gold', n=8)
        m.box((x, -.29, z), (1.22, .22, .94), 'hide', .055)
        m.box((x, -.42, z), (1.14, .09, .88), 'gold', .022)
        for sign, side in [(-1, 'L'), (1, 'R')]:
            if not i:
                m.part = 'Page'+side
                pivots[m.part] = (x, -.47, z)
            m.box((x+sign*.264, -.55, z), (.523, .17, .81), 'white', .045, (.12, 0, sign*.18))
            for line in (-.13, .07, .26):
                m.rod((x+sign*.1, -.68-.12*line, z+line), (x+sign*.41, -.62-.12*line, z+line),
                      .018, 'stone', n=4)
        m.part = 'Wheel'
    m.part = 'Bookmark'
    pivots[m.part] = (0, -.53, 7.88)
    m.box((0, -.54, 7.32), (.24, .085, 1.23), 'signal', .02)
    m.rod((0, -.54, 6.74), (0, -.54, 6.49), .17, 'gold', .01, 4)
    return m, pivots


def works():
    m, pivots = foundation('ARC_B07_Mesh', 4.89)
    m.sockets = dict(Exit=(0, -6.5, 0))
    m.box((0, .2, 1.59), (6.7, 4.08, 2.14), 'stone', .12)
    m.box((0, .2, 2.71), (6.89, 4.24, .21), 'gold', .06)
    m.box((0, .2, 2.87), (6.66, 4.1, .18), 'indigo', .04)
    m.box((0, -1.89, 1.57), (3.55, .15, 2.09), 'graphite')
    for i in range(5):
        m.box((0, -3.63+.33*i, .55+.028*i), (3.5, .34, .13), 'stone', .028)
    for s, side in [(-1, 'L'), (1, 'R')]:
        x = s*3.66
        m.part = 'Base'
        m.box((s*1.86, -2.15, 1.67), (.36, .54, 2.27), 'white')
        m.box((s*1.86, -2.15, 2.68), (.47, .56, .25), 'gold')
        m.part = 'Gate'+side
        pivots[m.part] = (s*.82, -2.02, 1.64)
        m.box(pivots[m.part], (1.625, .17, 2.12), 'indigo', .04)
        for u in (.1, 1.53):
            m.box((s*u, -2.12, 1.64), (.1, .08, 2.06), 'gold', .02)
        m.rod((s*.83, -2.13, 1.16), (s*.83, -2.13, 2.19), .23, 'lamp', .017, 4)
        m.part = 'Frame'+side
        pivots[m.part] = (x, 0, .54)
        for z, h, width, mat, taper in [(1., .94, 2.1, 'stone', .95), (1.51, .2, 2., 'gold', 1.),
                                        (3.14, 3.12, 1.84, 'white', .72), (4.68, .22, 1.65, 'gold', 1.),
                                        (5.34, 1.24, 1.77, 'stone', 1.), (6.96, 2.11, 1.55, 'white', .7)]:
            m.box((x, 0, z), (width, width*1.29, h), mat, .09, taper=taper)
        for y in (-1, 1):
            m.box((x, y*1.04, 3.04), (1.06, .13, 2.87), 'indigo', .045, (y*.105, 0, 0), .57)
            m.box((x, y*.85, 6.95), (.85, .14, 1.96), 'indigo', .03, (y*.138, 0, 0), .54)
        m.rod((x, 0, 7.99), (x, 0, 8.72), .37, 'crystal', .02, 6)
        m.rod((x, 0, 7.61), (s*.01, 0, 7.61), .18, 'gold', n=10)
        m.rod((x, 0, 5.3), (x, -1.49, 5.3), .81, 'gold', n=12)
        m.part = 'Hand'+side
        pivots[m.part] = (x, -1.49, 5.3)
        m.rod((x, -1.44, 5.3), (s*2.82, -1.44, 5.3), .75, 'gold', .91, 12)
        m.rod((s*3.46, -1.44, 5.3), (s*3.06, -1.44, 5.3), .88, 'indigo', n=12)
        m.ball((s*2.57, -1.42, 5.3), (.87, .61, .89), 'stone')
        for dz in (-.64, -.2, .25, .68):
            h = 5.3+dz
            joint = (s*(1.51+.16*abs(dz)), -1.43, h+dz*.44)
            tip = (s*(.98+.3*abs(dz)), -.99, h+dz*.19)
            m.rod((s*2.41, -1.44, h), joint, .235, 'white', .205, 7)
            m.ball(joint, (.211, .211, .211), 'gold', detail=1)
            m.rod(joint, tip, .196, 'stone', .14, 7)
        m.rod((s*2.69, -1.75, 5.14), (s*2.08, -2.03, 5.69), .29, 'white', .23, 7)
        m.rod((s*2.08, -2.03, 5.69), (s*1.76, -1.79, 5.88), .23, 'stone', .16, 7)
    m.part = 'Hoop'
    pivots[m.part] = (0, 0, 7.61)
    ring(m, (0, 0, 5.3), 2.28, .17, .26, 'gold', True)
    for z in (3.08, 7.61):
        m.rod((0, -.32, z), (0, .32, z), .31, 'gold', n=10)
        m.rod((0, -.32, z), (0, -.46, z), .19, 'crystal', .08, 6)
    m.part = 'Block'
    pivots[m.part] = (0, 0, 5.3)
    for h, end, a, b, mat in [(3.97, 4.92, .05, .82, 'slate'), (4.92, 5.1, .83, .88, 'crystal'),
                               (5.1, 5.76, .89, .67, 'stone'), (5.76, 6.57, .67, .05, 'white')]:
        m.rod((0, 0, h), (0, 0, end), a, mat, b, 6)
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build in [('ArchiveHall', archive), ('GolemWorks', works)]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: build()[0])
        model, pivots = build()
        assert set(model.parts) == set(pivots)
        for name, pivot in pivots.items():
            export_realm.reset()
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         model.sockets if name == 'Base' else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
