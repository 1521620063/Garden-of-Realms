"""NGT_U09, the keeper of names. Metres, +X forward. Run in background Blender."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_night_infantry import SIDES, plate
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

SPINE = (.75, .47, 1.56)
PIVOTS = dict(Body=(0, 0, 1.08), Head=(.02, 0, 1.78),
              ArmL=(0, .33, 1.64), ArmR=(0, -.33, 1.64),
              BracerL=(.22, .52, 1.24), BracerR=(.05, -.58, 1.28),
              ThighL=(0, .17, 1.08), ThighR=(0, -.17, 1.08),
              BootL=(.06, .17, .57), BootR=(.06, -.17, .57),
              Mantle=(-.22, 0, 1.65), Staff=(.54, -.71, 1.42),
              Wick=(.54, -.71, 2.63), Book=SPINE, Cover=SPINE, Page=SPINE, Ink=SPINE)


def vestments(m):
    rod, box, ball = m.rod, m.box, m.ball
    m.part = 'Body'
    plate(m, [(.76, -.04, .266, .398), (.82, -.04, .27, .39),
              (1.1, 0, .205, .249), (1.32, 0, .222, .281),
              (1.64, -.025, .264, .362), (1.76, -.034, .213, .283)],
          ['dusk', 'basalt', 'graphite', 'basalt', 'dusk'])
    rod((0, 0, 1.07), (0, 0, 1.161), .303, 'ironrust', .292, 8)
    rod((0, 0, 1.68), (.02, 0, 1.87), .135, 'stone', .108, 8)
    box((.277, 0, 1.111), (.107, .163, .163), 'stone', .023, (.785, 0, 0))
    box((.25, 0, .914), (.065, .181, .277), 'lamp', .016, (0, -.143, 0))
    # The yoke carries the team bands and two ivory clasps.
    for s, _ in SIDES:
        ball((-.077, s*.349, 1.671), (.296, .233, .181), 'graphite', (-s*.21, -.05, 0))
        box((-.098, s*.383, 1.781), (.468, .304, .134), 'lamp', .046, (-s*.274, -.14, 0), .81)
        rod((.155, s*.304, 1.741), (-.397, s*.475, 1.917), .073, 'stone', .028, 7)
        for j in range(2):
            rod((.247, 0, 1.301+.166*j), (.194, s*.279, 1.532+.151*j),
                .029, 'stone', .043, 6)
        box((-.155, s*.225, 1.27), (.137, .104, .439), 'lamp', .03, (s*.19, -.164, 0))
    ball((.261, 0, 1.494), (.07, .078, .108), 'ironrust', detail=1)
    # Each pleat follows the same mantle hinge. Leave the boots exposed.
    m.part = 'Mantle'
    for i in range(-2, 3):
        base = .223 + .082*abs(i)
        path = [(-.755+.067*abs(i), .181*i, base, .129),
                (-.636+.055*abs(i), .168*i, base+.075, .14),
                (-.395+.032*abs(i), .137*i, .99, .113),
                (-.212+.02*abs(i), .133*i, 1.714, .104)]
        vertices = [(x+.077*a, y+w*b, z) for x, y, z, w in path
                    for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1))]
        m.add(vertices, prism(4, 4), 'dusk' if i == 0 else 'basalt')
        m.parts[m.part][2][-12:-8] = ['stone']*4
    for s, _ in SIDES:
        rod((-.654, s*.403, .442), (-.416, s*.315, 1.019), .034, 'horn', .027, 6)
        rod((-.416, s*.315, 1.019), (-.211, s*.306, 1.709), .029, 'horn', .048, 6)
        rod((-.39, 0, 1.36), (-.283, s*.26, 1.641), .049, 'stone', .029, 6)
    box((-.443, 0, 1.156), (.079, .194, .325), 'ironrust', .023, (0, .308, 0), .68)
    box((-.491, 0, 1.165), (.033, .102, .241), 'stone', .011, (0, .308, 0), .73)


def hood(m):
    m.part = 'Head'
    ball, rod, box = m.ball, m.rod, m.box
    plate(m, [(1.752, -.052, .252, .276), (1.829, -.023, .302, .319),
              (2.111, -.017, .319, .307), (2.212, -.036, .296, .296),
              (2.371, -.105, .217, .221), (2.501, -.219, .058, .095)],
          ['dusk', 'basalt', 'dusk', 'basalt', 'basalt'])
    ball((.211, 0, 2.018), (.143, .261, .252), 'graphite')
    box((.294, 0, 1.898), (.104, .206, .106), 'stone', .023, taper=1.16)
    for j in (-1, 0, 1):
        box((.347, .052*j, 1.914), (.015, .013, .068), 'graphite', .004)
    for s, _ in SIDES:
        ball((.333, .109*s, 2.031), (.034, .075, .036), 'coldwick', (s*.254, 0, 0), 1)
        rod((.282, s*.207, 1.822), (.275, s*.245, 2.105), .033, 'stone', .041, 6)
        rod((.275, s*.245, 2.105), (.287, 0, 2.316), .041, 'stone', .029, 6)
        rod((.287, 0, 2.316), (-.192, .069*s, 2.507), .038, 'ironrust', .019, 6)
        rod((.045, .273*s, 2.159), (-.279, .224*s, 1.811), .081, 'dusk', .036, 6)
        rod((-.279, .224*s, 1.811), (-.503, .197*s, 1.569), .036, 'ironrust', .019, 6)
        rod((-.503, .197*s, 1.569), (-.556, .174*s, 1.36), .051, 'stone', .015, 6)
    box((.294, 0, 2.241), (.092, .097, .097), 'ironrust', .018, (.785, 0, 0))


def limbs(m):
    rod, box, ball = m.rod, m.box, m.ball
    for s, side in SIDES:
        a, b = PIVOTS['Thigh'+side], PIVOTS['Boot'+side]
        m.part = 'Thigh'+side
        rod(a, b, .125, 'basalt', .091, 8)
        rod((.104, s*.17, .82), (.132, s*.17, .606), .049, 'stone', .032, 6)
        m.part = 'Boot'+side
        ball(b, (.144, .128, .138), 'dusk', detail=1)
        rod((-.021, s*.17, .129), b, .089, 'graphite', .12, 8)
        rod((.049, s*.17, .212), (.144, s*.17, .566), .064, 'stone', .078, 6)
        rod((-.019, s*.17, .145), (-.011, s*.17, .21), .143, 'ironrust', .125, 8)
        box((.057, s*.17, .084), (.422, .257, .168), 'basalt', .044, taper=.81)
        box((.186, s*.17, .088), (.235, .257, .136), 'dusk', .03, taper=.74)
        m.part = 'Arm'+side
        shoulder, elbow = PIVOTS[m.part], PIVOTS['Bracer'+side]
        rod(shoulder, elbow, .132, 'basalt', .154, 8)
        ball(elbow, (.168, .152, .163), 'graphite', detail=1)
        m.part = 'Bracer'+side
        hand = m.sockets['Hand_'+side]
        cuff = tuple(.29*x+.71*y for x, y in zip(elbow, hand))
        hem = tuple(.4*x+.6*y for x, y in zip(elbow, hand))
        rod(elbow, hand, .152, 'dusk', .072, 8)
        rod(hem, cuff, .139, 'ironrust', .151, 8)
        ball(hand, (.124, .121, .076 if s == 1 else .105), 'stone', detail=1)
        for j in (-1, 0, 1):
            if s == 1:
                rod((.72, .581+.046*j, 1.43), (.854, .589+.052*j, 1.46), .029, 'stone', .021, 5)
            else:
                rod((.599, -.651, 1.421+.047*j), (.597, -.782, 1.42+.047*j), .028, 'stone', .025, 5)


def lantern(m):
    m.part = 'Staff'
    x, y, _ = PIVOTS['Staff']

    def at(z, r=0., a=0.):
        return x+r*cos(a), y+r*sin(a), z

    rod = m.rod
    rod(at(.159), at(2.294), .042, 'graphite', .057, 9)
    rod(at(.131), at(.298), .044, 'horn', .082, 8)
    for h in (.284, 1.231, 1.539, 1.904):
        rod(at(h), at(h+.061), .077, 'ironrust', .087, 8)
    rod(at(2.037), at(2.294), .073, 'stone', .182, 8)
    rod(at(2.261), at(2.363), .131, 'basalt', .302, 8)
    rod(at(2.353), at(2.396), .303, 'ironrust', .27, 8)
    # Open arches leave the cold flame readable from above. The empty cage stays dark.
    for j in range(4):
        a = tau*(j+.5)/4
        rod(at(2.355, .248, a), at(2.727, .277, a), .044, 'stone', .039, 6)
        rod(at(2.727, .277, a), at(2.974, .091, a), .039, 'stone', .033, 6)
        rod(at(2.684, .269, a), at(2.865, .335, a), .054, 'basalt', .009, 6)
        rod(at(2.349, .232, a), at(2.118, .349, a), .037, 'ironrust', .021, 6)
        rod(at(2.118, .349, a), at(2.017, .349, a), .046, 'horn', .011, 6)
    rod(at(2.944), at(3.039), .147, 'graphite', .079, 8)
    rod(at(3.034), at(3.189), .085, 'ironrust', .009, 6)
    m.part = 'Wick'
    rod(at(2.393), at(2.551), .097, 'coldwick', .211, 7)
    rod(at(2.551), at(2.739, .041), .211, 'coldwick', .127, 7)
    rod(at(2.739, .041), at(2.898, -.044), .127, 'coldwick', .013, 7)
    rod(at(2.541, -.083), at(2.787, -.169), .108, 'coldwick', .013, 6)


def ledger(m):
    x, y, _ = SPINE
    rod, box = m.rod, m.box
    m.part = 'Book'
    rod((.315, y, 1.503), (1.185, y, 1.503), .039, 'ironrust', n=8)
    # Both halves pivot above the page surface. The right leaf folds over the left.
    for s, name in SIDES:
        m.part = 'Book' if name == 'L' else 'Cover'
        mid = y+s*.194
        box((x, mid, 1.468), (.852, .377, .038), 'basalt', .014)
        box((x, mid, 1.514), (.785, .339, .061), 'stone', .013, taper=.984)
        for t in (-1, 1):
            box((x+.37*t, y+s*.344, 1.47), (.112, .089, .048), 'ironrust', .013)
        # A second pointed arch on the back is visible only when closed.
        if name == 'R':
            for t in (-1, 1):
                rod((.468, mid+.109*t, 1.449), (.866, mid+.109*t, 1.449), .019, 'stone', n=5)
                rod((.866, mid+.109*t, 1.449), (1.032, mid, 1.449), .019, 'stone', n=5)
            box((.767, mid, 1.444), (.147, .079, .029), 'ironrust', .009)
            m.part = 'Page'
            box((x, mid, 1.55), (.765, .341, .012), 'stone', .003)
        for i, width in enumerate((.22, .157, .212, .181, .142, .198 if s == -1 else 0)):
            if width:
                box((1.017-.106*i, mid+.107-width*.5, 1.5565 if s == -1 else 1.546),
                    (.019, width, .006), 'ironrust' if i == 0 else 'graphite', .002)
    m.part = 'Ink'
    box((.487, y+.192, 1.549), (.046, .229, .011), 'coldwick', .003)
    box((.487, y+.316, 1.549), (.068, .055, .011), 'ironrust', .003)


def name_priest():
    m = Model('NGT_U09_Mesh')
    m.sockets = dict(PIVOTS, Hand_L=(.685, .586, 1.42), Hand_R=PIVOTS['Staff'], Lantern=PIVOTS['Wick'])
    m.colliders = [((0, 0, 1.12), (.84, .93, 2.24))]
    vestments(m)
    hood(m)
    limbs(m)
    lantern(m)
    ledger(m)
    assert set(PIVOTS) == set(m.parts)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'NamePriest'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', name_priest)
    model = name_priest()
    local = dict(Body=model.sockets, BracerL=('Hand_L', 'Book'), BracerR=('Hand_R', 'Staff'),
                 Staff=('Hand_R', 'Lantern', 'Wick'), Book=('Hand_L', 'Book', 'Cover', 'Page', 'Ink'))
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        anchors = {k: model.sockets[k] for k in local.get(name, ())}
        export_piece(model, name, [name], pivot, 'NamePriest', 'NGT_U09_', anchors)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'NamePriest.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
