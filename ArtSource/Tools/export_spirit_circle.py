"""TAI_B04, three steles around a rotating, segmented jade ring. Metres."""
import json
from math import cos, pi, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Retreat=(0, 0, .58), Formation=(0, 0, 1.02))
PIVOTS = dict(Base=(0, 0, 0))


def radial(angle, radius, height, tangent=0):
    return (radius*cos(angle)-tangent*sin(angle), radius*sin(angle)+tangent*cos(angle), height)


def band(m, start, end, inner, outer, bottom, top, mat, count):
    """Closed wedge sections with separate top, underside, rim and end caps."""
    vertices = []
    faces = []
    for i in range(count+1):
        angle = start+(end-start)*i/count
        vertices.extend(radial(angle, radius, z) for radius, z in (
            (inner, bottom), (outer, bottom), (outer, top), (inner, top)))
        if i:
            for j in range(4):
                a = 4*(i-1)+j
                b = 4*(i-1)+(j+1) % 4
                faces.append((a, a+4, b+4, b))
    n = count*4
    faces.extend([(3, 2, 1, 0), (n, n+1, n+2, n+3)])
    m.add(vertices, faces, mat)


def circle():
    m = Model('TAI_B04_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .23), (5.12, 5.12, .46))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    for low, high, r, cap, mat in (
            (0, .19, 2.96, 2.87, 'graphite'), (.19, .29, 2.87, 2.84, 'gold'),
            (.29, .42, 2.84, 2.73, 'slate'), (.42, .5, 2.72, 2.72, 'stone'),
            (.5, .54, 1.03, .96, 'patina'), (.54, .58, .86, .84, 'silk')):
        rod((0, 0, low), (0, 0, high), r, mat, cap, 36)
    for j in range(18):
        a = j*tau/18
        band(m, a+.012, a+tau/18-.012, 1.84, 2.77, .4, .53, 'silk' if j % 3 else 'stone', 3)
        box(radial(a, 1.78, .515), (.24, .054, .044), 'gold', rot=(0, 0, a))
    for j in range(6):
        a = pi/6+j*pi/3
        box(radial(a, 2.865, .265), (.11, .71, .17), 'lamp', rot=(0, 0, a))
        box(radial(a, .61, .588), (.29, .13, .024), 'gold', rot=(0, 0, a+pi/4))
    m.arc((0, 0, .59), .76, .028, 'gold', segments=24)
    for i in range(3):
        a = pi/2+i*tau/3
        b = a+pi/3
        m.part = f'Stele{i}'
        PIVOTS[m.part] = radial(a, 2.34, .53)

        def stone(z, size, mat, taper=1., radius=2.34, twist=0):
            box(radial(a, radius, z), size, mat, .055, (twist, 0, a), taper)

        stone(.69, (.97, 1.38, .32), 'slate', .86)
        stone(.91, (.85, 1.21, .17), 'gold')
        stone(2.13, (.67, 1., 2.36), 'silk', .82)
        stone(2.08, (.72, .59, 2.02), 'patina', .88)
        stone(1.19, (.79, 1.06, .21), 'lacquer')
        stone(3.24, (.75, 1.05, .2), 'gold', 1.12)
        stone(3.46, (.83, 1.22, .27), 'patina', .68)
        stone(3.65, (.54, .69, .18), 'silk', .71)
        for s in (-1, 1):
            rod(radial(a, 2.34, 3.39, s*.46), radial(a, 2.34, 3.73, s*.81), .106, 'gold', .024, 6)
            stone(2.28, (.088, .59, .59), 'gold', radius=2.34+s*.365, twist=pi/4)
            stone(2.28, (.108, .43, .43), 'glass', radius=2.34+s*.395, twist=pi/4)

        m.part = f'Light{i}'
        PIVOTS[m.part] = PIVOTS[f'Stele{i}']
        for s in (-1, 1):
            stone(2.28, (.061, .31, .31), 'lamp', radius=2.34+s*.449, twist=pi/4)
            stone(1.64, (.06, .11, .46), 'lamp', radius=2.34+s*.36)
        m.ball(radial(a, 2.34, 3.91), (.19, .19, .34), 'amber', detail=1)

        # Each silk panel spans just under a third of the inner circle.
        # In the idle pose its upper edge stays below the jade wheel.
        m.part = f'Screen{i}'
        PIVOTS[m.part] = (0, 0, .5)
        for k in range(4):
            start = b-pi/3+.035+k*(tau/3-.07)/4
            end = b-pi/3+.035+(k+1)*(tau/3-.07)/4
            band(m, start, end, .895, .952, .51, .83, 'stone' if k % 2 else 'silk', 3)
            band(m, start, end, .884, .968, .81, .865, 'lacquer', 3)
            band(m, start, end, .884, .968, .54, .58, 'gold', 3)
            rod(radial(start, .923, .5), radial(start, .923, .876), .029, 'bark', n=6)
        rod(radial(end, .923, .5), radial(end, .923, .876), .029, 'bark', n=6)

        m.part = f'Jade{i}'
        PIVOTS[m.part] = SOCKETS['Formation']
        lo, hi = a-pi/3+.046, a+pi/3-.046
        band(m, lo, hi, 1.12, 1.69, .91, 1.12, 'patina', 14)
        band(m, lo, hi, 1.19, 1.61, 1.11, 1.19, 'mint', 14)
        for r in (1.13, 1.68):
            band(m, lo, hi, r-.034, r+.034, 1.09, 1.16, 'gold', 14)
        for offset in (-.74, 0, .74):
            box(radial(a+offset, 1.4, 1.205), (.29, .29, .07), 'silk', .02, (0, 0, a+offset+pi/4))
        for offset in (-.36, .36):
            band(m, a+offset-.16, a+offset+.16, 1.36, 1.44, 1.18, 1.22, 'glass', 4)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SpiritCircle'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', circle)
    model = circle()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'SpiritCircle', 'TAI_B04_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'SpiritCircle.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
