"""NGT_U07. Eternal Night light cavalry, +X forward, metre-space hinge locations."""
import json
from math import cos, radians, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

SIDES = ((1, 'L'), (-1, 'R'))
PIVOTS = dict(Body=(0, 0, 1.68), Neck=(1.08, 0, 1.92), Rider=(-.12, 0, 2.22),
              ManeL=(1.613, .199, 2.575), ManeR=(1.613, -.199, 2.575),
              Tail=(-1.48, 0, 1.897), Arm=(.076, -.392, 2.932),
              Lance=(.65, .961, 2.58), Javelin=(.484, -.923, 2.767))
for end, front in ((1, 'F'), (-1, 'B')):
    for sign, side in SIDES:
        PIVOTS['Thigh'+front+side] = (end*1.02, sign*.48, 1.61)
        PIVOTS['Hoof'+front+side] = (end*1.02, sign*.48, .65)


def lock(m, path, color, rim):
    """Four-sided locks of hair with a ridge that catches the high camera."""
    vertices = [(x, y+a*w, z+b*h) for x, y, z, w, h in path
                for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1))]
    m.add(vertices, prism(4, len(path)), color)
    materials = m.parts[m.part][2]
    for i in range(len(path)-1):
        materials[-4*(i+1)+1] = rim


def steed(m):
    ball, rod, box = m.ball, m.rod, m.box
    m.part = 'Body'
    ball((0, 0, 1.665), (1.438, .558, .547), 'graphite')
    ball((.935, 0, 1.71), (.698, .61, .675), 'basalt', (0, .214, 0))
    ball((-.978, 0, 1.709), (.727, .636, .605), 'basalt')
    box((-.116, 0, 2.136), (1.174, 1.238, .211), 'ironrust', .069)
    ball((-.124, 0, 2.202), (.503, .568, .175), 'graphite')
    for s, side in SIDES:
        # Three exposed curved ribs frame the seat-colour strip along each flank.
        for j in range(3):
            x = .72 - j*.304
            high = (x, s*.389, 2.072)
            middle = (x+.132, s*.601, 1.758)
            low = (x+.044, s*.437, 1.373)
            rod(high, middle, .083, 'stone', .072, 6)
            rod(middle, low, .072, 'stone', .034, 6)
        box((-.915, s*.561, 1.731), (.99, .093, .683), 'graphite', .035,
            (-s*.25, .194, 0), .831)
        box((-.978, s*.635, 1.746), (.683, .073, .472), 'lamp', .033,
            (-s*.25, .194, 0), .769)
        box((-.991, s*.389, 2.207), (.926, .452, .094), 'lamp', .037,
            (-s*.411, -.056, 0), .851)
        box((-1.015, s*.422, 2.256), (.121, .468, .068), 'ironrust', .024, (-s*.411, -.056, 0))
        rod((1.302, s*.39, 2.081), (1.556, s*.286, 1.621), .105, 'ironrust', .089, 6)
        rod((1.556, s*.286, 1.621), (1.546, 0, 1.479), .089, 'stone', .061, 6)
        for key in ('F', 'B'):
            joint = key + side
            hip, knee = PIVOTS['Thigh'+joint], PIVOTS['Hoof'+joint]
            x, y, _ = hip
            m.part = 'Thigh'+joint
            elbow = (x+(.064 if key == 'F' else -.139), y, 1.105)
            rod(hip, elbow, .237 if key == 'F' else .276, 'basalt', .154, 8)
            rod(elbow, knee, .162, 'graphite', .112, 8)
            rod((x+.083, y, 1.44), (elbow[0]+.142, y, 1.105), .106, 'dusk', .08, 7)
            rod((elbow[0]+.142, y, 1.105), (x+.091, y, .657), .08, 'stone', .051, 7)
            ball(knee, (.171, .146, .154), 'ironrust', detail=1)
            m.part = 'Hoof'+joint
            ankle = (x-.032, y, .157)
            rod(knee, ankle, .108, 'basalt', .115, 8)
            rod((x-.008, y, .393), (x-.029, y, .26), .133, 'stone', .149, 8)
            box((x+.057, y, .116), (.457, .333, .232), 'graphite', .041, taper=.72)
            box((x+.195, y, .1), (.196, .322, .081), 'dusk', .027, taper=.71)
        m.part = 'Body'
    m.part = 'Tail'
    for i in (-1, 0, 1):
        lock(m, [(-1.463, 0, 1.88, .096, .115), (-1.835, .13*i, 1.886, .112, .183),
                 (-2.32, .194*i, 1.447+.153*i, .132, .193), (-2.712, .28*i, 1.383+.232*i, .081, .099),
                 (-3.03+.288*abs(i), .252*i, 1.103+.229*i, .009, .013)],
             'basalt' if i else 'dusk', 'dusk' if i else 'coldwick')


def head(m):
    ball, rod, box = m.ball, m.rod, m.box
    m.part = 'Neck'
    rod((1.044, 0, 1.89), (1.704, 0, 2.488), .466, 'basalt', .297, 10)
    ball((1.845, 0, 2.516), (.503, .356, .422), 'graphite', (0, .528, 0))
    rod((1.911, 0, 2.512), (2.447, 0, 2.088), .323, 'basalt', .196, 8)
    box((2.416, 0, 2.092), (.384, .457, .311), 'graphite', .081, (0, .542, 0))
    box((2.239, 0, 2.541), (.877, .312, .127), 'stone', .047, (0, .687, 0), .575)
    for s, side in SIDES:
        rod((1.768, s*.206, 2.78), (1.552, s*.285, 3.095), .115, 'dusk', .013, 7)
        rod((1.979, s*.178, 2.822), (1.72, s*.347, 3.176), .078, 'stone', .024, 6)
        rod((1.72, s*.347, 3.176), (1.458, s*.335, 3.219), .052, 'horn', .01, 6)
        ball((2.031, s*.314, 2.593), (.178, .068, .079), 'coldwick', (0, .394, 0), 1)
        rod((1.901, s*.31, 2.713), (2.196, s*.293, 2.612), .063, 'stone', .027, 6)
        rod((2.388, s*.199, 2.206), (1.922, s*.334, 2.346), .059, 'stone', .082, 7)
        rod((1.922, s*.334, 2.346), (1.433, s*.352, 2.261), .049, 'ironrust', .041, 7)
        ball((2.444, s*.232, 2.135), (.083, .045, .077), 'ironrust', detail=1)
        m.part = 'Mane'+side
        for i in range(3):
            x, y, z = PIVOTS[m.part]
            lock(m, [(x+.09, y, z+.103-.137*i, .105, .159),
                     (1.384, s*(.341+.07*i), 2.796-.143*i, .146, .162),
                     (1.011, s*(.442+.107*i), 2.649-.147*i, .142, .194),
                     (.703, s*(.452+.111*i), 2.651-.215*i, .09, .111),
                     (.37-.085*i, s*(.566+.111*i), 2.529-.197*i, .009, .012)],
                 'dusk' if i == 1 else 'basalt', 'coldwick' if i == 1 else 'dusk')
        m.part = 'Neck'


def rider(m):
    ball, rod, box = m.ball, m.rod, m.box
    m.part = 'Rider'
    rod(PIVOTS['Rider'], (.089, 0, 2.991), .293, 'basalt', .371, 9)
    rod((-.065, 0, 2.372), (-.022, 0, 2.522), .316, 'ironrust', .32, 9)
    for s, _ in SIDES:
        knee, foot = (.289, s*.645, 1.967), (.052, s*.709, 1.461)
        rod((-.095, s*.209, 2.27), knee, .153, 'graphite', .135, 7)
        rod(knee, foot, .147, 'basalt', .103, 7)
        box((foot[0]+.079, foot[1], foot[2]), (.379, .235, .19), 'graphite', .053)
        rod((.39, s*.709, 1.994), (.121, s*.789, 1.551), .087, 'stone', .044, 7)
        ball((.047, s*.392, 2.976), (.362, .237, .201), 'dusk', (0, .217, 0))
        rod((.104, s*.419, 3.086), (-.447, s*.561, 3.239), .117, 'stone', .023, 6)
        for j in range(3):
            rod((.373, s*.014, 2.699+.131*j), (.189, s*.303, 2.819+.119*j), .049, 'stone', .024, 6)
    # A swept crest and close skull mask keep the rider clear of the horse's ears when leaning.
    ball((.167, 0, 3.309), (.261, .254, .319), 'stone')
    box((.366, 0, 3.217), (.205, .34, .23), 'basalt', .052)
    box((.39, 0, 3.345), (.128, .396, .069), 'coldwick', .019)
    rod((.142, 0, 3.384), (.089, 0, 3.564), .335, 'dusk', .297, 9)
    rod((.089, 0, 3.561), (-.408, 0, 3.753), .286, 'basalt', .013, 8)
    lock(m, [(.09, 0, 3.64, .081, .105), (-.304, 0, 3.832, .10, .159),
             (-.754, 0, 3.685, .078, .12), (-1.124, 0, 3.599, .013, .018)], 'ironrust', 'ironrust')
    for s, side in SIDES:
        m.part = 'Rider' if s == 1 else 'Arm'
        hand = PIVOTS['Lance' if s == 1 else 'Javelin']
        elbow = (.137 if s == 1 else -.012, s*.663, 2.632)
        rod((.076, .392*s, 2.932), elbow, .136, 'graphite', .109, 8)
        rod(elbow, hand, .117, 'dusk', .084, 7)
        ball(elbow, (.128, .113, .108), 'ironrust', detail=1)
        ball(hand, (.138, .124, .125), 'stone', detail=1)


def weapons(m):
    for name, degrees, rear, reach in [('Lance', 12, 1.306, 3.244), ('Javelin', 0, .695, 1.369)]:
        m.part = name
        x, y, z = PIVOTS[name]
        a = radians(degrees)

        def along(distance, lift=0):
            return x+distance*cos(a)-lift*sin(a), y, z+distance*sin(a)+lift*cos(a)

        heavy = name == 'Lance'
        width = .073 if heavy else .05
        m.rod(along(-rear), along(reach-.33), width, 'graphite', width*.71, 8)
        m.rod(along(-rear-.173), along(-rear+.084), .017, 'stone', width*1.37, 6)
        m.rod(along(.152), along(.327), width*1.55, 'ironrust', width*1.22, 8)
        m.rod(along(reach-.681), along(reach-.525), width*1.05, 'ironrust', width*1.64, 7)
        m.rod(along(reach-.537), along(reach), width*2.125, 'stone', .008, 5)
        for s in (-1, 1):
            m.rod(along(reach-.406), along(reach-.748, s*width*3.106), width, 'coldwick', .013, 5)
        m.sockets[name+'Tip'] = along(reach)


def nightmare():
    m = Model('NGT_U07_Mesh')
    m.sockets = dict(PIVOTS, Hand_R=PIVOTS['Javelin'], Hand_L=PIVOTS['Lance'])
    m.colliders = [((0, 0, 1.476), (3.043, 1.48, 2.952))]
    steed(m)
    head(m)
    rider(m)
    weapons(m)
    assert set(PIVOTS) == set(m.parts)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Nightmare'
    export_realm.OUT.mkdir(exist_ok=True)
    meta = export_realm.export('Civilizations/EternalNight', nightmare)
    model = nightmare()
    local = dict(Body=model.sockets, Rider=('Hand_L', 'Hand_R', 'Arm', 'Lance', 'Javelin'),
                 Arm=('Hand_R',), Lance=('Hand_L', 'LanceTip'), Javelin=('Hand_R', 'JavelinTip'),
                 Neck=('ManeL', 'ManeR'))
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {key: model.sockets[key] for key in local.get(name, ())}
        export_piece(model, name, [name], pivot, 'Nightmare', 'NGT_U07_', sockets)
    meta.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'Nightmare.json').write_text(json.dumps(meta, indent=2)+'\n', encoding='utf-8')
