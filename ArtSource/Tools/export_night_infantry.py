"""Eternal Night infantry, +X forward, metres. Export from a background Blender session."""
import json
from math import cos, radians, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightInfantry'
SIDES = ((1, 'L'), (-1, 'R'))
ELEVATION = {3: 0, 4: -12, 5: 32}
GRIP = {3: (.34, -.49, 1.54), 4: (.29, -.28, 1.32), 5: (.32, -.34, 1.73)}
SHIELD = (.67, .27, 1.15)


def rail(kind, x=0., y=0., z=0.):
    a = radians(ELEVATION[kind])
    gx, gy, gz = GRIP[kind]
    return gx + x*cos(a) - z*sin(a), gy+y, gz + x*sin(a) + z*cos(a)


def pivots(kind):
    bind = dict(Body=(0, 0, 1.08), Head=(.02, 0, 1.78))
    elbows = {3: ((.25, .49, 1.23), (.02, -.56, 1.26)),
              4: ((.35, .36, 1.19), (.005, -.53, 1.19)),
              5: ((.38, .31, 1.51), (.1, -.56, 1.35))}
    for i, (s, side) in enumerate(SIDES):
        bind['Arm'+side] = (0, s*.33, 1.64)
        bind['Bracer'+side] = elbows[kind][i]
        bind['Thigh'+side] = (0, s*.17, 1.08)
        bind['Boot'+side] = (.06, s*.17, .57)
    bind['Weapon'] = GRIP[kind]
    if kind == 3:
        bind.update(Shield=SHIELD, Link=SHIELD, Bolt=GRIP[kind])
    elif kind == 4:
        bind.update(PlateL=bind['ArmL'], PlateR=bind['ArmR'], Bolt=rail(4, 1.32))
    else:
        bind.update(Hook=rail(5, .24, 0, .152), Bolt=rail(5, .24, 0, .152))
    return bind


def plate(m, layers, trims, center=(0, 0, 0)):
    """Clipped corners leave a broad ridge for the top-down camera."""
    points = []
    for z, x, a, b in layers:
        points.extend((x+a*i, b*j, z) for i, j in
                      ((1, .6), (.54, 1), (-.54, 1), (-1, .6),
                       (-1, -.6), (-.54, -1), (.54, -1), (1, -.6)))
    assert len(layers) == len(trims)+1
    m.add(points, prism(8, len(layers)), trims[-1], center)
    cols = m.parts[m.part][2]
    for i, mat in enumerate(reversed(trims)):
        start = len(cols)-8*(i+1)
        cols[start:start+8] = [mat]*8


def frame(m, kind, bind):
    heavy = kind == 4
    rod, ball, box = m.rod, m.ball, m.box
    m.part = 'Body'
    # The cuirass has an exposed sternum flanked by a three-rib breastplate.
    width = .405 if heavy else .31
    plate(m, [(.92, -.04, .25, .34), (1.02, -.04, .23, .32), (1.16, 0, .19, .23),
              (1.48, 0, .245, width), (1.64, 0, .233, width), (1.76, -.04, .206, .269)],
          ['dusk', 'basalt', 'graphite', 'basalt', 'dusk'])
    rod((0, 0, 1.68), (.02, 0, 1.87), .144, 'stone', .114, 8)
    rod((0, 0, 1.05), (0, 0, 1.139), .32, 'ironrust', .29, 8)
    box((.29, 0, 1.097), (.084, .17, .17), 'stone', .025, (.785, 0, 0))
    rod((.225, 0, 1.205), (.263, 0, 1.661), .029, 'stone', .065, 6)
    for s, side in SIDES:
        for j in range(3):
            h = 1.257+j*.125
            w = width*(.77+.085*j)
            mid = (.23, s*w*.61, h+.105)
            rod((.248, s*.018, h), mid, .042, 'stone', .036, 6)
            rod(mid, (.019, s*w, h+.123), .036, 'stone', .019, 6)
        # Two separate pennant tails are short enough to clear both ankles.
        box((-.235, s*.146, .971), (.115, .253, .711 if kind == 5 else .49),
            'basalt', .038, (s*.181, .48, 0), taper=.67)
        box((-.309, s*.14, .999), (.066, .16, .403), 'lamp', .018, (s*.181, .48, 0))
        box((-.118, s*.272, 1.725), (.49, .238, .17), 'lamp', .059, (-s*.24, -.15, 0))
        if heavy:
            m.part = 'Plate'+side
            plate(m, [(-.235, .066, .291, .263), (-.184, .06, .318, .295),
                      (.025, .008, .382, .346), (.098, 0, .391, .36),
                      (.261, -.055, .289, .277), (.31, -.076, .214, .163)],
                  ['stone', 'graphite', 'ironrust', 'basalt', 'dusk'], (0, s*.575, 1.64))
            for i in range(2):
                rod((.223-i*.084, s*(.571+i*.16), 1.868),
                    (-.386, s*(.591+i*.194), 1.979+i*.073), .06, 'stone', .019, 6)
            box((-.049, s*.576, 1.953), (.249, .104, .035), 'ironrust', .01)
        else:
            ball((.019, s*.362, 1.657), (.267, .207, .183), 'basalt')
            rod((.018, s*.354, 1.62), (.02, s*.36, 1.673), .231, 'stone', .229, 8)
        m.part = 'Body'
        m.box((-.215, s*.157, 1.505), (.197, .257, .519), 'dusk', .053, (-s*.21, -.19, 0))
    box((-.34, 0, 1.5), (.122, .42, .478), 'lamp', .046, (0, -.18, 0), taper=.75)
    ball((.268, 0, 1.546), (.056, .083, .117), 'coldwick', detail=1)
    for s, side in SIDES:
        a, b = bind['Thigh'+side], bind['Boot'+side]
        m.part = 'Thigh'+side
        rod(a, b, .159 if heavy else .124, 'basalt', .089, 8)
        rod((.108, s*.17, .941), (.132, s*.17, .607), .047, 'stone', .028, 6)
        m.part = 'Boot'+side
        ball(b, (.144, .128, .138), 'ironrust' if heavy else 'dusk', detail=1)
        rod((-.021, s*.17, .129), b, .089, 'graphite', .12, 8)
        rod((.046, s*.17, .208), (.137, s*.17, .56), .074, 'stone', .105, 6)
        rod((-.019, s*.17, .145), (-.011, s*.17, .21), .143, 'ironrust', .125, 8)
        box((.057, s*.17, .084), (.422, .257, .168), 'basalt', .044, taper=.81)
        box((.186, s*.17, .088), (.235, .257, .136), 'dusk', .03, taper=.74)
        m.part = 'Arm'+side
        shoulder, elbow = bind['Arm'+side], bind['Bracer'+side]
        rod(shoulder, elbow, .142 if heavy else .103, 'basalt' if heavy else 'stone', .075, 7)
        ball(elbow, (.112, .114, .114), 'ironrust', detail=1)
        m.part = 'Bracer'+side
        palm = {3: (.532, .27, 1.15), 4: rail(4, .478, .075, -.129), 5: rail(5, .471, .062, -.081)}[kind]
        if side == 'R':
            palm = GRIP[kind] if kind == 3 else rail(kind, 0., 0., -.111)
        rod(elbow, palm, .13 if heavy else .104, 'dusk', .081, 8)
        cuff = tuple(.23*x+.77*y for x, y in zip(elbow, palm))
        rod(cuff, palm, .124, 'graphite', .088, 8)
        ball(palm, (.115, .108, .102), 'stone', detail=1)


def helm(m, kind):
    m.part = 'Head'
    rod, box, ball = m.rod, m.box, m.ball
    plate(m, [(1.798, .083, .139, .127), (1.953, .074, .212, .225),
              (2.117, .022, .259, .26), (2.249, -.019, .187, .201)], ['stone', 'stone', 'horn'])
    for s, _ in SIDES:
        ball((.268, s*.115, 2.014), (.062, .105, .086), 'graphite', (s*.29, 0, 0))
        ball((.317, s*.117, 2.016), (.036, .073, .041), 'coldwick', (s*.29, 0, 0))
        box((.22, s*.074, 1.869), (.085, .038, .127), 'horn', .011)
        rod((.075, .226*s, 2.104), (-.027, .205*s, 1.798), .105, 'basalt', .05, 6)
    rod((.283, 0, 1.971), (.27, 0, 1.903), .028, 'graphite', .057, 5)
    if kind == 3:
        plate(m, [(2.068, .026, .302, .292), (2.112, .021, .312, .306),
                  (2.231, -.021, .249, .266), (2.287, -.056, .157, .174)],
              ['ironrust', 'basalt', 'dusk'])
        for s in (-1, 0, 1):
            rod((.224, s*.147, 2.105), (.079, s*.216, 2.47-.099*abs(s)), .069, 'stone', .021, 5)
    elif kind == 4:
        plate(m, [(2.054, .035, .312, .294), (2.115, .037, .315, .296),
                  (2.29, -.031, .259, .25), (2.355, -.058, .173, .164)],
              ['stone', 'basalt', 'dusk'])
        box((.284, 0, 1.875), (.201, .372, .216), 'graphite', .04, taper=.78)
        for i in (-1, 0, 1):
            box((.383, .082*i, 1.878), (.033, .046, .157), 'ironrust', .01)
        for s, _ in SIDES:
            rod((-.123, s*.183, 2.182), (-.286, s*.34, 2.245), .118, 'horn', .084, 7)
            rod((-.286, s*.34, 2.245), (-.617, s*.398, 2.291), .084, 'stone', .008, 7)
    else:
        plate(m, [(2.071, .023, .337, .301), (2.126, .039, .367, .329),
                  (2.32, -.148, .249, .232), (2.517, -.461, .032, .037)],
              ['stone', 'dusk', 'basalt'])
        for s, _ in SIDES:
            rod((-.124, s*.209, 2.226), (-.589, s*.291, 2.349), .076, 'stone', .011, 6)
            rod((-.17, s*.197, 2.113), (-.488, s*.242, 1.812), .098, 'basalt', .043, 7)


def shieldbearer(m):
    rod, box, ball = m.rod, m.box, m.ball
    m.part = 'Shield'
    x, y, z = SHIELD
    box((.552, y, z), (.134, .092, .485), 'ironrust', .021)
    box(SHIELD, (.181, 1.127, 1.727), 'stone', .069)
    box((.746, y, z), (.116, .963, 1.553), 'basalt', .036)
    # The broken crown and crossed writing bones frame a cold wick.
    for s, _ in SIDES:
        tip = (.849, y+s*.327, 1.504)
        rod((.837, y-s*.259, .541), tip, .039, 'stone', .052, 6)
        rod(tip, (.849, y+s*.392, 1.654), .089, 'horn', .011, 5)
        rod((.85, y+s*.326, 1.697), (.85, y+s*.079, 1.641), .052, 'stone', n=6)
        rod((.85, y+s*.326, 1.697), (.85, y+s*.372, 1.836), .052, 'stone', .025, 6)
        for end in (-1, 1):
            box((.749, y+s*.481, z+end*.736), (.134, .157, .253), 'ironrust', .029)
            ball((.826, y+s*.483, z+end*.741), (.042, .051, .051), 'stone', detail=1)
    ball((.829, y, 1.327), (.079, .115, .193), 'coldwick', detail=1)
    # This overlay is a separate component so the runtime can remove it on loss of formation.
    m.part = 'Link'
    for s, _ in SIDES:
        for h in (.915, 1.158):
            rod((.889, y+s*.195, h-.075), (.885, y+s*.509, h+.107), .043, 'coldwick', n=6)
            rod((.885, y+s*.509, h+.107), (.694, y+s*.558, h+.107), .043, 'coldwick', n=6)
    m.part = 'Weapon'
    rod(rail(3, -.316), rail(3, .146), .068, 'graphite', .058, 8)
    rod(rail(3, -.277), rail(3, -.158), .104, 'ironrust', .063, 6)
    m.part = 'Bolt'
    rod(rail(3, .089), rail(3, .69), .048, 'stone', .029, 7)
    rod(rail(3, .622), rail(3, .935), .119, 'stone', .009, 5)
    for s, _ in SIDES:
        rod(rail(3, .653), rail(3, .542, 0, s*.141), .054, 'coldwick', .009, 5)
    m.sockets['Hand_R'] = GRIP[3]


def breaker(m):
    rod = m.rod
    m.part = 'Weapon'
    rod(rail(4, -.424), rail(4, .8), .122, 'graphite', .184, 8)
    rod(rail(4, -.414), rail(4, -.287), .204, 'ironrust', .169, 8)
    rod(rail(4, .333), rail(4, .407), .235, 'stone', .21, 8)
    # Heavy, fluted punch with four distinct jaws surrounding the exposed nail.
    for start, end, r1, r2, mat in ((.567, .684, .211, .36, 'dusk'), (.684, .765, .36, .36, 'ironrust'),
                                     (.765, 1.315, .354, .122, 'basalt'), (1.304, 1.397, .146, .126, 'ironrust')):
        rod(rail(4, start), rail(4, end), r1, mat, r2, 12)
    for i in range(4):
        a = radians(45+90*i)
        def rib(x, r):
            return rail(4, x, r*cos(a), r*sin(a))
        rod(rib(.733, .337), rib(1.342, .129), .086, 'stone', .037, 6)
        rod(rib(1.342, .129), rib(1.475, .147), .043, 'stone', .007, 6)
    m.part = 'Bolt'
    rod(rail(4, 1.317), rail(4, 1.58), .081, 'coldwick', .076, 8)
    rod(rail(4, 1.551), rail(4, 1.874), .102, 'stone', .009, 6)
    m.sockets['Muzzle'] = rail(4, 1.397)


def hunter(m):
    rod, ball = m.rod, m.ball
    m.part = 'Weapon'
    rod(rail(5, -.332), rail(5, .908), .134, 'basalt', .089, 8)
    rod(rail(5, -.321), rail(5, -.231), .171, 'ironrust', .156, 8)
    rod(rail(5, .673), rail(5, .828), .152, 'dusk', .132, 8)
    for s, _ in SIDES:
        rod(rail(5, .021, s*.081, .095), rail(5, .968, s*.081, .095), .027, 'stone', n=6)
        chain = [rail(5, x, s*y, z) for x, y, z in
                 ((.768, .032, .012), (.91, .472, -.039), (.821, .773, -.02),
                  (.509, 1.08, .078), (.656, 1.203, .136))]
        for j, (a, b) in enumerate(zip(chain, chain[1:])):
            rod(a, b, .121-j*.019, ('stone', 'horn', 'stone', 'stone')[j], .102-j*.026, 7)
        ball(chain[1], (.133, .133, .133), 'ironrust', detail=1)
        rod(chain[1], rail(5, 1.167, s*.612, .053), .091, 'stone', .011, 6)
        rod(chain[-2], rail(5, .245, 0, .143), .019, 'dusk', n=6)
    m.part = 'Hook'
    for s, _ in SIDES:
        rod(rail(5, .241, s*.067, .023), rail(5, .158, s*.094, .203), .047, 'ironrust', .063, 6)
        rod(rail(5, .158, s*.094, .203), rail(5, .275, s*.066, .211), .062, 'stone', .013, 6)
    m.part = 'Bolt'
    rod(rail(5, .216, 0, .152), rail(5, 1.164, 0, .152), .042, 'stone', n=7)
    rod(rail(5, 1.12, 0, .152), rail(5, 1.462, 0, .152), .109, 'coldwick', .008, 5)
    for s, _ in SIDES:
        rod(rail(5, 1.227, 0, .152), rail(5, 1.003, s*.205, .152), .059, 'stone', .008, 6)
    m.sockets['Arrow'] = rail(5, .965, 0, .152)


def infantry(kind):
    m = Model(f'NGT_U0{kind}_Mesh')
    bind = pivots(kind)
    m.sockets = dict(bind)
    m.colliders = [((0, 0, 1.12), (.84, 1.17 if kind == 4 else .93, 2.24))]
    frame(m, kind, bind)
    helm(m, kind)
    {3: shieldbearer, 4: breaker, 5: hunter}[kind](m)
    assert set(bind) == set(m.parts)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    for kind in (3, 4, 5):
        unit = f'NGT_U0{kind}'
        entry = export_realm.export('Civilizations/EternalNight', lambda: infantry(kind))
        model = infantry(kind)
        bind = pivots(kind)
        # FBX part sockets use local coordinates. The intact mesh keeps ground-space references.
        emitters = {k: v for k, v in model.sockets.items() if k not in bind}
        anchors = dict(Body=model.sockets, Weapon=emitters)
        for name, pivot in bind.items():
            export_realm.reset()
            export_piece(model, name, [name], pivot, FOLDER, unit+'_', anchors.get(name))
        entry.update(Pivots=bind, Palette=NIGHT)
        (export_realm.OUT/(unit+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
