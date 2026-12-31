"""TAI_U09. Listening pose, with independently movable cork, flask and medicine bag."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple import disciple, PIVOTS
from export_parts import export_piece
from realm_geometry import prism

ROOTS = {name: PIVOTS[name] for name in ('Body', 'Head', 'Thigh', 'Boot')}
ROOTS.update(Sleeve=(0, -.32, 1.75), Palm=(.08, -.62, 1.47),
             SleeveFar=(0, .32, 1.75), PalmFar=(.12, .57, 1.39),
             Bag=(.28, .36, 1.17), Gourd=(.38, -.76, 1.9),
             Stopper=(.38, -.76, 2.42), Pill=(.38, -.76, 2.31))


def costume(m):
    m.part = 'Body'
    m.rod((0, 0, 1.17), (0, 0, 1.285), .29, 'signal', .266, 12)
    m.rod((0, 0, 1.71), (0, 0, 1.865), .394, 'white', .188, 12)
    for s in (-1, 1):
        m.box((.28, s*.142, .865), (.061, .233, .7), 'white', .015, (s*.29, -.24, 0), .82)
        m.box((-.26, s*.194, .819), (.088, .3, .87), 'glass', .018, (s*.38, .28, 0), .78)
        m.rod((.147, s*.218, 1.836), (.278, -s*.09, 1.31), .062, 'mint', .039, 7)
        m.ball((-.063, s*.305, 1.826), (.21, .132, .075), 'lamp', (-s*.42, -.21, 0))
    m.rod((.24, -.17, 1.255), (.29, .3, 1.16), .041, 'earth', n=7)
    m.part = 'Bag'
    m.box((.299, .379, 1.008), (.271, .439, .391), 'hide', .044, taper=.91)
    m.box((.403, .379, 1.094), (.114, .458, .209), 'bark', .029)
    m.box((.465, .379, 1.045), (.042, .103, .144), 'gold', .013)
    m.box((.493, .379, 1.045), (.02, .046, .081), 'earth', .006)


def arms(m):
    for far, hand in [(False, (.34, -.649, 1.9)), (True, (.44, .372, 1.235))]:
        sleeve, palm = ('SleeveFar', 'PalmFar') if far else ('Sleeve', 'Palm')
        a, b, c = map(Vector, (ROOTS[sleeve], ROOTS[palm], hand))
        m.part = sleeve
        m.rod(a, b, .181, 'white', .166, 9)
        m.rod(a.lerp(b, .46), b.lerp(a, .03), .201, 'glass', .248, 9)
        m.rod(a.lerp(b, .82), b, .247, 'mint', .249, 9)
        m.part = palm
        m.ball(b, (.148, .147, .139), 'white')
        m.rod(b, b.lerp(c, .88), .135, 'graphite', .081, 8)
        m.rod(b.lerp(c, .58), b.lerp(c, .76), .127, 'mint', .118, 8)
        m.ball(c, (.125, .105, .068), 'horn')
        for side in (-1, 1):
            m.rod(c + Vector((.05, .042*side, 0)), c + Vector((.145, .045*side, .027)),
                  .043, 'horn', .03, 6)


def flask(m):
    m.part = 'Gourd'
    # Lathe the silhouette as one continuous contour, with a dark opening.
    rings = [(-.632, .071), (-.586, .217), (-.473, .303), (-.319, .344),
             (-.169, .301), (-.098, .195), (-.043, .121), (.022, .108),
             (.095, .196), (.217, .258), (.315, .236), (.411, .157),
             (.443, .086), (.502, .086), (.52, .103)]
    verts = [(r*cos(tau*i/14), r*sin(tau*i/14), z) for z, r in rings for i in range(14)]
    m.add(verts, prism(14, len(rings)), 'gold', ROOTS['Gourd'])
    x, y, z = ROOTS['Gourd']
    for offset in (-.027, .012):
        m.rod((x, y, z+offset), (x, y, z+offset+.041), .136, 'signal', n=12)
    m.rod((x, y, 2.365), (x, y, 2.42), .105, 'wood', .111, 12)
    m.rod((x, y, 2.42), (x, y, 2.424), .076, 'earth', n=12)
    m.part = 'Stopper'
    m.rod(ROOTS['Stopper'], (x, y, 2.528), .079, 'bark', .098, 10)
    m.rod((x, y, 2.491), (x, y, 2.521), .102, 'signal', n=10)
    m.part = 'Pill'
    m.ball(ROOTS['Pill'], (.092, .092, .092), 'amber')


def build():
    m = disciple()
    m.key = 'TAI_U09_Mesh'
    m.parts = {k: v for k, v in m.parts.items() if k in ('Body', 'Head', 'Thigh', 'ThighFar', 'Boot', 'BootFar')}
    m.sockets = dict(Flask=ROOTS['Stopper'])
    costume(m)
    arms(m)
    flask(m)
    return m


if __name__ == '__main__':
    folder = 'Herbalist'
    export_realm.OUT = export_realm.OUT/folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', build)
    export_realm.reset()
    model = build()
    for name, pivot in ROOTS.items():
        export_piece(model, name, [name], pivot, folder, 'TAI_U09_', model.sockets if name == 'Gourd' else {})
    entry.update(Pivots=ROOTS)
    (export_realm.OUT/'Herbalist.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
