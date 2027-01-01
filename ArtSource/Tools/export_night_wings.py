"""Eternal Night's stone interceptor and dusk wyvern. Metres, forward +X, up +Z."""
import json
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightWings'
SIDES = ((1, 'L'), (-1, 'R'))


def pivots(stone):
    if stone:
        joints = dict(Body=(0, 0, 1.1), Head=(.62, 0, 1.45), Tail=(-.82, 0, .98),
                      TailTip=(-1.68, 0, .86))
    else:
        joints = dict(Body=(0, 0, 1.42), Head=(1.01, 0, 1.52), Tail=(-1.21, 0, 1.34),
                      TailTip=(-2.87, 0, .71), Throat=(1.94, 0, 1.24), Jaw=(2.29, 0, 1.44))
    for s, side in SIDES:
        if stone:
            joints['Wing'+side] = (.1, s*.52, 1.48)
            joints['Finger'+side] = (.78, s*1.74, 1.98)
            joints['Arm'+side] = (.39, s*.49, 1.23)
            joints['Claw'+side] = (.89, s*.72, .61)
        else:
            joints['Wing'+side] = (.34, s*.56, 1.71)
            joints['Finger'+side] = (.83, s*2.58, 2.14)
    return joints


def shell(m, rings, base, rim='dusk'):
    """Sweep a keeled section from stern to nose, with a separate dorsal material."""
    shape = ((1, 0), (.73, .76), (0, 1), (-.73, .76), (-1, 0), (-.6, -.74), (0, -1), (.6, -.74))
    points = [(x, w*u, z+h*v) for x, z, w, h in rings for u, v in shape]
    m.add(points, prism(len(shape), len(rings)), base)
    colors = m.parts[m.part][2]
    for i in range(1, len(rings)):
        colors[-8*i+1:-8*i+3] = [rim, rim]


def membrane(m, root, edge, thickness, stone):
    """A closed fan with a cambered upper surface and a recessed lower surface."""
    a = Vector(root)
    rim = [Vector(p) for p in edge]
    if (rim[0]-a).cross(rim[-1]-a).z < 0:
        rim.reverse()
    count = len(rim)
    mid = [a.lerp(p, .59) + Vector((0, 0, thickness*(1.06 if i % 2 else .4)))
           for i, p in enumerate(rim)]
    top = [a] + mid + rim
    base = len(top)
    points = top + [v-Vector((0, 0, thickness)) for v in top]
    surface = []
    for i in range(1, count):
        assert (rim[i-1]-a).cross(rim[i]-a).z > 0
        surface += [(0, i, i+1), (i, count+i, count+i+1), (i, count+i+1, i+1)]
    faces = surface + [tuple(idx+base for idx in reversed(f)) for f in surface]
    border = [0, 1, *range(count+1, base), count]
    for i, b in enumerate(border):
        c = border[(i+1) % len(border)]
        faces.append((b, b+base, c+base, c))
    m.add(points, faces, 'basalt')
    colors = m.parts[m.part][2]
    for i in range(count-1):
        start = len(colors)-len(faces)+3*i
        if stone:
            colors[start:start+3] = ['basalt', 'dusk', 'graphite' if i % 2 else 'basalt']
        else:
            colors[start:start+3] = ['graphite', 'basalt', 'dusk' if i % 2 else 'basalt']


def wing(m, s, side, stone):
    rod, ball = m.rod, m.ball
    root = m.sockets['Wing'+side]
    hub = m.sockets['Finger'+side]
    tip = (-.64, s*3.45, 1.5) if stone else (-1.21, s*5.26, 1.71)
    m.sockets['WingTip'+side] = tip
    m.part = 'Wing'+side
    if stone:
        elbow = (.14, s*1.23, 1.77)
        sail = [root, (-.83, s*.57, 1.3), (-.64, s*.97, 1.44), (-1.1, s*1.47, 1.37)]
        edge = [(-1.19, s*1.44, 1.47), (-.78, s*1.65, 1.58), (-1.27, s*2.1, 1.39),
                (-.85, s*2.29, 1.57), (-1.45, s*2.73, 1.32), (-.65, s*2.78, 1.67), tip]
        spur = (1.24, s*1.76, 2.45)
        thickness = .128
    else:
        elbow = (-.08, s*1.62, 1.88)
        sail = [root, (-1.16, s*.59, 1.46), (-1.12, s*1.07, 1.54), (-1.91, s*1.63, 1.27)]
        fingers = [(-2.04, s*1.64, 1.31), (-2.57, s*2.79, 1.21), (-2.4, s*4.03, 1.35), tip]
        edge = [fingers[0]]
        for a, b in zip(fingers, fingers[1:]):
            # Each scallop draws in towards the wrist, leaving the supporting digit exposed.
            for t in (.25, .5, .75):
                point = Vector(a).lerp(Vector(b), t).lerp(Vector(hub), .45*t*(1-t))
                edge.append(tuple(point))
            edge.append(b)
        spur = (1.54, s*2.99, 2.68)
        thickness = .067
    membrane(m, hub, sail, thickness, stone)
    rod(root, elbow, .231, 'basalt', .162, 8)
    rod(elbow, hub, .173, 'dusk', .13, 8)
    rod(elbow, sail[1], .114, 'stone', .047, 6)
    rod(hub, sail[-1], .094, 'stone', .021, 6)
    ball(elbow, (.208, .214, .211), 'ironrust', detail=1)
    rod((root[0]+.014, root[1], root[2]+.11), (elbow[0], elbow[1], elbow[2]+.085),
        .158, 'lamp', .13, 7)
    rod((elbow[0], elbow[1], elbow[2]+.134), (hub[0], hub[1], hub[2]+.102),
        .097, 'stone', .056, 7)
    # The upper wing and hand overlap at a ball joint. The two sails part along the last rib.
    m.part = 'Finger'+side
    membrane(m, hub, edge, thickness, stone)
    ball(hub, (.245, .256, .247), 'ironrust')
    rod(hub, spur, .159, 'stone', .018, 7)
    rod(hub, (spur[0]-.17, spur[1]-.24*s, spur[2]-.21), .112, 'dusk', .012, 6)
    rod(hub, tip, .212 if stone else .17, 'basalt', .026, 8)
    rod((hub[0]+.072, hub[1], hub[2]+.132), tip, .1, 'stone', .013, 7)
    for end in edge[:-1:2 if stone else 4]:
        rod(hub, end, .104 if stone else .095, 'dusk' if stone else 'stone', .024, 6)
        extension = Vector(hub).lerp(Vector(end), 1.125)
        rod(Vector(hub).lerp(Vector(end), .76), extension, .091 if stone else .067,
            'stone' if stone else 'horn', .009, 6)
        if stone:
            # Chiselled bright facets contrast with the thin scallops on the larger wyvern.
            rod(Vector(hub).lerp(Vector(end), .23), Vector(hub).lerp(Vector(end), .67),
                .114, 'stone', .062, 6)
    if stone:
        for i in range(2):
            p = Vector(hub).lerp(Vector(tip), .27+.31*i)
            rod(p, p+Vector((.076, s*.43, .128)), .138, 'basalt', .011, 5)


def tail(m, stone):
    rod = m.rod
    m.part = 'Tail'
    if stone:
        shell(m, [(-1.73, .86, .124, .117), (-1.29, .82, .181, .171), (-.76, .98, .293, .275)], 'basalt')
        rod((-1.21, 0, .86), (-1.64, 0, 1.17), .115, 'stone', .009, 6)
        m.part = 'TailTip'
        shell(m, [(-2.58, 1.31, .014, .014), (-2.15, 1.06, .325, .141),
                  (-2.04, .98, .105, .115), (-1.58, .85, .133, .147)], 'basalt', 'stone')
        for s, _ in SIDES:
            rod((-2.18, s*.19, 1.05), (-2.02, s*.47, 1.12), .105, 'dusk', .011, 6)
    else:
        shell(m, [(-2.94, .69, .155, .177), (-2.34, .91, .25, .278), (-1.76, 1.23, .322, .305),
                  (-1.07, 1.34, .48, .375)], 'basalt')
        for i in range(3):
            x, z = -1.56-.39*i, 1.48-.133*i
            rod((x, 0, z), (x-.446, 0, z+.317-.061*i), .141-.021*i, 'stone', .01, 6)
        m.part = 'TailTip'
        shell(m, [(-4.83, .51, .012, .013), (-4.09, .261, .161, .241),
                  (-3.44, .39, .147, .151), (-2.76, .764, .17, .186)], 'graphite', 'dusk')
        for s, _ in SIDES:
            membrane(m, (-3.34, 0, .457), [(-4.62, 0, .49), (-4.41, s*.328, .51),
                     (-4.46, s*.497, .61), (-3.94, s*.276, .396)], .066, False)
            rod((-3.52, 0, .424), (-4.51, s*.517, .62), .081, 'stone', .011, 6)
    m.ball(m.sockets['TailTip'], (.17, .175, .171), 'ironrust', detail=1)


def trunk(m, stone):
    rod, ball = m.rod, m.ball
    m.part = 'Body'
    if stone:
        shell(m, [(-.99, .99, .24, .211), (-.57, .971, .51, .39), (-.146, 1.18, .52, .53),
                  (.321, 1.354, .706, .671), (.656, 1.38, .498, .487)], 'basalt')
    else:
        shell(m, [(-1.434, 1.291, .368, .348), (-.73, 1.371, .682, .57), (.14, 1.402, .743, .714),
                  (.68, 1.46, .667, .667), (1.235, 1.555, .36, .399)], 'basalt')
    for s, side in SIDES:
        # Exposed ribs flank a pair of inlaid seat-colour dorsal plates.
        for i in range(3):
            x = .46-.284*i
            h = (1.31-.1*i) if stone else 1.44
            w = (.684-.04*i) if stone else .72
            mid = (x-.134, s*w, h)
            rod((x, s*(w-.24), h+.402), mid, .09, 'stone', .075, 7)
            rod(mid, (x+.091, s*.207, h-.502), .074, 'stone', .035, 7)
        x, z = (-.173, 1.637) if stone else (-.222, 2.02)
        m.box((x, s*.253, z), (.91 if stone else 1.31, .32, .144), 'lamp', .053,
              (-.309*s, -.391 if stone else -.171, -.186*s), taper=.88)
        ball(m.sockets['Wing'+side], (.331, .253, .274), 'basalt')
        # Bent hind legs remain tucked aft and below the shoulder on both types.
        hip = (-.519, s*.272, .99) if stone else (-.743, s*.341, 1.234)
        knee = (-.261, s*.484, .512) if stone else (-1.04, s*.569, .803)
        ankle = (-.742, s*.498, .26) if stone else (-1.64, s*.489, .612)
        rod(hip, knee, .263, 'dusk', .204, 7)
        ball(knee, (.211, .197, .206), 'basalt', detail=1)
        rod(knee, ankle, .136, 'graphite', .102, 7)
        for j in (-1, 0, 1):
            x, y, z = ankle
            toe = (x-.151, y+.103*j, z-.119)
            rod(ankle, toe, .089, 'dusk', .066, 6)
            rod(toe, (x-.292+.046*abs(j), y+.17*j, z-.242), .069, 'stone', .01, 6)
    for i in range(3):
        x, z = (.39-.307*i, 1.916-.144*i) if stone else (.59-.434*i, 2.034-.031*i)
        rod((x, 0, z), (x-.351, 0, z+.353), .132, 'stone', .011, 6)


def gargoyle(m):
    rod, ball, box = m.rod, m.ball, m.box
    m.part = 'Head'
    shell(m, [(.464, 1.481, .291, .331), (.892, 1.59, .464, .523),
              (1.246, 1.566, .398, .431), (1.504, 1.448, .234, .208)], 'dusk', 'basalt')
    box((1.361, 0, 1.263), (.409, .533, .252), 'graphite', .071)
    box((1.442, 0, 1.22), (.37, .529, .16), 'dusk', .047, taper=.87)
    rod((1.229, 0, 1.916), (1.576, 0, 1.471), .143, 'stone', .091, 5)
    rod((1.182, 0, 1.92), (.731, 0, 2.378), .153, 'stone', .012, 6)
    for s, side in SIDES:
        m.part = 'Head'
        horn = (.624, s*.478, 2.138)
        rod((.99, s*.267, 1.817), horn, .211, 'dusk', .14, 7)
        rod(horn, (.336, s*.629, 2.59), .139, 'stone', .008, 7)
        rod((.944, s*.29, 1.65), (.44, s*.673, 1.91), .154, 'basalt', .011, 5)
        ball((1.331, s*.242, 1.661), (.104, .162, .114), 'graphite', (s*.436, .26, 0))
        ball((1.41, s*.239, 1.658), (.06, .121, .051), 'coldwick', (s*.436, .26, 0))
        rod((1.378, s*.063, 1.683), (1.039, s*.485, 1.982), .075, 'stone', .09, 6)
        rod((1.519, s*.195, 1.198), (1.622, s*.26, 1.452), .076, 'stone', .012, 6)
        m.part = 'Arm'+side
        arm, wrist = m.sockets['Arm'+side], m.sockets['Claw'+side]
        elbow = (.167, s*.796, .727)
        ball(arm, (.313, .336, .322), 'dusk')
        rod(arm, elbow, .249, 'basalt', .169, 8)
        rod(elbow, wrist, .263, 'dusk', .189, 8)
        rod((.429, s*.916, .777), (.013, s*1.032, .912), .126, 'stone', .016, 6)
        rod((.67, s*.745, .636), wrist, .245, 'ironrust', .21, 8)
        m.part = 'Claw'+side
        ball((1.031, s*.724, .534), (.298, .271, .221), 'basalt')
        for i in (-1, 0, 1):
            knuckle = (1.484-.097*abs(i), s*.721+i*.26, .513-.067*abs(i))
            rod((1.038, s*.724+i*.126, .573), knuckle, .12, 'dusk', .085, 6)
            rod(knuckle, (1.682-.127*abs(i), s*.72+i*.224, .242), .099, 'stone', .012, 6)
        rod((1.102, s*.579, .457), (1.32, s*.418, .149), .116, 'stone', .011, 6)
    m.sockets['Claw'] = (1.61, -.72, .37)


def wyvern(m):
    rod, ball = m.rod, m.ball
    m.part = 'Head'
    shell(m, [(.817, 1.481, .441, .45), (1.448, 1.628, .372, .419), (1.821, 1.691, .279, .305),
              (2.265, 1.668, .432, .43), (2.626, 1.564, .344, .237),
              (3.076, 1.336, .158, .11), (3.154, 1.168, .044, .034)], 'basalt')
    rod((2.817, 0, 1.58), (3.152, 0, 1.182), .126, 'stone', .024, 6)
    rod((2.612, 0, 1.696), (1.488, 0, 2.65), .182, 'stone', .012, 7)
    for s, _ in SIDES:
        rod((2.463, s*.234, 1.686), (1.735, s*.371, 2.178), .129, 'dusk', .094, 6)
        rod((1.735, s*.371, 2.178), (1.029, s*.369, 2.39), .1, 'horn', .012, 6)
        ball((2.528, s*.318, 1.632), (.153, .086, .081), 'coldwick', (0, .335, 0))
        rod((2.694, s*.279, 1.669), (2.167, s*.467, 1.897), .033, 'stone', .102, 6)
        rod((2.473, s*.302, 1.479), (1.927, s*.508, 1.243), .131, 'dusk', .01, 6)
        for i in range(3):
            x, y, z = 2.536+.146*i, s*(.261-.041*i), 1.411-.046*i
            rod((x, y, z), (x+.083, y, z-.178+.024*i), .056, 'stone', .011, 5)
    m.part = 'Jaw'
    shell(m, [(2.142, 1.368, .161, .133), (2.383, 1.279, .296, .156),
              (2.897, 1.047, .161, .093), (3.072, 1.05, .057, .034)], 'dusk', 'graphite')
    for s, _ in SIDES:
        rod((2.308, s*.236, 1.299), (2.961, s*.117, 1.036), .08, 'stone', .041, 6)
    m.part = 'Throat'
    ball(m.sockets['Throat'], (.518, .344, .47), 'graphite', (0, -.27, 0))
    for s, _ in SIDES:
        for i in range(3):
            x, z = 1.59+.226*i, 1.105-.043*i
            rod((x, s*.238, 1.512), (x+.107, s*.332, z), .059, 'dusk', .091, 6)
            rod((x+.107, s*.332, z), (x+.119, 0, z-.24), .087, 'dusk', .051, 6)
        ball((2.037, s*.319, 1.241), (.081, .079, .202), 'coldwick', (0, -.265, 0))
    m.sockets['Mouth'] = (3.03, 0, 1.18)


def flier(kind):
    stone = kind == 10
    m = Model(f'NGT_U{kind}_Mesh')
    m.sockets = pivots(stone)
    m.colliders = [((0, 0, 1.16), (2.4, 1.46, 1.92))] if stone else [((0, 0, 1.41), (3.4, 1.57, 1.85))]
    trunk(m, stone)
    tail(m, stone)
    for s, side in SIDES:
        wing(m, s, side, stone)
    if stone:
        gargoyle(m)
    else:
        wyvern(m)
    assert set(pivots(stone)) == set(m.parts)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    for kind in (10, 11):
        unit = f'NGT_U{kind}'
        entry = export_realm.export('Civilizations/EternalNight', lambda: flier(kind))
        model = flier(kind)
        bind = pivots(kind == 10)
        local = dict(Body=model.sockets, Tail=('TailTip',), WingL=('FingerL',), WingR=('FingerR',),
                     FingerL=('WingTipL',), FingerR=('WingTipR',))
        if kind == 10:
            local.update(ArmL=('ClawL',), ArmR=('ClawR',), ClawR=('Claw',))
        else:
            local.update(Head=('Throat', 'Jaw', 'Mouth'))
        for name, pivot in bind.items():
            export_realm.reset()
            sockets = {key: model.sockets[key] for key in local.get(name, ())}
            export_piece(model, name, [name], pivot, FOLDER, unit+'_', sockets)
        entry.update(Pivots=bind, Palette=NIGHT)
        (export_realm.OUT/(unit+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
