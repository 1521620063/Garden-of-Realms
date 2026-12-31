"""TAI_B07. Suspended jade hammer between paired workshops. Dimensions in metres."""
import json
from math import pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple_yard import roof
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Exit=(0, -6.5, 0))
PIVOTS = dict(Base=(0, 0, 0), Frame=(0, .36, .38), Hammer=(0, .36, 3.04),
              Handle=(0, .36, 5.41), Furnace=(0, 2.33, .38), Billet=(0, .36, 1.51),
              Fire=(0, 1.54, 1.64), Anvil=(0, .36, .38))


def forge():
    m = Model('TAI_B07_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .19), (9.8, 7.8, .38)), ((0, 2.42, 1.68), (3.24, 2.12, 2.6))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .12), (9.86, 7.86, .24), 'graphite', .08, taper=.98)
    box((0, 0, .31), (9.68, 7.68, .14), 'stone', .04)
    box((0, -1.76, .4), (3.26, 3.84, .08), 'slate')
    for s in (-1, 1):
        box((s*1.43, -1.75, .46), (.12, 3.88, .07), 'gold')
        for j in range(4):
            box((s*.76, -1.18-.65*j, .46), (.84, .113, .07), 'mint', .025, (0, 0, s*.36))
        box((s*3.43, -3.4, .58), (2.38, .58, .41), 'patina')
        box((s*3.43, -3.56, .85), (2.24, .32, .18), 'lamp')
    m.part = 'Frame'
    for s in (-1, 1):
        x = 1.98*s
        for z, w, depth, h, mat in ((.68, .93, 1.22, .6, 'slate'), (1.06, .87, 1.06, .19, 'gold'),
                                    (3.16, .62, .74, 4.12, 'lacquer'), (4.94, .91, 1., .39, 'patina'),
                                    (5.19, 1.1, 1.14, .19, 'gold')):
            box((x, .36, z), (w, depth, h), mat, .05)
        box((x, -.025, 3.08), (.22, .075, 3.63), 'bark')
        for y in (-.04, .76):
            rod((x, y, 4.05), (x-s*.86, y, 5.27), .137, 'wood', .19, 8)
            box((x, y, 3.61), (.61, .155, .61), 'gold', .035, (0, pi/4, 0))
            box((x, y, 3.61), (.41, .18, .41), 'mint', .034, (0, pi/4, 0))
    box((0, .36, 5.64), (6.02, 1.02, .76), 'earth', .09)
    box((0, .36, 6.05), (6.42, 1.17, .16), 'gold')
    box((0, .36, 6.21), (6.62, 1.35, .24), 'patina', .058)
    for s in (-1, 1):
        for y in (-.21, .93):
            rod((s*2.38, y, 6.19), (s*3.66, y, 6.78), .19, 'patina', .065, 7)
            rod((s*3.25, y, 6.59), (s*3.72, y, 6.84), .135, 'gold', .027, 7)
        for x in (s*.84, s*2.03, s*2.77):
            box((x, .36, 5.66), (.19, 1.08, .83), 'gold')
    for z, radius, mat in ((5.31, .64, 'gold'), (5.55, .69, 'patina'), (6.32, .61, 'patina'), (6.55, .45, 'gold')):
        rod((0, .36, z-.12), (0, .36, z+.12), radius, mat, n=8)
    m.ball((0, .36, 6.77), (.36, .36, .53), 'mint')
    m.part = 'Handle'
    rod((0, .36, 3.5), (0, .36, 5.41), .254, 'steel', n=8)
    for j in range(5):
        z = 3.66+j*.36
        rod((0, .36, z), (0, .36, z+.105), .32, 'gold' if j % 2 else 'mint', n=8)
    m.part = 'Hammer'
    for z, w, d, h, mat in ((2.39, 2., 1.18, .23, 'steel'), (2.61, 2.35, 1.43, .23, 'gold'),
                            (3.12, 2.58, 1.58, .83, 'patina'), (3.58, 2.35, 1.43, .18, 'gold')):
        box((0, .36, z), (w, d, h), mat, .066)
    for s in (-1, 1):
        box((.92*s, .36, 3.12), (.2, 1.66, .93), 'mint')
        box((0, .36+s*.81, 3.12), (.71, .13, .71), 'gold', .04, (0, pi/4, 0))
        box((0, .36+s*.89, 3.12), (.49, .15, .49), 'glass', .04, (0, pi/4, 0))
    m.part = 'Anvil'
    for z, w, d, h, mat in ((.57, 2.38, 1.62, .38, 'slate'), (.91, 1.71, 1.25, .4, 'graphite'),
                            (1.16, 2.06, 1.36, .14, 'gold'), (1.32, 2.41, 1.49, .18, 'steel')):
        box((0, .36, z), (w, d, h), mat)
    m.part = 'Billet'
    box((0, .36, 1.51), (1.35, .63, .2), 'orange', .055)
    box((0, .36, 1.618), (.91, .44, .049), 'amber')
    m.part = 'Furnace'
    rod((0, 2.72, .38), (0, 2.72, 2.49), 1.18, 'slate', .99, 8)
    rod((0, 2.72, 2.47), (0, 2.72, 3.25), 1.03, 'steel', .65, 8)
    for z, r, mat in ((.54, 1.2, 'steel'), (2.43, 1.06, 'gold'), (3.24, .76, 'gold'), (3.55, .63, 'patina')):
        rod((0, 2.72, z-.11), (0, 2.72, z+.12), r, mat, n=8)
    box((0, 1.62, 1.62), (1.68, .39, 1.37), 'graphite')
    for s in (-1, 1):
        box((s*.88, 1.56, 1.62), (.13, .46, 1.47), 'gold')
    m.part = 'Fire'
    box((0, 1.39, 1.64), (1.41, .13, 1.07), 'orange')
    for j in range(5):
        box((.27*(j-2), 1.31, 1.54), (.16, .08, .63+.17*(j % 2)), 'amber')
    for i, s in enumerate((-1, 1)):
        x = 3.47*s
        m.part = f'Wing{i}'
        PIVOTS[m.part] = (x, .25, .38)
        m.colliders.append(((x, .25, 1.78), (2.17, 5.11, 2.8)))
        box((x, .25, 1.78), (2.19, 5.21, 2.8), 'silk')
        for u in (-1, 1):
            for y in (-2.38, .25, 2.88):
                rod((x+u*1.06, y, .38), (x+u*1.06, y, 3.35), .14, 'lacquer', n=8)
                rod((x+u*1.06, y, .38), (x+u*1.06, y, .73), .19, 'gold', n=8)
            box((x, .25+u*2.62, 1.79), (1.63, .13, 1.81), 'patina')
            for j in (-1, 0, 1):
                box((x+.38*j, .25+u*2.71, 1.77), (.106, .105, 1.65), 'wood')
            box((x+s*1.13, .25+u*1.29, 1.91), (.16, 1.95, 1.43), 'glass')
        box((x, .25, 3.21), (2.42, 5.72, .23), 'bark')
        roof(m, x, .25, 4.31, 3.21, 1.39, True)
        m.part = f'Door{i}'
        PIVOTS[m.part] = (s*1.71, -1.84, .44)
        box((s*.855, -1.84, 1.29), (1.71, .23, 1.7), 'lacquer')
        for z in (.62, 1.93):
            box((s*.855, -1.84, z), (1.73, .28, .14), 'gold')
        box((s*.36, -1.99, 1.29), (.41, .13, .41), 'patina', rot=(0, pi/4, 0))
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SpiritForge'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', forge)
    model = forge()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'SpiritForge', 'TAI_B07_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'SpiritForge.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
