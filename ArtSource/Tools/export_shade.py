"""TAI_U12. Reverse-grip paired short swords and a split mantle, in metres."""
import json
from math import pi
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple import disciple, PIVOTS
from export_parts import export_piece
from realm_geometry import prism

ROOTS = {part: PIVOTS[part] for part in ('Body', 'Head', 'Thigh', 'Boot', 'Cape')}
ROOTS.update(Sleeve=(0, -.32, 1.75), SleeveFar=(0, .32, 1.75),
             Palm=(.06, -.55, 1.44), PalmFar=(.06, .55, 1.44), Blade=(.36, -.63, 1.19))
TIP = (-1.14, -.91, 1.47)


def mantle(m):
    m.part = 'Body'
    m.rod((0, 0, 1.68), (0, 0, 1.9), .432, 'graphite', .241, 12)
    m.rod((0, 0, 1.16), (0, 0, 1.282), .291, 'signal', .265, 10)
    m.box((.294, 0, 1.208), (.066, .128, .127), 'gold', .012, (pi/4, 0, 0))
    m.box((.317, .074, .923), (.051, .114, .631), 'signal', .015, (.23, -.24, 0), .75)
    for s in (-1, 1):
        m.rod((.153, s*.197, 1.841), (.252, -s*.043, 1.38), .047, 'white', .035, 7)
        m.ball((-.032, s*.329, 1.834), (.18, .132, .066), 'lamp', (-s*.37, -.15, 0))
        m.box((.104, s*.287, .948), (.342, .081, .598), 'graphite', .021, (s*.43, -.11, 0), .68)
    m.part = 'Cape'
    # Separate centre seam and raised outer corners leave the two blades exposed.
    for s in (-1, 1):
        rows = [(-.06, .035, .337, 1.836), (-.363, .012, .583, 1.716),
                (-.557, .026, .667, 1.441), (-.741, .131, .706, 1.138)]
        for a, b in zip(rows, rows[1:]):
            for start, end, mat in [(0., .83, 'graphite'), (.83, .92, 'mint'), (.92, 1., 'glass')]:
                verts = [(x+.063*t, s*(inner+(outer-inner)*t), z+.107*t+d) for x, inner, outer, z in (a, b)
                         for t, d in [(start, -.028), (end, -.028), (end, .028), (start, .028)]]
                m.add(verts, prism(4, 2), mat)
        m.rod((-.52, s*.165, 1.535), (-.643, s*.332, 1.352), .024, 'gold', .009, 6)
    m.rod((-.169, 0, 1.831), (-.365, 0, 1.753), .187, 'glass', .116, 8)


def arm(m, s):
    far = 'Far' if s > 0 else ''
    sleeve, palm = 'Sleeve'+far, 'Palm'+far
    a, b = Vector(ROOTS[sleeve]), Vector(ROOTS[palm])
    c = Vector((.36, s*.63, 1.19))
    m.part = sleeve
    m.rod(a, b, .169, 'white', .136, 8)
    m.rod(a, a.lerp(b, .66), .196, 'graphite', .221, 9)
    m.rod(a.lerp(b, .57), a.lerp(b, .68), .218, 'glass', .229, 9)
    m.part = palm
    m.ball(b, (.133, .133, .132), 'white')
    m.rod(b, b.lerp(c, .86), .148, 'glass', .079, 9)
    m.rod(b.lerp(c, .14), b.lerp(c, .28), .152, 'mint', .145, 9)
    m.rod(b.lerp(c, .68), b.lerp(c, .792), .113, 'gold', .101, 9)
    m.ball(c, (.105, .089, .111), 'horn')
    m.part = 'Blade'+far
    tip = Vector((TIP[0], s*abs(TIP[1]), TIP[2]))
    axis = (tip-c).normalized()
    width = axis.cross(Vector((0, .83, s*.53))).normalized()
    normal = axis.cross(width)
    length = (tip-c).length

    def at(d, w=0., n=0.):
        return c+axis*d+width*w+normal*n

    m.rod(at(-.205), at(.192), .047, 'earth', n=8)
    m.rod(at(-.236), at(-.169), .067, 'gold', .053, 7)
    m.rod(at(-.199), at(-.288)+Vector((0, 0, -.21)), .023, 'signal', .047, 6)
    m.rod(at(.145, -.171), at(.145, .171), .039, 'gold', n=8)
    m.rod(at(.166), at(.26), .084, 'glass', .066, 8)
    for mat, fraction, depth, end in [('mint', 1., .032, length), ('ceramic', .49, .047, length-.142)]:
        rings = [(.213, .061), (.366, .114), (end-.295, .079), (end, .003)]
        verts = [at(d, w*r*fraction, n*depth*r/.114) for d, r in rings
                 for w, n in [(1., 0.), (0., 1.), (-1., 0.), (0., -1.)]]
        m.add(verts, prism(4, len(rings)), mat)


def build():
    m = disciple()
    m.key = 'TAI_U12_Mesh'
    m.parts = {k: v for k, v in m.parts.items() if k in ('Body', 'Head', 'Thigh', 'ThighFar', 'Boot', 'BootFar')}
    m.sockets = dict(Hand_R=ROOTS['Blade'], Hand_L=(.36, .63, 1.19))
    mantle(m)
    for side in (-1, 1):
        arm(m, side)
    return m


if __name__ == '__main__':
    folder = 'Shade'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    anchors = {'Palm': {'Hand_R': model.sockets['Hand_R']}, 'PalmFar': {'Hand_L': model.sockets['Hand_L']},
               'Blade': {'SwordTip': TIP}}
    for name, pivot in ROOTS.items():
        export_piece(model, name, [name], pivot, folder, 'TAI_U12_', anchors.get(name))
    entry.update(Pivots=ROOTS)
    (export_realm.OUT/'Shade.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
