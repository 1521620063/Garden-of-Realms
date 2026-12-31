"""TAI_U14. Grounded elite with a suspended greatsword and two hinged blades, metres."""
import json
from math import pi, radians
from pathlib import Path
import sys

from mathutils import Vector, Matrix

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple import disciple, PIVOTS
from export_parts import export_piece
from realm_geometry import prism

ROOT = (-1.12, 0, 3.44)
TIP = (ROOT[0], 0, .36)
HINGE = (ROOT[0], -.49, 3.32)
ROOTS = {k: PIVOTS[k] for k in ('Body', 'Head', 'Thigh', 'Boot')}
ROOTS.update(Sleeve=(0, -.41, 1.79), SleeveFar=(0, .41, 1.79),
             Palm=(.13, -.63, 1.47), PalmFar=(.13, .63, 1.47),
             Mantle=(-.2, 0, 1.64), GreatBlade=ROOT, Wing=HINGE)


def dress(m):
    m.part = 'Body'
    m.rod((0, 0, 1.27), (0, 0, 1.79), .291, 'graphite', .415, 12)
    m.rod((0, 0, 1.17), (0, 0, 1.29), .329, 'signal', .314, 10)
    m.box((.327, 0, 1.225), (.078, .19, .19), 'gold', .017, (pi/4, 0, 0))
    for s in (-1, 1):
        m.rod((.195, s*.198, 1.91), (.312, -s*.107, 1.348), .091, 'white', .056, 6)
        m.rod((.323, s*.05, 1.23), (.457, s*.138, .739), .042, 'signal', .031, 7)
        m.box((.142, s*.344, .858), (.473, .121, .752), 'white', .019, (s*.397, -.177, 0), .58)
        m.box((.178, s*.465, .608), (.428, .137, .096), 'glass', .017, (s*.397, -.177, 0))
        m.rod((-.007, s*.267, 1.776), (-.036, s*.645, 1.949), .231, 'glass', .259, 5)
        m.rod((-.036, s*.645, 1.949), (-.066, s*.817, 2.126), .261, 'mint', .016, 5)
        m.rod((-.012, s*.483, 1.866), (-.02, s*.531, 1.893), .271, 'gold', .264, 5)
        m.ball((.061, s*.49, 2.076), (.192, .156, .088), 'lamp', (s*.5, .187, 0))
        m.part = 'ThighFar' if s > 0 else 'Thigh'
        m.rod((.043, s*.165, .866), (.065, s*.165, .641), .167, 'steel', .179, 7)
        m.part = 'BootFar' if s > 0 else 'Boot'
        m.box((.137, s*.165, .48), (.118, .217, .316), 'glass', .028, (0, .24, 0), 1.23)
        m.part = 'Body'
    m.part = 'Head'
    m.rod((-.135, 0, 2.434), (-.147, 0, 2.532), .149, 'gold', .184, 7)
    m.box((.028, 0, 2.493), (.086, .14, .192), 'mint', .015, (pi/4, 0, 0))
    m.part = 'Mantle'
    for s in (-1, 1):
        for a, b, mat in ((0., .28, 'graphite'), (.28, .82, 'white'), (.82, 1., 'glass')):
            rows = [(-.252, .02, .4, 1.72), (-.386, .036, .39, 1.14),
                    (-.535, .078, .462, .725), (-.723, .16, .566, .285)]
            verts = [(x+.19*t+d, s*(inner+w*t), z+.129*t) for x, inner, w, z in rows
                     for t, d in ((a, 0), (a, .076), (b, .076), (b, 0))]
            m.add(verts, prism(4, len(rows)), mat)


def arm(m, side):
    suffix = 'Far' if side > 0 else ''
    upper, lower = 'Sleeve'+suffix, 'Palm'+suffix
    a, b = Vector(ROOTS[upper]), Vector(ROOTS[lower])
    c = Vector((.578, side*.562, 1.724))
    m.part = upper
    m.rod(a, b, .173, 'white', .213, 9)
    m.rod(a, a.lerp(b, .445), .203, 'graphite', .262, 8)
    m.part = lower
    m.ball(b, (.194, .182, .173), 'white')
    m.rod(b, b.lerp(c, .568), .173, 'white', .211, 8)
    m.rod(b.lerp(c, .56), b.lerp(c, .74), .207, 'glass', .127, 8)
    m.rod(b.lerp(c, .71), b.lerp(c, .815), .133, 'gold', .104, 8)
    m.ball(c, (.069, .104, .126), 'horn', (0, -.32, 0))
    for j in (-1, 0, 1):
        m.rod(c+Vector((0, j*.056, .037)), c+Vector((-.042, j*.074, .201-abs(j)*.022)),
              .032, 'horn', .017, 6)


def blade(m, origin, length, width, angle=0.):
    for scale, thickness, end, color in ((1., .27, length, 'ceramic'), (.781, .387, length-.136, 'mint'),
                                         (.274, .462, length-.429, 'glass')):
        rings = [(0, .78), (-.186, 1.), (-end+.35, .72), (-end, .018)]
        verts = [(x*width*thickness*r, y*width*scale*r, z) for z, r in rings
                 for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1))]
        m.add(verts, prism(4, 4), color, origin, (angle, 0, 0))


def sword(m, spread):
    m.part = 'GreatBlade'
    blade(m, ROOT, ROOT[2]-TIP[2], .302)
    m.rod(ROOT, (-1.12, 0, 4.16), .085, 'graphite', .072, 8)
    m.rod((-1.12, 0, 4.065), (-1.12, 0, 4.251), .091, 'gold', .153, 6)
    m.rod((-1.12, 0, 4.248), (-1.12, 0, 4.419), .152, 'mint', .006, 6)
    m.rod((-1.12, -.518, 3.428), (-1.12, .518, 3.428), .116, 'gold', n=8)
    m.box(ROOT, (.267, .29, .29), 'glass', .03, (pi/4, 0, 0))
    for s in (-1, 1):
        m.part = 'GreatBlade'
        m.ball((-1.12, s*.49, 3.32), (.129, .151, .164), 'glass')
        m.box((-1.12+s*.139, 0, 3.44), (.057, .175, .175), 'mint', .01, (pi/4, 0, 0))
        m.part = 'WingFar' if s > 0 else 'Wing'
        pivot = Vector((-1.12, s*.49, 3.32))
        angle = s*radians(119) if spread else 0.
        blade(m, pivot, 2.134, .125, angle)
        end = pivot + Matrix.Rotation(angle, 3, 'X') @ Vector((0, 0, -.279))
        m.rod(pivot, end, .125, 'gold', .075, 6)


def build(spread=False):
    m = disciple()
    m.key = 'TAI_U14_Mesh'
    m.parts = {k: v for k, v in m.parts.items() if k in ('Body', 'Head', 'Thigh', 'ThighFar', 'Boot', 'BootFar')}
    m.sockets = dict(SwordRoot=ROOT, Hand_R=(.578, -.562, 1.724), Hand_L=(.578, .562, 1.724))
    dress(m)
    for s in (-1, 1):
        arm(m, s)
    sword(m, spread)
    return m


if __name__ == '__main__':
    folder = 'SwordLord'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    anchors = {'GreatBlade': dict(SwordTip=TIP, Wing_R=HINGE, Wing_L=(-1.12, .49, 3.32)),
               'Wing': dict(WingTip=(-1.12, -.49, 1.186)),
               'Palm': dict(Hand_R=model.sockets['Hand_R']), 'PalmFar': dict(Hand_L=model.sockets['Hand_L'])}
    for name, pivot in ROOTS.items():
        export_piece(model, name, [name], pivot, folder, 'TAI_U14_', anchors.get(name))
    entry.update(Pivots=ROOTS)
    (export_realm.OUT/'SwordLord.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
