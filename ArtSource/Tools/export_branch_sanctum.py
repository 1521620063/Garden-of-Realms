"""TAI_B10. Survey banner, retreat pavilion and split formation disc, in metres."""
import json
from math import cos, pi, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from export_spirit_circle import band
from realm_geometry import Model

SOCKETS = dict(Sensor=(0, 1.91, 7.87), Retreat=(1.51, -.52, .72), Formation=(-.94, -.55, .86))
PIVOTS = dict(Base=(0, 0, 0), Mast=(0, 1.91, .54), Banner=(0, 1.91, 6.91),
              Cord=(0, 1.91, 7.14), Chamber=(1.51, -.52, .54), Seal=(-.94, -.55, .86))


def branch_sanctum():
    m = Model('TAI_B10_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .27), (5.9, 5.9, .54)), ((1.51, -.52, 1.73), (1.91, 2.84, 2.38))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .18), (5.94, 5.94, .36), 'slate', .095, taper=.95)
    box((0, 0, .37), (5.81, 5.81, .095), 'gold')
    box((0, 0, .48), (5.75, 5.75, .12), 'stone')
    for s in (-1, 1):
        box((s*2.88, 0, .27), (.105, 3.35, .19), 'lamp')
        box((0, s*2.88, .27), (3.35, .105, .19), 'lamp')
        box((s*2.61, 0, .55), (.074, 4.95, .04), 'patina')
        box((0, s*2.61, .55), (4.95, .074, .04), 'patina')
    for i in range(4):
        x, y = (2.43 if i % 2 else -2.43), (2.43 if i > 1 else -2.43)
        m.part = f'Post{i}'
        PIVOTS[m.part] = (x, y, .54)
        box((x, y, .69), (.78, .78, .3), 'graphite', taper=.78)
        box((x, y, 1.17), (.45, .45, .86), 'lacquer', taper=.83)
        box((x, y, 1.6), (.57, .57, .16), 'gold')
        rod((x, y, 1.68), (x, y, 1.99), .3, 'mint', .038, 4)
    m.part = 'Mast'
    for low, high, r, cap, mat in ((.54, .92, .73, .59, 'slate'), (.92, 1.04, .62, .62, 'gold'),
                                   (1.04, 1.61, .52, .29, 'patina'), (1.61, 7.26, .194, .141, 'lacquer'),
                                   (7.23, 7.54, .34, .22, 'gold'), (7.54, 7.87, .23, .035, 'mint')):
        rod((0, 1.91, low), (0, 1.91, high), r, mat, cap, 8)
    for z in (1.67, 2.12, 3.83, 5.74, 6.9):
        rod((0, 1.91, z), (0, 1.91, z+.12), .234, 'gold', n=8)
    m.part = 'Cord'
    rod((0, 2.25, 7.04), (0, -.63, 7.04), .096, 'patina', n=8)
    rod((0, 1.91, 7.14), (0, -.55, 7.04), .047, 'gold', n=6)
    for y in (1.54, -.43):
        rod((0, y, 7.08), (0, y, 4.54), .035, 'gold', n=6)
        rod((0, y, 4.57), (0, y, 4.18), .045, 'lacquer', .13, 6)
    m.part = 'Banner'
    # The free hem is scalloped. Each vertical strip meets the adjacent strip along a shared edge.
    def edge(i, t):
        return (.13*sin(i*pi/4)*t, 1.51-i*.16, 6.98-t*(2.06+.41*abs(i-6)/6))
    for i in range(12):
        for j in range(3):
            strip = [edge(k, t/3) for t in (j, j+1) for k in (i, i+1)]
            m.add(strip+[(x+.044, y, z) for x, y, z in strip],
                  [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)],
                  'gold' if i in (0, 11) else 'patina')
        rod(edge(i, 1), edge(i+1, 1), .043, 'gold', n=5)
    for x in (-.124,.164):
        box((x, .55, 5.99), (.056, .95, .95), 'silk', rot=(pi/4, 0, 0))
        box((x*1.25, .55, 5.99), (.072, .6, .6), 'mint', rot=(pi/4, 0, 0))
    m.part = 'Chamber'
    box((1.51, -.52, .63), (2.04, 2.99, .18), 'slate')
    box((2.39, -.52, 1.61), (.2, 2.93, 1.86), 'silk')
    for s in (-1, 1):
        y = -.52+s*1.33
        box((1.51, y, 1.61), (1.78, .21, 1.86), 'silk')
        for x in (.61, 2.41):
            rod((x, y, .66), (x, y, 2.64), .13, 'lacquer', n=8)
            rod((x, y, .69), (x, y, .99), .17, 'gold', n=8)
        box((1.51, y+s*.12, 1.69), (1.11, .073, .98), 'glass')
        for j in (-1, 0, 1):
            box((1.51+.33*j, y+s*.18, 1.69), (.059, .073, .98), 'wood')
    box((1.51, -.52, 2.58), (2.18, 3.12, .19), 'bark')
    for s in (-1, 1):
        for i in range(12):
            def tile(j, k):
                t = (j-6)/6
                return (1.51+s*1.29*k, -.52+t*(1.48+.27*k), 3.57-.83*k*(1.55-.55*k)+.36*t**4)
            strip = [tile(j, k) for k in (0, .5, 1) for j in (i, i+1)]
            m.add(strip+[(x, y, z-.13) for x, y, z in strip],
                  [(0, 1, 3, 2), (2, 3, 5, 4), (6, 8, 9, 7), (8, 10, 11, 9),
                   (0, 6, 7, 1), (4, 5, 11, 10), (0, 2, 8, 6), (2, 4, 10, 8),
                   (1, 7, 9, 3), (3, 9, 11, 5)], 'patina')
            rod(tile(i, 1), tile(i+1, 1), .065, 'gold', n=6)
            if s > 0:
                rod(tile(i, 0), tile(i+1, 0), .095, 'silk', n=6)
    for s, suffix in ((1, 'L'), (-1, 'R')):
        y = -.52+s*.59
        m.part = 'Door'+suffix
        PIVOTS[m.part] = (.61, y, .72)
        box((.61, y, 1.59), (.135, 1.175, 1.74), 'patina')
        for z in (.86, 2.34):
            box((.53, y, z), (.082, 1.17, .09), 'gold')
        for j in (-1, 0, 1):
            box((.53, y+j*.32, 1.59), (.092, .075, 1.37), 'wood')
        m.part = 'Disc'+suffix
        PIVOTS[m.part] = (-.94, -.55, .54)
        for inner, outer, z, mat in ((.01, 1.02, .54, 'slate'), (1.02, 1.16, .54, 'gold'),
                                     (1.16, 1.31, .54, 'patina'), (.89, .98, .79, 'mint')):
            band(m, 0 if s > 0 else pi, pi if s > 0 else tau, inner, outer, z, z+.25 if z < .6 else .85, mat, 18)
        vertices = m.parts[m.part][0]
        for v in vertices:
            v.x -= 94
            v.y -= 55
    m.part = 'Seal'
    for i in range(3):
        a = i*tau/3
        box((-.94+.62*cos(a), -.55+.62*sin(a), .845), (.43, .43, .11), 'mint', rot=(0, 0, a+pi/4))
    rod((-.94, -.55, .79), (-.94, -.55, .9), .35, 'gold', .32, 8)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'BranchSanctum'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', branch_sanctum)
    model = branch_sanctum()
    anchors = dict(Base='Formation', Chamber='Retreat', Mast='Sensor')
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {anchors[name]: SOCKETS[anchors[name]]} if name in anchors else None
        export_piece(model, name, [name], pivot, 'BranchSanctum', 'TAI_B10_', sockets)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'BranchSanctum.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
