"""TAI_U15. Flying jade dragon, nine linked spine sections. Metres, +X forward."""
import json
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

BACK = [(3.4, 0, 2.1), (2.58, -.33, 1.8), (1.63, -.78, 1.36), (.55, -.7, 1.22),
        (-.52, .05, 1.54), (-1.44, .77, 1.82), (-2.54, .95, 1.58),
        (-3.65, .45, 1.33), (-4.55, -.5, 1.52), (-5.5, -.74, 1.87)]
RADII = [.54, .516, .57, .552, .478, .453, .414, .319, .215, .092]
MOUTH = (5.22, 0, 2.04)
PIVOTS = dict(Head=BACK[0], Jaw=(3.89, 0, 1.94), Horn=(3.75, -.37, 2.72),
              Whisker=(4.87, -.323, 2.255))
PIVOTS.update({f'Spine{i}': point for i, point in enumerate(BACK[:-1])})
PIVOTS['Cloud'] = (0, 0, 0)


def branch(m, points, widths, color, sides=7):
    for a, b, r, end in zip(points, points[1:], widths, widths[1:]):
        m.rod(a, b, r, color, end, sides)


def face(m):
    m.part = 'Head'
    m.ball((3.827, 0, 2.336), (.744, .667, .629), 'glass')
    m.ball((4.057, 0, 2.419), (.646, .534, .504), 'mint')
    m.rod((4.18, 0, 2.372), (4.939, 0, 2.309), .392, 'mint', .292, 8)
    m.ball((4.806, 0, 2.233), (.337, .391, .189), 'white')
    m.ball((4.92, 0, 2.382), (.197, .348, .169), 'glass')
    m.rod((3.636, 0, 2.846), (3.082, 0, 3.236), .196, 'gold', .009, 5)
    m.rod((3.953, 0, 2.944), (3.618, 0, 3.108), .143, 'lamp', .02, 6)
    for s in (-1, 1):
        m.part = 'Head'
        m.ball((4.33, s*.438, 2.456), (.183, .109, .133), 'amber')
        m.ball((4.42, s*.507, 2.452), (.071, .053, .101), 'graphite')
        m.ball((5.048, s*.162, 2.465), (.055, .075, .041), 'graphite')
        m.rod((4.441, s*.381, 2.547), (3.84, s*.765, 2.799), .092, 'gold', .025, 6)
        m.rod((4.71, s*.24, 2.176), (4.83, s*.231, 1.891), .091, 'white', .008, 6)
        m.rod((4.12, s*.479, 2.302), (3.609, s*.808, 2.082), .157, 'white', .025, 6)
        for i in range(5):
            z = 1.893 + i*.191
            m.rod((3.831, s*.441, z), (2.579-i*.035, s*(.853-i*.032), z+.035+i*.106),
                  .204, 'glass' if i % 2 == 0 else 'mint', .012, 6)
        m.ball((3.394, s*.53, 2.525), (.283, .169, .152), 'lamp', (0, .38, -s*.23))
        m.part = 'Horn' if s == -1 else 'HornFar'
        branch(m, [(3.75, s*.37, 2.72), (3.45, s*.55, 3.101), (3.047, s*.765, 3.384),
                   (2.752, s*.914, 3.804)], [.139, .12, .085, .009], 'horn')
        branch(m, [(3.456, s*.55, 3.096), (3.062, s*1.015, 3.112),
                   (2.743, s*1.212, 3.349)], [.103, .073, .007], 'gold')
        m.rod((3.127, s*.72, 3.327), (3.195, s*.769, 3.705), .083, 'white', .007, 6)
        m.part = 'Whisker' if s == -1 else 'WhiskerFar'
        branch(m, [(4.87, s*.323, 2.255), (4.94, s*.722, 2.116), (4.684, s*1.09, 2.004),
                   (4.065, s*1.282, 2.167), (3.539, s*1.44, 2.414), (3.009, s*1.688, 2.365),
                   (2.825, s*1.835, 2.188)], [.063, .059, .054, .048, .041, .026, .006], 'amber')
    m.part = 'Jaw'
    m.rod((3.826, 0, 1.933), (4.936, 0, 1.817), .303, 'white', .168, 8)
    m.rod((4.006, 0, 2.071), (4.868, 0, 1.894), .192, 'signal', .106, 7)
    m.rod((4.67, 0, 1.825), (4.775, 0, 1.344), .152, 'horn', .012, 6)


def limb(m, root, s):
    a = root + Vector((0, s*.289, -.037))
    b = root + Vector((-.486, s*.792, -.555))
    c = root + Vector((-.182, s*1.057, -1.102))
    m.rod(a, b, .268, 'mint', .188, 8)
    m.ball(b, (.232, .208, .192), 'glass')
    m.rod(b, c, .197, 'glass', .124, 7)
    m.rod(b.lerp(c, .64), b.lerp(c, .81), .169, 'gold', .153, 7)
    m.ball(c, (.223, .194, .13), 'mint')
    for j in (-1, 0, 1):
        claw = c + Vector((.24, j*.17, -.073))
        m.rod(c, claw, .076, 'glass', .058, 6)
        m.rod(claw, claw + Vector((.089, 0, -.132)), .061, 'horn', .007, 5)


def build():
    m = Model('TAI_U15_Mesh')
    m.sockets = dict(Mouth=MOUTH)
    m.colliders = [((0, 0, 1.71), (6.44, 1.83, 1.893))]
    face(m)
    for i in range(9):
        m.part = f'Spine{i}'
        a, b = map(Vector, BACK[i:i+2])
        r, end = RADII[i:i+2]
        m.ball(a, (r, r, r), 'glass')
        m.rod(a, b, r, 'mint', end, 11)
        m.rod(a-Vector((0, 0, r*.406)), b-Vector((0, 0, end*.406)), r*.689, 'white', end*.689, 9)
        for k in range(3):
            t = (k+.34)/3
            mid = a.lerp(b, t)
            w = r+(end-r)*t
            m.rod(mid+Vector((0, 0, w*.804)), mid+Vector((-.69*w, 0, w*1.618)),
                  w*.287, 'gold', .006, 5)
            for s in (-1, 1):
                m.rod(mid + Vector((0, s*.615*w, .58*w)), mid + Vector((-w*.75, s*w, .54*w)),
                      w*.307, 'glass' if k == 1 else 'mint', .006, 6)
        if i in (2, 5):
            for s in (-1, 1):
                limb(m, a.lerp(b, .35), s)
        if i == 8:
            for j in (-1, 0, 1):
                mid = b + Vector((-.355, j*.229, .28))
                m.rod(b, mid, .083, 'gold', .152, 6)
                m.rod(mid, b+Vector((-.76, j*.508, .693-abs(j)*.176)), .156,
                      'signal' if j == 0 else 'mint', .009, 6)
    return m


if __name__ == '__main__':
    folder = 'SkyDragon'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    model.part = 'Cloud'
    for x, y, z, r in [(0, 0, 0, .43), (-.24, .26, -.08, .26), (-.17, -.26, .047, .301)]:
        model.ball((x, y, z), (r*1.28, r, r*.85), 'ceramic')
    model.rod((.21, 0, 0), (-.89, 0, 0), .208, 'mint', .018, 7)
    anchors = {'Head': dict(Mouth=MOUTH, Jaw=PIVOTS['Jaw'], Horn=PIVOTS['Horn'], Whisker=PIVOTS['Whisker'])}
    for i in range(9):
        # Blender numbers repeated object names. Use stable, unique socket names across all exports.
        anchors[f'Spine{i}'] = {f'Next{i}': BACK[i+1]}
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, folder, 'TAI_U15_', anchors.get(name))
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'SkyDragon.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
