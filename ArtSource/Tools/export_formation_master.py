"""TAI_U13. A jade focus and eight independently hinged sword sectors. Metres."""
import json
from math import pi, tan
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple import disciple, PIVOTS
from export_parts import export_piece
from realm_geometry import prism

CENTER = (1.21, 0, 1.58)
FOCUS = (*CENTER[:2], CENTER[2]+.28)
ROOTS = {k: PIVOTS[k] for k in ('Body', 'Head', 'Thigh', 'Boot')}
ROOTS.update(Sleeve=(0, -.32, 1.75), SleeveFar=(0, .32, 1.75),
             Palm=(.20, -.53, 1.34), PalmFar=(.20, .53, 1.34),
             Cuff=(.46, -.51, 1.37), CuffFar=(.46, .51, 1.37),
             Petal=CENTER, Jewel=CENTER)


def robes(m):
    m.part = 'Body'
    m.rod((0, 0, 1.71), (0, 0, 1.92), .36, 'glass', .232, 10)
    m.rod((0, 0, 1.16), (0, 0, 1.25), .29, 'signal', .268, 10)
    for s in (-1, 1):
        m.rod((.29, s*.03, 1.21), (.324, s*.088, .666), .043, 'signal', .029, 6)
        m.rod((.066, s*.33, 1.81), (-.229, s*.227, 1.53), .165, 'glass', .107, 8)
        m.ball((-.042, s*.34, 1.89), (.204, .148, .069), 'lamp', (-s*.35, -.21, 0))
        for a, b, mat in ((0., .48, 'glass'), (.48, .9, 'white'), (.9, 1., 'mint')):
            verts = [(x+.066*t+d, s*(.02+w*t), z+.12*t)
                     for x, w, z in [(-.18, .22, 1.26), (-.36, .35, .82), (-.69, .51, .29)]
                     for t, d in ((a, 0), (a, .055), (b, .055), (b, 0))]
            m.add(verts, prism(4, 3), mat)
    m.part = 'Head'
    m.ball((.046, 0, 2.096), (.228, .201, .254), 'horn')
    m.ball((-.044, 0, 2.212), (.259, .248, .231), 'slate')
    m.ball((-.139, 0, 2.417), (.158, .149, .142), 'ceramic')
    m.rod((-.114, 0, 2.449), (-.089, 0, 2.54), .138, 'gold', .083, 8)
    m.rod((-.089, 0, 2.53), (-.064, 0, 2.79), .071, 'mint', .116, 5)
    m.rod((.175, 0, 2.024), (.277, 0, 1.763), .127, 'slate', .017, 7)
    for s in (-1, 1):
        m.rod((.262, s*.036, 2.124), (.224, s*.134, 2.158), .023, 'graphite', .013, 6)
        m.rod((.266, s*.018, 2.027), (.244, s*.142, 1.953), .033, 'ceramic', .012, 6)
        m.rod((.069, s*.189, 2.232), (.047, s*.172, 1.932), .058, 'slate', .009, 6)


def sleeve(m, s):
    suffix = 'Far' if s > 0 else ''
    upper, lower, tail = (k+suffix for k in ('Sleeve', 'Palm', 'Cuff'))
    a, b = Vector(ROOTS[upper]), Vector(ROOTS[lower])
    c = Vector((.755, s*.454, 1.403))
    m.part = upper
    m.rod(a, b, .179, 'white', .207, 9)
    m.rod(a, a.lerp(b, .35), .203, 'glass', .223, 9)
    m.rod(a.lerp(b, .32), a.lerp(b, .42), .227, 'mint', .217, 9)
    m.part = lower
    m.ball(b, (.196, .197, .199), 'white')
    m.rod(b, b.lerp(c, .626), .195, 'white', .163, 9)
    m.rod(b.lerp(c, .598), b.lerp(c, .735), .179, 'glass', .151, 9)
    m.rod(b.lerp(c, .728), b.lerp(c, .8), .147, 'mint', .129, 9)
    m.ball(c, (.164, .092, .057), 'horn', (0, -.13, 0))
    m.rod(c, c+Vector((.087, -s*.105, .036)), .036, 'horn', .024, 6)
    m.part = tail
    for low, high, mat in ((0., .71, 'white'), (.71, .84, 'mint'), (.84, 1., 'glass')):
        verts = [(x+w*t, s*(y+d), z-.077*t)
                 for x, y, z, w in [(.077, .52, 1.432, .49), (-.055, .59, .96, .567),
                                     (-.392, .695, .544, .473)]
                 for t, d in ((low, -.061), (high, -.061), (high, .061), (low, .061))]
        m.add(verts, prism(4, 3), mat)


def instrument(m):
    m.part = 'Jewel'
    for bottom, top, radius, end, mat in ((-.075, .047, .102, .171, 'gold'),
                                          (.047, .137, .127, .134, 'mint'),
                                          (.137, .28, .134, .003, 'lamp')):
        m.rod((*CENTER[:2], CENTER[2]+bottom), (*CENTER[:2], CENTER[2]+top), radius, mat, end, 8)
    for i in range(8):
        m.part = 'Petal' if not i else f'Petal{i}'
        rot = (0, 0, i*pi/4)

        def relief(points, bottom, top, mat):
            m.add([(x, y, z) for z in (bottom, top) for x, y in points],
                  prism(len(points), 2), mat, CENTER, rot)

        for inner, outer, z, mat in [(.089, .654, .038, 'glass'), (.654, .686, .044, 'mint'),
                                      (.686, .72, .047, 'gold')]:
            l, r = inner*tan(pi/8), outer*tan(pi/8)
            relief([(inner, -l), (outer, -r), (outer, r), (inner, l)], -.058, z, mat)
        relief([(.183, 0), (.34, -.058), (.529, -.034), (.529, .034),
                (.34, .058)], .037, .058, 'white')
        relief([(.505, -.103), (.552, -.087), (.552, .087), (.505, .103)], .038, .061, 'gold')
        relief([(.546, -.027), (.633, -.037), (.633, .037), (.546, .027)], .038, .055, 'mint')


def build():
    m = disciple()
    m.key = 'TAI_U13_Mesh'
    m.parts = {k: v for k, v in m.parts.items() if k in ('Body', 'Boot', 'BootFar', 'Thigh', 'ThighFar')}
    m.sockets = dict(Focus=FOCUS, Hand_R=(.755, -.454, 1.403), Hand_L=(.755, .454, 1.403))
    robes(m)
    for side in (-1, 1):
        sleeve(m, side)
    instrument(m)
    return m


if __name__ == '__main__':
    folder = 'FormationMaster'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    anchors = {'Palm': 'Hand_R', 'PalmFar': 'Hand_L', 'Jewel': 'Focus'}
    for name, pivot in ROOTS.items():
        key = anchors.get(name)
        export_piece(model, name, [name], pivot, folder, 'TAI_U13_',
                     {key: model.sockets[key]} if key else None)
    entry.update(Pivots=ROOTS)
    (export_realm.OUT/'FormationMaster.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
