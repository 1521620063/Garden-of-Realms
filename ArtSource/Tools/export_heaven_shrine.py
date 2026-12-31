"""TAI_B12. Paired cloud pillars flanking a suspended lightning sword, in metres."""
import json
from math import cos, pi, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Emitter=(0, 0, 10.42))
PIVOTS = dict(Base=(0, 0, 0), Dais=(0, 0, .58), Sword=(0, 0, 4.64))
for sign, side in ((-1, 'L'), (1, 'R')):
    PIVOTS['Pillar'+side] = (.65, 3.25*sign, .58)
    PIVOTS['Banner'+side] = (.65, 3.25*sign, 8.12)
for i in range(4):
    PIVOTS[f'Seal{i}'] = (-2.52, (i-1.5)*1.17, .74)


def heaven_shrine():
    m = Model('TAI_B12_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, 1.33), (3.38, 3.38, 2.66))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .24), (6.56, 9.38, .48), 'graphite', .18, taper=.95)
    box((0, 0, .48), (6.24, 9.12, .22), 'stone', .09)
    box((0, 0, .59), (5.96, 8.81, .11), 'steel')
    for i in range(5):
        box((-3.14-i*.37, 0, .57-.115*i), (.41, 3.42+.23*i, .2), 'silk')
    for s in (-1, 1):
        for x in (-2.52, 2.52):
            y = 3.82*s
            box((x, y, .94), (.72, .72, .73), 'patina', .08, taper=.76)
            box((x, y, 1.31), (.77, .77, .12), 'gold')
            rod((x, y, 1.37), (x, y, 1.97), .39, 'lamp', .22, 6)
        for x in (-1.72, 1.72):
            box((x, 3.03*s, .68), (.082, 2.65, .08), 'gold')
    for i in range(4):
        x, y, z = PIVOTS[f'Seal{i}']
        m.part = 'Base'
        rod((x, y, .62), (x, y, z), .56, 'graphite', .54, 4)
        rod((x, y, z), (x, y, z+.06), .48, 'gold', .47, 4)
        m.part = f'Seal{i}'
        rod((x, y, z+.05), (x, y, z+.17), .39, 'lamp', .29, 4)
        for s in (-1, 1):
            rod((x+s*.35, y, z+.07), (x+s*.48, y, z+.66), .077, 'lamp', .013, 5)

    m.part = 'Dais'
    for z, h, r, end, mat in ((.58, .39, 2.14, 1.84, 'patina'), (.97, .14, 1.9, 1.89, 'gold'),
                              (1.11, 1.16, 1.82, 1.12, 'slate'), (2.27, .32, 1.15, 1.78, 'stone'),
                              (2.59, .22, 1.78, 1.71, 'patina'), (2.81, .12, 1.64, 1.58, 'mint'),
                              (2.93, .08, 1.25, 1.19, 'glass')):
        rod((0, 0, z), (0, 0, z+h), r, mat, end, 8)
    for i in range(8):
        a = i*pi/4
        x, y = cos(a), sin(a)
        rod((1.84*x, 1.84*y, 1.08), (1.24*x, 1.24*y, 2.34), .13, 'mint', .08, 6)
        rod((1.28*x, 1.28*y, 2.89), (1.51*x, 1.51*y, 3.55), .21, 'silk', .025, 4)
    for s, side in ((-1, 'L'), (1, 'R')):
        m.part = 'Pillar'+side
        x, y, z = PIVOTS[m.part]
        m.colliders.append(((x, y, 3.86), (1.21, 1.21, 6.56)))
        for h, top, r, end, mat in ((z, 1.34, 1.24, 1.03, 'slate'), (1.34, 1.56, 1.07, 1.02, 'gold'),
                                    (1.56, 6.74, .91, .62, 'patina'), (6.74, 7.12, .71, 1.15, 'silk'),
                                    (7.12, 7.3, 1.16, 1.08, 'gold'), (7.3, 7.62, 1.02, .57, 'graphite'),
                                    (7.62, 8.39, .17, .15, 'lacquer'), (8.39, 9.16, .31, .015, 'mint')):
            rod((x, y, h), (x, y, top), r, mat, end, 8)
        for i in range(4):
            a = i*pi/2
            u, v = cos(a), sin(a)
            rod((x+.91*u, y+.91*v, 1.57), (x+.62*u, y+.62*v, 6.76), .093, 'mint', .055, 6)
        for i in range(16):
            a, b = i*pi/8, (i+1)*pi/8
            def coil(t):
                r = .92-.26*t/(2*pi)
                return (x+r*cos(t), y+s*r*sin(t), 1.73+4.92*t/(2*pi))
            rod(coil(a), coil(b), .084, 'gold', n=6)
        for d in (-1, 1):
            rod((x, y, 7.12), (x, y+1.36*d, 7.57), .29, 'patina', .09, 5)
        m.part = 'Banner'+side
        # Two pointed tails, with a folded gold border along the windward edge.
        for i in range(8):
            a, b = .36*i, .36*(i+1)
            def corner(t, low):
                return (x+.88*t, y+.47*t+.19*sin(2.46*t), 8.29-.16*t-(.92 if low else 0))
            top, end = corner(a, False), corner(b, False)
            bottom, far = corner(a, True), corner(b, True)
            if i == 7:
                vertices = [top, end, corner(b-.31, False), far, bottom]
                vertices[2] = (vertices[2][0], vertices[2][1], vertices[2][2]-.46)
                faces = [(0, 1, 2), (0, 2, 4), (2, 3, 4)]
            else:
                vertices, faces = [top, end, far, bottom], [(0, 1, 2, 3)]
            cloth = 'lacquer' if i not in (2, 3) else 'silk'
            m.add(vertices, faces, cloth)
            m.add([(u, v-.018, w) for u, v, w in vertices], [tuple(reversed(f)) for f in faces], cloth)
            rod(top, end, .057, 'gold', n=5)
    m.part = 'Sword'
    rod((0, 0, 3.52), (0, 0, 4.66), .19, 'lacquer', .17, 8)
    m.ball((0, 0, 3.54), (.36, .36, .36), 'gold', detail=1)
    for s in (-1, 1):
        rod((0, 0, 4.64), (0, 1.16*s, 4.89), .27, 'gold', .19, 6)
        rod((0, 1.16*s, 4.89), (0, 1.68*s, 5.61), .24, 'patina', .028, 5)
    m.ball((0, 0, 4.7), (.5, .58, .53), 'mint', detail=2)
    # Wide diamond section so the pale edge is legible from the battle camera.
    for s in (-1, 1):
        for d in (-1, 1):
            verts = [(d*.3, 0, 4.92), (0, .68*s, 5.32), (0, .35*s, 9.17),
                     (d*.16, 0, 9.17), (0, 0, 10.42)]
            faces = [(0, 1, 2, 3), (3, 2, 4)]
            if s*d < 0:
                faces = [tuple(reversed(f)) for f in faces]
            m.add(verts, faces, 'silk' if s == 1 else 'ceramic')
        rod((s*.32, 0, 5.04), (s*.16, 0, 9.19), .115, 'patina', .046, 5)
        rod((s*.41, 0, 5.12), (s*.23, 0, 8.63), .043, 'gold', .021, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'HeavenShrine'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', heaven_shrine)
    model = heaven_shrine()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'HeavenShrine', 'TAI_B12_', SOCKETS if name == 'Sword' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'HeavenShrine.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
