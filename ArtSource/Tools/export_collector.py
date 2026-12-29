"""ARC_U01. Six ivory arc segments around a three-leaf crystal case, metres."""
from math import cos, sin, tau
from pathlib import Path
import sys
import json

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE

EXTRA = dict(indigo='42316C', rune='B186FC', crystal='8BDEFF')
PALETTE.update(EXTRA)
PIVOTS = dict(Base=(0, 0, .31), Arc=(0, 0, 1.33), Dial=(0, 0, 1.39),
              Case=(0, 0, 1.02), Cargo=(0, 0, 1.02))


def collector():
    m = Model('ARC_U01_Mesh')
    m.sockets = dict(Cargo=PIVOTS['Cargo'])
    m.colliders = [((0, 0, .87), (3.7, 3.7, 1.74))]

    def point(a, r, z):
        return r*cos(a), r*sin(a), z

    def band(r, width, z, height, material, angle, span, steps):
        verts = [point(angle+span*(i/steps-.5), r+x*width/2, z+y*height/2)
                 for i in range(steps+1) for x, y in ((-1,-1), (1,-1), (1,1), (-1,1))]
        faces = [(0, 1, 2, 3), tuple(range(4*steps+3, 4*steps-1, -1))]
        for i in range(steps):
            for j in range(4):
                k, l = 4*i+j, 4*i+(j+1)%4
                faces.append((k, k+4, l+4, l))
        m.add(verts, faces, material)

    m.part = 'Base'
    m.rod((0, 0, .02), (0, 0, .49), .45, 'indigo', .85, 12)
    m.rod((0, 0, .49), (0, 0, .6), .89, 'gold', .86, 12)
    m.rod((0, 0, .6), (0, 0, .96), .73, 'indigo', .46, 12)
    for i in range(3):
        a = i*tau/3
        m.rod(point(a, .5, .34), point(a, 1.49, 1.17), .13, 'gold', .09, 6)
        m.box(point(a, 1.04, .45), (.83, .36, .33), 'stone', .07, (0, -.36, a), .76)
    for i in range(6):
        m.part = 'Arc' if not i else f'Arc{i}'
        a = i*tau/6
        band(1.86, .64, 1.32, .36, 'indigo', a, .966, 8)
        band(1.86, .56, 1.55, .11, 'white', a, .88, 8)
        band(2.18, .085, 1.36, .21, 'gold', a, .937, 8)
        band(1.86, .15, 1.62, .035, 'gold', a, .76, 6)
        m.box(point(a, 1.89, 1.66), (.45, .45, .19), 'gold', .04, (0, 0, a+tau/8), .68)
        m.rod(point(a, 1.89, 1.74), point(a, 1.89, 1.94), .18, 'lamp', .04, 4)
    m.part = 'Dial'
    band(1.19, .16, 1.4, .16, 'gold', 0, tau-.021, 32)
    for i in range(13):
        a = i*tau/13
        m.box(point(a, 1.2, 1.51), (.32 if i == 0 else .2, .094, .108),
              'rune' if i else 'amber', .018, (0, 0, a))
    for i in range(3):
        m.part = 'Case' if not i else f'Case{i}'
        a = i*tau/3
        band(.58, .21, 1.38, .66, 'indigo', a, 1.85, 6)
        band(.58, .26, 1.74, .12, 'gold', a, 1.87, 6)
        m.box(point(a, .69, 1.52), (.13, .28, .57), 'rune', .04, (0, -.24, a))
    m.part = 'Cargo'
    for x, y, h, r in ((0, 0, 1.45, .32), (.22, -.2, .96, .16), (-.2, .21, 1.13, .16)):
        m.rod((x, y, 1.02), (x, y, 1.02+h*.66), r*.57, 'crystal', r, 5)
        m.rod((x, y, 1.02+h*.66), (x, y, 1.02+h), r, 'lamp', .012, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Collector'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', collector)
    export_realm.reset()
    model = collector()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Collector', 'ARC_U01_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Collector.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
