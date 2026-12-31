"""TAI_B09. Six articulated lightning needles around a central conductor, metres."""
import json
from math import pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from export_spirit_circle import band, radial
from realm_geometry import Model

SOCKETS = dict(Muzzle=(0, 0, 8.12))
PIVOTS = dict(Base=(0, 0, 0), Pier=(0, 0, .64), Ring=(0, 0, 3.35), Spindle=(0, 0, 3.56))


def thunder_array():
    m = Model('TAI_B09_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .32), (3.53, 3.53, .64)), ((0, 0, 1.97), (1.82, 1.82, 2.66))]
    box, rod = m.box, m.rod

    def tiers(rows):
        for low, high, bottom, top, mat in rows:
            rod((0, 0, low), (0, 0, high), bottom, mat, top, 12)

    m.part = 'Base'
    tiers(((0, .24, 1.97, 1.89, 'slate'), (.24, .31, 1.91, 1.89, 'gold'),
           (.31, .55, 1.84, 1.79, 'patina'), (.55, .65, 1.81, 1.78, 'silk'),
           (.65, .79, 1.45, 1.31, 'graphite')))
    for i in range(6):
        a = (i+.5)*tau/6
        band(m, a-.32, a+.32, 1.51, 1.71, .64, .72, 'lamp', 5)
        box(radial(a, 1.76, .42), (.21, .69, .23), 'lamp', rot=(0, 0, a))
    m.part = 'Pier'
    tiers(((.64, .92, 1.27, 1.19, 'gold'), (.92, 2.83, 1.15, .77, 'patina'),
           (2.83, 3.26, .81, 1.49, 'slate'), (3.26, 3.36, 1.56, 1.56, 'gold'),
           (3.36, 3.56, 1.64, 1.64, 'graphite')))
    for i in range(6):
        a = (i+.25)*tau/6
        rod(radial(a, 1.12, .85), radial(a, .85, 2.84), .19, 'lacquer', .135, 8)
        rod(radial(a, .85, 2.79), radial(a, 1.45, 3.28), .15, 'gold', .19, 8)
        for z, r in ((1.1, 1.09), (2.61, .89)):
            rod(radial(a, r, z), radial(a, r, z+.15), .216, 'gold', n=8)
        box(radial(a+pi/6, .98, 1.91), (.12, .5, .5), 'gold', rot=(pi/4, 0, a+pi/6))
        box(radial(a+pi/6, 1.055, 1.91), (.08, .33, .33), 'mint', rot=(pi/4, 0, a+pi/6))
    m.part = 'Ring'
    for i in range(6):
        a = (i+.25)*tau/6
        for inner, outer, z, h, mat in ((1.48, 1.76, 3.35, .16, 'lamp'),
                                        (1.57, 1.81, 3.51, .09, 'gold'),
                                        (.62, 1.54, 3.56, .09, 'patina'),
                                        (.81, .99, 3.65, .07, 'mint')):
            band(m, a-.49, a+.49, inner, outer, z, z+h, mat, 5)
        rod(radial(a, 1.31, 3.53), radial(a, 1.31, 3.85), .36, 'gold', .28, 8)
        rod(radial(a, 1.31, 3.81), radial(a, 1.31, 3.93), .32, 'glass', n=8)
    m.part = 'Spindle'
    tiers(((3.56, 4.19, .64, .42, 'patina'), (4.19, 4.32, .47, .47, 'gold'),
           (4.32, 5.76, .34, .26, 'lacquer'), (5.76, 5.93, .45, .42, 'gold'),
           (5.93, 6.56, .47, .32, 'glass'), (6.56, 7.48, .32, .16, 'mint'),
           (7.48, 8.12, .16, .008, 'gold')))
    for i in range(4):
        z = 4.47+i*.33
        rod((0, 0, z), (0, 0, z+.11), .41, 'silk', .39, 8)
    for i in range(6):
        a = (i+.25)*tau/6
        m.part = f'Needle{i}'
        x, y, z = PIVOTS[m.part] = radial(a, 1.31, 3.93)
        for lo, hi, r, end, mat in ((0, .38, .255, .18, 'patina'), (.38, 1.65, .174, .13, 'silk'),
                                   (1.65, 1.83, .25, .24, 'gold'), (1.83, 2.27, .23, .15, 'mint'),
                                   (2.27, 3.24, .15, .006, 'gold')):
            rod((x, y, z+lo), (x, y, z+hi), r, mat, end, 6)
        for h in (.41, .77, 1.13):
            rod((x, y, z+h), (x, y, z+h+.09), .208, 'gold', n=8)
        for side in (-1, 1):
            rod((x, y, z+1.68), radial(a, 1.31, z+2.04, .31*side), .092, 'patina', .03, 6)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'ThunderArray'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', thunder_array)
    model = thunder_array()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = SOCKETS if name == 'Spindle' else None
        if name.startswith('Needle'):
            sockets = dict(Tip=(*pivot[:2], pivot[2]+3.24))
        export_piece(model, name, [name], pivot, 'ThunderArray', 'TAI_B09_', sockets)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'ThunderArray.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
