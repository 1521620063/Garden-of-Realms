"""TAI_U03–05. Shared disciple proportions, individually articulated arms and weapons."""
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

FOLDERS = {3: 'OuterDisciple', 4: 'GreatSword', 5: 'ThunderDisciple'}
# Shoulder, elbow, grip in Blender metres, right side first.
ARMS = {
    3: [((0, -.32, 1.75), (.16, -.54, 1.39), (.52, -.55, 1.25)),
        ((0, .32, 1.75), (-.11, .55, 1.37), (.23, .44, 1.27))],
    4: [((0, -.36, 1.75), (.19, -.49, 1.44), (.48, -.12, 1.62)),
        ((0, .36, 1.75), (.12, .48, 1.34), (.38, .08, 1.37))],
    5: [((0, s*.32, 1.75), (.18, s*.64, 1.63), (.45, s*.73, 2.01)) for s in (-1, 1)]
}


def costume(m, role):
    heavy = role == 4
    m.part = 'Body'
    m.rod((0, 0, 1.73), (0, 0, 1.91), .4, 'glass', .215, 12)
    for s in (-1, 1):
        # Short divided skirts, long flared tails only for the caster.
        m.box((-.31 if role != 5 else -.47, s*.23, .88), (.11, .34, .8 if role != 5 else 1.1),
              'glass', .028, (s*.28, .45 if role != 5 else .81, 0), .64)
        m.box((.27, s*.124, .89), (.07, .21, .62), 'white', .016, (s*.21, -.24, 0), .78)
        m.rod((.14, s*.205, 1.84), (.29, -s*.09, 1.36), .053, 'white', .028, 6)
        m.rod((.012, s*.22, 1.83), (.01, s*.312, 1.998), .061, 'mint', .022, 6)
        m.ball((-.08, s*.295, 1.865), (.203, .124, .066), 'lamp', (s*-.39, -.28, 0))
        if heavy:
            m.box((.13, s*.32, 1.03), (.31, .105, .56), 'graphite', .023, (s*.44, -.14, 0))
            m.box((.13, s*.43, .823), (.33, .136, .06), 'gold', .012, (s*.44, -.14, 0))
    m.box((.346, 0, .887), (.055, .167, .626), 'glass', .012, (0, -.255, 0))
    m.rod((.3, 0, 1.226), (.359, 0, 1.226), .089, 'gold', .067, 8)
    m.rod((.36, 0, 1.226), (.38, 0, 1.226), .055, 'mint', n=8)
    if heavy:
        m.part = 'Head'
        m.rod((-.13, 0, 2.419), (-.155, 0, 2.526), .163, 'gold', .185, 6)
        m.box((-.002, 0, 2.49), (.078, .139, .188), 'glass', .016, (pi/4, 0, 0))


def arms(m, role, pivots):
    for index, (shoulder, elbow, grip) in enumerate(ARMS[role]):
        s = 1 if index else -1
        suffix = 'Far' if index else ''
        m.part = 'Sleeve'+suffix
        pivots[m.part] = shoulder
        m.rod(shoulder, elbow, .174, 'white', .131)
        a, b, c = map(Vector, (shoulder, elbow, grip))
        if role == 4:
            m.ball(a, (.294, .295, .227), 'glass')
            m.rod(a, a.lerp(b, .49), .266, 'graphite', .324, 8)
            m.rod(a.lerp(b, .47), a.lerp(b, .57), .327, 'gold', .314, 8)
            m.rod(a.lerp(b, .57), a.lerp(b, .78), .31, 'steel', .256, 8)
        else:
            m.rod(a, a.lerp(b, .45), .19, 'glass', .219, 8)
            m.rod(a.lerp(b, .45), a.lerp(b, .54), .22, 'mint', .209, 8)
        m.part = 'Palm'+suffix
        pivots[m.part] = elbow
        m.ball(b, (.14, .14, .144), 'white')
        m.rod(b.lerp(c, .12), b.lerp(c, .87), .132, 'graphite', .084)
        m.rod(b.lerp(c, .62), b.lerp(c, .79), .116, 'mint', .108)
        m.ball(c, (.109, .09, .1), 'horn')
        if role == 5:
            m.rod(b.lerp(c, .24), (-.09, s*1.03, 1.06), .194, 'white', .079, 6)
            m.rod(b, (-.09, s*1.03, 1.06), .155, 'glass', .026, 6)
            for side in (-1, 1):
                m.rod(c + Vector((0, side*.032, 0)), c + Vector((.043, side*.043, .188)),
                      .029, 'horn', .017, 6)


def sword(m, heavy, pivots):
    m.part = 'Blade'
    grip = ARMS[4 if heavy else 3][0][2]
    tip = (1.14, -1.44, 3.27) if heavy else (2.28, -.55, .92)
    m.sockets = dict(SwordTip=tip)
    pivots['Blade'] = grip
    axis = Vector(tip)-Vector(grip)
    length = axis.length
    axis.normalize()
    # Expose the broad face to the elevated strategy camera.
    wide = axis.cross(Vector((1, -.1, .36) if heavy else (0, 1, 0))).normalized()
    thick = axis.cross(wide)

    def point(d, w=0, t=0):
        return Vector(grip) + d*axis + w*wide + t*thick

    butt = -.54 if heavy else -.25
    m.rod(point(butt), point(.22), .057, 'bark', n=8)
    m.rod(point(butt-.043), point(butt+.041), .086, 'gold', .064, 8)
    guard = .365 if heavy else .207
    for side in (-1, 1):
        m.rod(point(.155), point(.24, side*guard), .086, 'gold', .038, 6)
    m.rod(point(.14), point(.266), .104, 'glass', .115, 8)
    width, depth = (.286, .071) if heavy else (.078, .026)
    # Diamond section with a sharpened tip and inset dark fuller.
    for scale, start, end, mat in [(1., .217, length, 'ceramic'), (.68, .22, length-.18, 'glass')]:
        rings = [(start, .73), (.412, 1.), (end-.29, .81), (end, .016)]
        vertices = [point(d, x*width*scale*f, y*depth*f*(1.55 if scale < 1. else 1.))
                    for d, f in rings for x, y in [(1, 0), (0, 1), (-1, 0), (0, -1)]]
        m.add(vertices, prism(4, len(rings)), mat)
    if heavy:
        for s in (-1, 1):
            m.rod(point(.28, 0, s*.096), point(length-.29, 0, s*.089), .017, 'gold', .006, 5)
    else:
        m.part = 'Sheath'
        pivots['Sheath'] = (.23, .44, 1.27)
        for a, b, radius, mat in [(0., .09, .103, 'gold'), (.09, 1.61, .09, 'glass'),
                                   (1.61, 1.68, .095, 'mint')]:
            m.rod((.23-a, .44, 1.27-a*.32), (.23-b, .44, 1.27-b*.32), radius, mat, n=8)


def seals(m, pivots):
    m.sockets = dict(Focus=(.49, -.87, 2.92), FocusFar=(.49, .87, 2.92))
    pivots['Seal'] = (.49, -.87, 2.46)
    for s in (-1, 1):
        m.part = 'Seal' if s == -1 else 'SealFar'
        y = s*.87
        m.box((.49, y, 2.46), (.118, .443, .92), 'glass', .029)
        for face in (-1, 1):
            m.box((.49+face*.059, y, 2.46), (.035, .317, .789), 'mint', .012)
            m.box((.49+face*.078, y, 2.46), (.02, .26, .678), 'graphite', .008)
            x = .49+face*.1
            bolt = [(x, y-s*.079, 2.747), (x, y+s*.081, 2.445),
                    (x, y-s*.081, 2.489), (x, y+s*.079, 2.17)]
            for a, b in zip(bolt, bolt[1:]):
                m.rod(a, b, .036, 'amber', n=6)
        for z in (2.102, 2.818):
            m.box((.49, y, z), (.163, .467, .044), 'gold', .009)


def build(role):
    m = disciple()
    m.key = f'TAI_U0{role}_Mesh'
    m.parts = {k: v for k, v in m.parts.items() if k in ('Body', 'Head', 'Thigh', 'ThighFar', 'Boot', 'BootFar')}
    pivots = {k: PIVOTS[k] for k in ('Body', 'Head', 'Thigh', 'Boot')}
    costume(m, role)
    arms(m, role, pivots)
    if role == 5:
        seals(m, pivots)
    else:
        sword(m, role == 4, pivots)
    return m, pivots


if __name__ == '__main__':
    base = export_realm.OUT
    for role, folder in FOLDERS.items():
        export_realm.OUT = base/folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Taixu', lambda: build(role)[0])
        export_realm.reset()
        model, pivots = build(role)
        for name, pivot in pivots.items():
            sockets = {k: v for k, v in model.sockets.items() if not k.endswith('Far')} if name in ('Blade', 'Seal') else {}
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'), sockets)
        entry.update(Pivots=pivots)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
