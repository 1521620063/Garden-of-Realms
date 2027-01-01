"""Eternal Night, silent assassin and necromancer. Metres, +X forward, +Z up."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_night_infantry import SIDES, plate
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightVeil'
ROSE = (.54, -.84, 2.83)


def pivots(assassin):
    bind = dict(Body=(0, 0, 1.08), Head=(.02, 0, 1.78))
    for s, side in SIDES:
        bind['Thigh'+side] = (0, .17*s, 1.08)
        bind['Boot'+side] = (.06, .17*s, .57)
        bind['Arm'+side] = (0, .33*s, 1.64)
        bind['Bracer'+side] = (.05, .58*s, 1.28)
        bind['Cloak'+side] = (-.22, .18*s, 1.65)
        if assassin:
            bind['Blade'+side] = (.5, .78*s, 1.38)
    if not assassin:
        bind.update(Staff=(.54, -.84, 1.42), Window=ROSE, Petal=ROSE)
    return bind


def coat(m, assassin):
    m.part = 'Body'
    ball, rod, box = m.ball, m.rod, m.box
    base = .841 if assassin else .498
    plate(m, [(base, -.082, .262, .445), (base+.048, -.066, .258, .431),
              (1.052, 0, .215, .283), (1.26, 0, .187, .246), (1.59, .031, .245, .36),
              (1.712, .024, .226, .319), (1.758, .019, .165, .201)],
          ['stone' if not assassin else 'dusk', 'basalt', 'graphite', 'basalt', 'dusk', 'basalt'])
    rod((0, 0, 1.64), (.02, 0, 1.886), .146, 'graphite', .122, 8)
    rod((0, 0, 1.067), (0, 0, 1.154), .303, 'ironrust', .271, 9)
    box((.285, 0, 1.116), (.094, .173, .173), 'stone', .021, (.785, 0, 0))
    box((.331, 0, 1.116), (.042, .085, .085), 'graphite', .012, (.785, 0, 0))
    # Paired clasps bear the seat bands. They stay with the chest as both sleeves rise.
    for s, side in SIDES:
        ball((-.019, .351*s, 1.648), (.261, .241, .181), 'basalt')
        box((-.04, .401*s, 1.762), (.491, .292, .126), 'lamp', .045, (-s*.247, -.124, 0), .83)
        rod((.197, .329*s, 1.692), (-.367, .548*s, 1.857), .069, 'stone', .023, 7)
        if not assassin:
            rod((.117, .334*s, 1.704), (-.412, .44*s, 2.011), .084, 'stone', .014, 6)
            rod((.171, .082*s, .54), (.222, .061*s, 1.114), .031, 'horn', .044, 6)
            if s > 0:
                box((.204, 0, .776), (.043, .121, .47), 'dusk', .013, (0, .113, 0), .79)
        for j in range(2 if assassin else 3):
            z = 1.252+j*.121
            rod((.239, .018*s, z), (.234, s*(.241+.021*j), z+.186), .033,
                'dusk' if assassin and j == 1 else 'stone', .049, 6)
        box((-.254, .148*s, 1.457), (.092, .208, .454), 'lamp', .031, (-s*.18, -.1, 0))
    ball((.281, 0, 1.581), (.067, .105, .123), 'ironrust', detail=1)
    ball((.321, 0, 1.581), (.052, .069, .098), 'coldwick', detail=1)


def cloak(m, s, side, assassin):
    """Pleated halves sweep from independent collar pins to a staggered hem."""
    m.part = 'Cloak'+side
    # (aft distance, half-width, height, scallop drop)
    layers = ((.216, .343, 1.699, 0), (.342, .394, 1.324, 0),
              (.513, .477, .867, 0), (.867 if assassin else .66, .585, .556 if assassin else .228, .139),
              (.931 if assassin else .694, .622, .486 if assassin else .166, .141))
    for j in range(3):
        t = (j+.47)/3
        rows = []
        for x, w, z, dip in reversed(layers):
            cx = -x + .147*t*t
            cy = s*w*t
            cz = z - dip*(.95 if j == 1 else .1)
            rows.extend((cx+a*.079, cy+b*w*.209, cz) for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1)))
        m.add(rows, prism(4, len(layers)), 'dusk' if j == 1 else 'basalt')
        m.parts[m.part][2][-16:-12] = ['ironrust' if assassin else 'stone']*4
    for idx, (u, v) in enumerate(zip(layers, layers[1:])):
        m.rod((-u[0]+.113, s*u[1]*.98, u[2]), (-v[0]+.113, s*v[1]*.98, v[2]),
              .038 if not idx else .027, 'stone', .028, 6)
    m.rod((-.276, .163*s, 1.723), (-.429, .201*s, 1.218), .042, 'ironrust', .023, 6)
    m.rod((-.427, .199*s, 1.224), (-.521, .219*s, .982), .052, 'horn', .014, 5)


def face(m, assassin):
    m.part = 'Head'
    rod, ball = m.rod, m.ball
    if assassin:
        # A drawn-up cowl hooks well behind the skull so its point survives the RTS view.
        plate(m, [(1.761, .069, .239, .249), (1.947, .083, .291, .288),
                  (2.163, .086, .333, .318), (2.242, .064, .317, .296),
                  (2.433, -.09, .221, .202), (2.668, -.455, .101, .111),
                  (2.789, -.779, .025, .017)],
              ['basalt', 'dusk', 'basalt', 'basalt', 'dusk', 'basalt'])
        ball((.311, 0, 2.024), (.124, .229, .186), 'graphite')
        for s, _ in SIDES:
            rod((.333, .188*s, 1.864), (.357, .22*s, 2.132), .045, 'basalt', .071, 6)
            rod((.357, .22*s, 2.132), (.435, 0, 2.227), .036, 'stone', .025, 6)
            rod((.394, .163*s, 2.059), (.434, .049*s, 2.011), .033, 'coldwick', .019, 6)
            rod((.389, .158*s, 1.976), (.451, 0, 1.854), .047, 'stone', .019, 6)
            rod((.299, .217*s, 2.225), (-.066, .142*s, 2.492), .043, 'ironrust', .035, 6)
            rod((-.066, .142*s, 2.492), (-.728, .023*s, 2.775), .036, 'stone', .008, 6)
        rod((.44, 0, 1.87), (.476, 0, 2.009), .014, 'dusk', .063, 6)
    else:
        # Uncovered bone mask, dark sockets and a broken three-pronged mitre.
        plate(m, [(1.791, -.021, .191, .219), (2.092, -.051, .241, .272),
                  (2.23, -.046, .235, .241), (2.307, -.093, .163, .199)],
              ['graphite', 'basalt', 'dusk'])
        ball((.164, 0, 2.036), (.192, .241, .239), 'stone')
        m.box((.26, 0, 1.873), (.099, .226, .143), 'stone', .018, taper=1.13)
        for i in (-1, 0, 1):
            m.box((.31, i*.057, 1.858), (.023, .018, .077), 'graphite', .004)
        for s, _ in SIDES:
            ball((.319, .102*s, 2.041), (.049, .098, .081), 'graphite', (s*.181, 0, 0))
            ball((.356, .104*s, 2.045), (.032, .057, .029), 'coldwick', (s*.181, 0, 0), 1)
            rod((.267, .188*s, 1.963), (.034, .239*s, 2.151), .047, 'horn', .059, 6)
            rod((.144, .202*s, 2.164), (-.251, .381*s, 2.513), .114, 'basalt', .02, 7)
            rod((.222, .242*s, 2.162), (-.223, .391*s, 2.516), .046, 'stone', .009, 6)
            rod((.052, .222*s, 2.124), (-.326, .298*s, 1.798), .051, 'dusk', .079, 6)
            rod((-.326, .298*s, 1.798), (-.584, .294*s, 1.495), .076, 'ironrust', .015, 6)
            rod((.281, 0, 2.136), (.111, s*.241, 2.242), .049, 'ironrust', .039, 6)
        rod((.147, 0, 2.196), (-.136, 0, 2.61), .153, 'basalt', .026, 6)
        rod((.257, 0, 2.199), (-.113, 0, 2.602), .065, 'stone', .019, 6)
        m.box((.274, 0, 2.224), (.052, .106, .106), 'coldwick', .017, (.785, 0, 0))


def limbs(m, s, side, assassin):
    rod, ball, box = m.rod, m.ball, m.box
    hip, knee = m.sockets['Thigh'+side], m.sockets['Boot'+side]
    m.part = 'Thigh'+side
    rod(hip, knee, .131, 'basalt', .098, 8)
    rod((.114, s*.17, .92), (.137, s*.17, .593), .048, 'dusk', .031, 6)
    m.part = 'Boot'+side
    ball(knee, (.139, .138, .142), 'dusk', detail=1)
    rod((-.027, s*.17, .138), knee, .09, 'graphite', .126, 8)
    rod((.052, s*.17, .22), (.153, s*.17, .579), .038, 'stone', .067, 6)
    rod((-.023, s*.17, .142), (-.01, s*.17, .212), .131, 'ironrust', .12, 8)
    box((.064, .17*s, .083), (.421, .247, .166), 'basalt', .041, taper=.79)
    box((.209, .17*s, .083), (.218, .235, .129), 'dusk', .031, taper=.73)
    m.part = 'Arm'+side
    arm, elbow = m.sockets[m.part], m.sockets['Bracer'+side]
    hand = m.sockets['Hand_'+side]
    rod(arm, elbow, .131, 'basalt', .088 if assassin else .168, 8)
    ball(elbow, (.137, .141, .138), 'graphite', detail=1)
    m.part = 'Bracer'+side
    cuff = Vector(elbow).lerp(Vector(hand), .741)
    hem = Vector(elbow).lerp(Vector(hand), .571)
    rod(elbow, hand, .114 if assassin else .176, 'dusk', .067, 8)
    rod(hem, cuff, .121 if assassin else .154, 'ironrust', .127, 7)
    rod(cuff, hand, .113, 'graphite', .079, 8)
    ball(hand, (.114, .108, .104), 'stone', detail=1)
    x, y, z = hand
    if assassin or side == 'R':
        for j in (-1, 0, 1):
            rod((x+.071, y-.069, z+.053*j), (x+.072, y+.061, z+.053*j), .029, 'stone', .024, 5)
    else:
        for j in (-1, 0, 1):
            rod((x+.042, y+j*.064, z), (x+.171, y+j*.079, z+.096), .032, 'stone', .023, 5)
            rod((x+.171, y+j*.079, z+.096), (x+.197, y+j*.067, z+.212), .025, 'stone', .011, 5)


def dirk(m, side, s):
    m.part = 'Blade'+side
    hand = Vector(m.sockets[m.part])
    tip = Vector(m.sockets['BladeTip'+side])
    chord = (tip-hand).normalized()
    lateral = Vector((0, s, 0))
    up = lateral.cross(chord).normalized()*s
    normal = chord.cross(up).normalized()

    def point(t, height=0., offset=0.):
        return hand.lerp(tip, t) + up*height + normal*offset

    m.rod(point(-.152), point(.201), .059, 'graphite', .056, 7)
    m.rod(point(-.135), point(-.213), .096, 'ironrust', .025, 7)
    m.rod(point(.151, -.157), point(.151, .136), .052, 'ironrust', .068, 7)
    m.rod(point(.151, .136), point(.252, .24), .068, 'stone', .015, 6)
    # Faceted upper spine and a single pale cutting edge. The tips curve toward the ground.
    rows = ((.151, 0., .061), (.314, .062, .133), (.717, .143, .107), (.902, .081, .063), (1., 0., .006))
    verts = [point(t, h+b*w, a*w*.548) for t, h, w in rows for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0))]
    m.add(verts, prism(4, len(rows)), 'stone')
    m.parts[m.part][2][-16:] = ['dusk', 'stone', 'stone', 'dusk']*4
    for f in (-1, 1):
        m.rod(point(.301, .068, f*.068), point(.672, .136, f*.055), .021, 'coldwick', .012, 5)


def crozier(m):
    rod = m.rod
    m.part = 'Staff'
    x, y, z = ROSE
    rod((x, y, .151), (x, y, z-.469), .048, 'graphite', .063, 9)
    rod((x, y, .099), (x, y, .313), .022, 'horn', .087, 7)
    for h in (.278, 1.212, 1.575, 1.947, 2.135):
        rod((x, y, h), (x, y, h+.058), .08, 'ironrust', .092, 8)
    rod((x, y, 1.866), (x, y, 2.166), .065, 'stone', .142, 7)
    for s in (-1, 1):
        rod((x, y, 2.036), (x, y+.294*s, 2.239), .052, 'basalt', .053, 7)
        rod((x, y+.294*s, 2.239), (x, y+.414*s, 2.33), .059, 'stone', .014, 7)
    # A rear axle joins the floating tracery to the crook without covering its open cells.
    rod((x, y, 2.186), (x-.138, y, 2.399), .092, 'ironrust', .067, 7)
    rod((x-.138, y, 2.399), (x-.138, y, z), .058, 'basalt', .04, 7)
    rod((x-.138, y, z), ROSE, .079, 'ironrust', .098, 7)
    m.part = 'Window'
    rod((x-.042, y, z), (x+.066, y, z), .136, 'graphite', .119, 8)
    m.ball((x+.074, y, z), (.066, .092, .092), 'coldwick', detail=1)

    def polar(a, r, depth=0.):
        return x+depth, y+sin(a)*r, z+cos(a)*r

    # Opposing lancets lock into a seven-lobed rose. One cell separates on a fatal hit.
    arc = tau/7
    for j in range(7):
        m.part = 'Petal' if j == 1 else 'Window'
        axis = j*arc
        start = polar(axis, .096)
        end = polar(axis, .476)
        for s in (-1, 1):
            a = axis + arc*.5*s
            corner = polar(axis+.301*s, .291)
            rod(start, corner, .037, 'stone', .034, 6)
            rod(corner, end, .034, 'stone', .022, 6)
            rod(polar(a, .478), polar(axis, .496), .051, 'basalt', .055, 6)
            rod(polar(a, .478, .043), polar(axis, .496, .047), .022, 'ironrust', .026, 5)
        rod(polar(axis, .455), polar(axis, .584), .064, 'horn', .006, 6)
        rod(polar(axis, .12, .012), polar(axis, .278, .012), .054, 'coldwick', .011, 5)


def character(kind):
    assassin = kind == 12
    m = Model(f'NGT_U{kind}_Mesh')
    m.sockets = pivots(assassin)
    if assassin:
        for s, side in SIDES:
            m.sockets['Hand_'+side] = m.sockets['Blade'+side]
            m.sockets['BladeTip'+side] = (-.63, 1.19*s, 1.86)
    else:
        m.sockets.update(Hand_L=(.55, .61, 1.51), Hand_R=m.sockets['Staff'], StaffTip=ROSE)
    m.colliders = [((0, 0, 1.113), (.861, .932, 2.226))]
    coat(m, assassin)
    face(m, assassin)
    for s, side in SIDES:
        cloak(m, s, side, assassin)
        limbs(m, s, side, assassin)
        if assassin:
            dirk(m, side, s)
    if not assassin:
        crozier(m)
    assert set(m.parts) == set(pivots(assassin))
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    for kind in (12, 13):
        unit = f'NGT_U{kind}'
        entry = export_realm.export('Civilizations/EternalNight', lambda: character(kind))
        model = character(kind)
        bind = pivots(kind == 12)
        local = dict(Body=model.sockets, BracerL=('Hand_L',), BracerR=('Hand_R',),
                     ArmL=('BracerL',), ArmR=('BracerR',), ThighL=('BootL',), ThighR=('BootR',))
        if kind == 12:
            for _, side in SIDES:
                local['Blade'+side] = ('Hand_'+side, 'BladeTip'+side)
        else:
            local.update(Staff=('Hand_R', 'StaffTip', 'Window', 'Petal'),
                         Window=('StaffTip',), Petal=('StaffTip',))
        for name, pivot in bind.items():
            export_realm.reset()
            sockets = {key: model.sockets[key] for key in local.get(name, ())}
            export_piece(model, name, [name], pivot, FOLDER, unit+'_', sockets)
        entry.update(Pivots=bind, Palette=NIGHT)
        (export_realm.OUT/(unit+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
