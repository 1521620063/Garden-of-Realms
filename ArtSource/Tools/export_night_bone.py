"""Eternal Night's ossuary giant and ancient bone dragon. Metres, +X forward, +Z up."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightBone'
SIDES = ((1, 'L'), (-1, 'R'))


def pivots(giant):
    if giant:
        joints = dict(Body=(0, 0, 2.08), Spine=(-.16, 0, 2.2), Head=(.44, 0, 3.69),
                      Stake=(.87, -1.49, .68))
    else:
        joints = dict(Body=(0, 0, 2.12), Neck=(1.18, 0, 2.29), Head=(2.96, 0, 2.94),
                      Jaw=(3.46, 0, 2.37), Tail=(-1.5, 0, 1.96), TailMid=(-3.12, 0, 1.37),
                      TailTip=(-4.74, 0, 1.09), RibBack=(-.72, 0, 2.06), FireBack=(-.72, 0, 1.91),
                      RibFront=(.5, 0, 2.21), FireFront=(.5, 0, 2.01))
    for s, side in SIDES:
        if giant:
            joints['Shoulder'+side] = (0, s*.76, 3.61)
            joints['Arm'+side] = (.06, s*1.15, 3.21)
            joints['Bracer'+side] = (-.08, s*1.39, 1.84)
            joints['Thigh'+side] = (0, s*.43, 1.91)
            joints['Boot'+side] = (.36, s*.66, 1.02)
        else:
            joints['Wing'+side] = (.59, s*.75, 2.46)
            joints['Finger'+side] = (1.32, s*3.2, 3.25)
            joints['Tip'+side] = (.42, s*5.22, 2.98)
    return joints


def sweep(m, path, mat='stone', aspect=1., edge=None, n=6):
    """Polygonal bone shaft through position/radius pairs, with a continuous ridge."""
    nodes = [Vector(p) for p, _ in path]
    tangent = (nodes[1]-nodes[0]).normalized()
    x = tangent.orthogonal().normalized()
    verts = []
    for i, (center, (_, radius)) in enumerate(zip(nodes, path)):
        axis = (nodes[min(i+1, len(nodes)-1)]-nodes[max(i-1, 0)]).normalized()
        x = tangent.rotation_difference(axis) @ x
        y = axis.cross(x)
        tangent = axis
        for j in range(n):
            a = tau*j/n
            verts.append(center+(x*cos(a) + y*(sin(a)*aspect))*radius)
    faces = prism(n, len(nodes))
    m.add(verts, faces, mat)
    if edge:
        colors = m.parts[m.part][2]
        for i in range(len(nodes)-1):
            start = len(colors)-len(faces)+2+i*n
            colors[start:start+2] = [edge, edge]


def shaft(m, a, b, radius, mat='stone'):
    a, b = Vector(a), Vector(b)
    sweep(m, [(a, radius), (a.lerp(b, .17), radius*1.13), (a.lerp(b, .56), radius*.69),
              (a.lerp(b, .87), radius), (b, radius*.9)], mat, .89, 'horn' if mat == 'stone' else None)


def titan_chest(m):
    rod, ball, box = m.rod, m.ball, m.box
    m.part = 'Body'
    # A broad, divided iliac crest and a narrow spine leave gaps at the waist.
    box((-.055, 0, 1.97), (1.02, 1.37, .51), 'basalt', .13, taper=.8)
    box((-.045, 0, 2.14), (1.08, 1.48, .151), 'ironrust', .052)
    box((.506, 0, 1.891), (.205, .49, .71), 'graphite', .072, (0, -.18, 0), taper=1.29)
    box((.605, 0, 1.96), (.141, .299, .491), 'lamp', .05, (0, -.18, 0), taper=1.19)
    for s, _ in SIDES:
        sweep(m, [((.397, 0, 1.852), .113), ((.315, s*.55, 2.12), .189),
                  ((-.18, s*.697, 2.292), .172), ((-.577, s*.523, 2.333), .037)], edge='horn')
        box((-.217, s*.533, 1.739), (.586, .186, .75), 'dusk', .065, (s*.24, .16, .18*s))
    m.part = 'Spine'
    sweep(m, [((-.135, 0, 2.039), .219), ((-.32, 0, 2.632), .179), ((-.312, 0, 3.247), .305),
              ((-.138, 0, 3.65), .293), ((.525, 0, 3.721), .226)], 'graphite', edge='dusk')
    for i in range(6):
        x, z = -.29-.104*sin(i*.687), 2.306+i*.265
        ball((x, 0, z), (.34, .343, .152), 'stone', (0, -.111*i, 0), detail=1)
        sweep(m, [((x, 0, z), .121), ((x-.282, 0, z+.086), .16),
                  ((x-.473-.072*i, 0, z+.226+.016*i*i), .014)], 'horn', .81, 'stone')
    ball((.149, 0, 3.142), (.473, .588, .626), 'basalt')
    ball((.474, 0, 3.137), (.218, .354, .463), 'coldwick')
    sweep(m, [((.537, 0, 2.589), .037), ((.732, 0, 3.151), .11), ((.63, 0, 3.522), .163)],
          'ironrust', .91, 'stone')
    for s, side in SIDES:
        shaft(m, (0, 0, 3.554), m.sockets['Arm'+side], .263)
        for i, (width, z) in enumerate(((.568, 2.742), (.72, 3.011), (.806, 3.304), (.916, 3.569))):
            sweep(m, [((-.435, s*.093, z+.061), .103), ((-.214, s*width, z+.032), .121),
                      ((.294, s*width, z-.118), .099), ((.631, s*.357, z-.178), .082),
                      ((.703-.048*abs(i-2), s*.097, z-.069), .042)], edge='horn')

    m.part = 'Head'
    # The skull leans forward between the shoulder arches, lit from the eye wells.
    ball((.727, 0, 3.856), (.491, .472, .537), 'stone', (0, .27, 0))
    box((1.029, 0, 3.706), (.343, .565, .389), 'stone', .102, (0, .23, 0), .91)
    box((.967, 0, 3.463), (.45, .574, .19), 'graphite', .064)
    box((.961, 0, 3.401), (.487, .59, .157), 'horn', .067, (0, -.161, 0))
    rod((1.194, 0, 3.6), (1.237, 0, 3.795), .086, 'basalt', .012, 5)
    for i in range(5):
        box((1.178, .093*(i-2), 3.513), (.115, .079, .206-.02*(i%2)), 'stone', .027)
    for s, _ in SIDES:
        ball((1.058, s*.243, 3.883), (.182, .211, .19), 'graphite', (0, .184, .49*s))
        ball((1.198, s*.283, 3.881), (.088, .135, .063), 'coldwick', (.39*s, .206, .443*s))
        rod((1.249, .029*s, 3.916), (.831, s*.516, 4.197), .092, 'stone', .156, 6)
        sweep(m, [((1.126, s*.199, 3.624), .073), ((.926, s*.416, 3.747), .115),
                  ((.57, s*.515, 3.835), .022)], edge='horn')
        sweep(m, [((.793, s*.309, 4.139), .181), ((.502, s*.48, 4.317), .143),
                  ((.333, s*.552, 4.692), .021)], 'basalt', edge='ironrust')
    rod((.82, 0, 4.143), (.564, 0, 4.83), .152, 'basalt', .012, 6)
    rod((1.019, 0, 4.074), (.641, 0, 4.601), .068, 'lamp', .022, 5)


def titan_arm(m, s, side):
    rod, ball, box = m.rod, m.ball, m.box
    shoulder, arm = m.sockets['Shoulder'+side], m.sockets['Arm'+side]
    elbow, fist = m.sockets['Bracer'+side], m.sockets['Fist'+side]
    m.part = 'Shoulder'+side
    # Inclined layered shells with large seat-colour inlays and independent ivory tines.
    for i in range(2):
        box((-.062, s*(1.393-.18*i), 3.378+.247*i), (1.177, .908, .43), 'basalt', .158,
            (-.361*s, -.1, -.127*s), .846)
    box((-.037, s*1.315, 3.838), (.88, .605, .147), 'lamp', .064, (-.361*s, -.1, -.127*s))
    for j in (-1, 1):
        sweep(m, [((.329*j, s*.715, 3.603), .163), ((.508*j, s*1.088, 3.924), .138),
                  ((.525*j, s*1.627, 3.686), .121), ((.391*j, s*1.903, 3.141), .026)],
              'stone', .79, 'horn')
    for j in range(3):
        x, y = -.491+.209*j, (.944+.277*j)*s
        sweep(m, [((x, y, 3.659), .138), ((x-.23, y+s*.145, 3.964), .182),
                  ((x-.531, y+s*.323, 4.601-.261*j), .016)], 'stone', edge='horn')
    ball(shoulder, (.305, .286, .29), 'ironrust', detail=1)
    m.part = 'Arm'+side
    ball(arm, (.42, .426, .453), 'dusk')
    shaft(m, arm, elbow, .301)
    sweep(m, [((.172, s*1.215, 3.367), .251), ((.243, s*1.392, 2.987), .235),
              ((.021, s*1.519, 2.228), .064)], 'basalt', .86, 'dusk')
    rod((.012, s*1.329, 2.726), (-.03, s*1.359, 2.537), .336, 'ironrust', .304, 8)
    m.part = 'Bracer'+side
    ball(elbow, (.404, .402, .385), 'basalt')
    rod(elbow, (-.718, s*1.669, 2.217), .238, 'stone', .018, 6)
    wrist = (.581, s*1.497, 1.045)
    for j in (-1, 1):
        shaft(m, (-.074, s*(1.392+.191*j), 1.874), (.657, s*(1.49+.181*j), 1.014), .179)
    rod((.307, s*1.475, 1.399), wrist, .454, 'basalt', .387, 8)
    rod((.352, s*1.475, 1.337), (.46, s*1.483, 1.204), .456, 'lamp', .428, 8)
    rod(wrist, (.675, s*1.5, .942), .426, 'ironrust', .401, 8)
    # Folded fingers encircle the stake. A clear thumb crosses the knuckle line.
    box(fist, (.832, .878, .8), 'basalt', .151, (.093*s, -.124, .07*s), .913)
    for j in range(4):
        y = s*(1.19+.2*j)
        x = .83-.041*abs(j-1)
        sweep(m, [((x-.233, y, .971), .104), ((x+.24, y, 1.114), .127),
                  ((x+.415, y, .913), .12), ((x+.398, y, .464), .121),
                  ((x+.147, y, .312), .096)], 'stone', edge='horn')
    sweep(m, [((.588, s*1.257, .935), .136), ((.657, s*1.031, .706), .152),
              ((1.069, s*1.008, .587), .138), ((1.275, s*1.159, .667), .091)], 'horn', edge='stone')


def titan_leg(m, s, side):
    rod, ball, box = m.rod, m.ball, m.box
    hip, knee = m.sockets['Thigh'+side], m.sockets['Boot'+side]
    ankle = (-.024, s*.674, .34)
    m.part = 'Thigh'+side
    ball(hip, (.318, .319, .347), 'graphite', detail=1)
    shaft(m, hip, knee, .293)
    box((.125, s*.724, 1.586), (.533, .247, .757), 'basalt', .086, (s*.226, -.324, .101*s))
    m.part = 'Boot'+side
    ball(knee, (.306, .311, .293), 'dusk')
    shaft(m, knee, ankle, .219)
    sweep(m, [((.163, s*.686, .326), .115), ((.488, s*.672, .874), .227),
              ((.619, s*.66, 1.322), .041)], 'basalt', .91, 'ironrust')
    box((.041, s*.674, .211), (.914, .676, .422), 'basalt', .081, taper=.71)
    for j in (-1, 0, 1):
        sweep(m, [((.194, s*.674+j*.169, .317), .123), ((.445, s*.674+j*.21, .291), .147),
                  ((.849-abs(j)*.129, s*.674+j*.287, .068), .029)], 'stone', edge='horn')


def giant(m):
    m.sockets.update(FistL=(.87, 1.49, .68), FistR=m.sockets['Stake'],
                     Fist=m.sockets['Stake'], StakeTip=(2.31, -1.49, .68))
    m.colliders = [((0, 0, 2.02), (2.05, 2.92, 4.04))]
    titan_chest(m)
    for s, side in SIDES:
        titan_arm(m, s, side)
        titan_leg(m, s, side)
    m.part = 'Stake'
    sweep(m, [((-.57, -1.49, .68), .047), ((-.225, -1.49, .68), .153),
              ((1.299, -1.49, .68), .093), ((1.593, -1.49, .68), .221),
              (m.sockets['StakeTip'], .013)], 'horn', edge='stone', n=8)
    m.rod((1.4, -1.49, .68), (1.522, -1.49, .68), .186, 'ironrust', .218, 8)
    for j in range(3):
        a = tau*j/3
        for x, d, rad, mat in ((1.768, .368, .127, 'stone'), (.026, .257, .102, 'basalt')):
            m.rod((x, -1.49, .68), (x-.414, -1.49+cos(a)*d, .68+sin(a)*d), rad, mat, .014, 6)


def dragon_wing(m, s, side):
    rod, ball = m.rod, m.ball
    root, wrist = m.sockets['Wing'+side], m.sockets['Finger'+side]
    knuckle, tip = m.sockets['Tip'+side], m.sockets['WingTip'+side]
    elbow = (-.395, s*2.002, 2.746)
    m.part = 'Wing'+side
    shaft(m, root, elbow, .283)
    shaft(m, elbow, wrist, .196)
    shaft(m, (-.619, s*2.084, 2.739), (1.178, s*3.325, 3.219), .104, 'horn')
    ball(root, (.38, .371, .352), 'graphite')
    ball(elbow, (.332, .347, .307), 'basalt')
    rod((-.361, s*2.018, 2.893), (1.25, s*3.223, 3.412), .209, 'basalt', .186, 7)
    rod((-.27, s*2.066, 2.967), (1.116, s*3.153, 3.489), .17, 'lamp', .145, 7)
    # Two swept shoulder lances precede the open metacarpal arches.
    for j in range(2):
        sweep(m, [((-.279+j*.658, s*(2.047+.518*j), 2.857+.14*j), .18),
                  ((-.731+j*.636, s*(1.922+.584*j), 2.728+.236*j), .186),
                  ((-1.452+.236*j, s*(1.669+.812*j), 2.272+.18*j), .131),
                  ((-2.53-.701*j, s*(1.294+1.106*j), 1.652+.167*j), .023)], 'stone', .8, 'horn')
    m.part = 'Finger'+side
    ball(wrist, (.39, .371, .359), 'basalt')
    rod((1.201, s*3.201, 3.349), (1.547, s*3.324, 3.661), .214, 'ironrust', .187, 7)
    sweep(m, [(wrist, .203), ((1.818, s*3.431, 3.785), .183),
              ((1.946, s*3.964, 4.139), .015)], edge='horn')
    sweep(m, [(wrist, .218), ((1.094, s*4.264, 3.418), .168), (knuckle, .192)],
          'basalt', .91, 'dusk')
    sweep(m, [((1.44, s*3.173, 3.396), .138), ((1.196, s*4.318, 3.559), .14),
              ((.46, s*5.279, 3.074), .117)], 'stone', edge='horn')
    # Independent finger bones leave clean wedges of sky between the trailing blades.
    for j, (x, y, z, endx, endy) in enumerate(((-.198, 3.143, 2.85, -3.796, 3.404),
                                               (.076, 3.867, 3.018, -3.603, 4.605),
                                               (.263, 4.552, 3.177, -3.259, 5.695))):
        base = Vector(wrist if j != 2 else (1.065, s*4.225, 3.368))
        a, b = Vector((x, s*y, z)), Vector((endx, s*endy, 1.412+.117*j))
        mid = a.lerp(b, .456)+Vector((.104, s*.247, .214))
        sweep(m, [(base, .151), (a, .114), (mid, .186), (mid.lerp(b, .278), .134),
                  (b, .014)], 'stone', .81, 'horn')
        sweep(m, [(a, .107), (mid, .142), (mid+Vector((-.819, -s*.472, -.53)), .014)],
              'basalt', edge='dusk')
        rod(mid, mid+Vector((-.51, s*.153, .346)), .128, 'horn', .016, 5)
    m.part = 'Tip'+side
    ball(knuckle, (.224, .235, .241), 'ironrust')
    sweep(m, [(knuckle, .226), ((.047, s*6.193, 2.805), .153),
              ((-.887, s*6.985, 2.417), .164), (tip, .025)], edge='horn')
    sweep(m, [(knuckle, .144), ((-.881, s*5.953, 2.579), .161),
              ((-2.831, s*6.511, 1.559), .014)], edge='horn')
    for j in range(3):
        x, y = .407-.361*j, 5.243+.618*j
        sweep(m, [((x, s*y, 3.009-.218*j), .143), ((x+.107, s*(y+.46), 3.245-.219*j), .11),
                  ((x-.117, s*(y+.767), 3.389-.248*j), .013)], 'basalt', edge='stone')


def vertebrae(m, name, a, b, radius, end, count):
    """Linked vertebrae with swept neural spines and split transverse processes."""
    m.part = name
    a, b = Vector(a), Vector(b)
    m.rod(a, b, radius*.62, 'graphite', end*.64, 7)
    for i in range(count):
        f = i/count
        c, d = a.lerp(b, f), a.lerp(b, f+.94/count)
        r = radius*(1-f)+end*f
        sweep(m, [(c, r), (c.lerp(d, .38), r*1.19), (d, r*.686)], 'stone', edge='horn')
        p = c.lerp(d, .44)
        m.rod(p, p+Vector((-r*1.73, 0, r*2.411)), r*.698, 'stone', r*.053, 6)
        for s, _ in SIDES:
            m.rod(p, p+Vector((-r*1.261, s*r*1.81, .451*r)), r*.608, 'horn', r*.09, 5)


def dragon_chest(m):
    rod, ball = m.rod, m.ball
    m.part = 'Body'
    sweep(m, [((1.307, 0, 2.291), .24), ((.829, 0, 2.599), .244),
              ((-.748, 0, 2.588), .221), ((-1.593, 0, 1.916), .28)], 'graphite', edge='dusk')
    for i in range(7):
        x, z = .984-.353*i, 2.517-.056*max(0, i-3)**2
        ball((x, 0, z), (.235, .346, .261), 'basalt', detail=1)
        rod((x, 0, z+.071), (x-.335, 0, z+.732-.053*i), .15, 'stone', .019, 6)
    for s, side in SIDES:
        rod((.968, 0, 2.457), m.sockets['Wing'+side], .258, 'basalt', .243, 7)
        rod((1.027, 0, 2.617), (.573, s*.807, 2.646), .134, 'lamp', .139, 6)
        # Paired folded talons hang below the pelvis. Only the toes reach the model base.
        hip, knee = (-1.277, s*.316, 2.122), (-.969, s*.889, 1.226)
        ankle = (-2.043, s*.771, .675)
        shaft(m, hip, knee, .204)
        shaft(m, knee, ankle, .157)
        ball(hip, (.406, .359, .368), 'basalt')
        ball(knee, (.236, .256, .246), 'ironrust', detail=1)
        rod(knee, (-.644, s*1.118, 1.296), .158, 'horn', .019, 5)
        rod(ankle, (-2.359, s*.802, .804), .151, 'basalt', .024, 6)
        for i in (-1, 0, 1):
            sweep(m, [(ankle, .092), ((-1.996, s*(.771+i*.106), .366), .09),
                      ((-1.772, s*(.771+i*.196), .121), .113),
                      ((-1.439+abs(i)*.18, s*(.771+i*.227), .016+.081*abs(i)), .013)],
                  'stone', edge='horn')
    for front, suffix in enumerate(('Back', 'Front')):
        m.part = 'Rib'+suffix
        for j in range(3):
            x = -1.137+.402*j+front*1.206
            z, w = 2.559-.209*x*x, 1.067-.312*x*x+.126*x
            for s, _ in SIDES:
                sweep(m, [((x, 0, z), .134), ((x-.065, s*w*.759, z-.121), .111),
                          ((x-.169, s*w, z-.563), .114), ((x-.104, s*w*.741, z-1.062), .084),
                          ((x+.226, s*.071, z-1.336+.23*x*x), .031)], edge='horn')
        m.part = 'Fire'+suffix
        x, _, z = m.sockets[m.part]
        ball((x, 0, z), (.591, .238, .285), 'coldwick')
        for s, _ in SIDES:
            rod((x+.285, 0, z), (x-.472, s*.327, z+.171), .17, 'coldwick', .021, 5)


def dragon_head(m):
    rod, ball = m.rod, m.ball
    neck = m.sockets['Neck']
    vertebrae(m, 'Neck', neck, (2.075, 0, 2.989), .319, .247, 3)
    vertebrae(m, 'Neck', (2.075, 0, 2.989), m.sockets['Head'], .247, .299, 3)
    for s, _ in SIDES:
        sweep(m, [((1.106, .211*s, 2.286), .097), ((2.127, .22*s, 2.723), .115),
                  ((2.947, .23*s, 2.652), .137)], 'coldwick')
    m.part = 'Head'
    # Elongated fenestrated skull. The crown and two swept horns frame the flame axis.
    ball((3.351, 0, 2.838), (.611, .536, .505), 'stone', (0, .241, 0))
    sweep(m, [((3.266, 0, 2.889), .36), ((3.848, 0, 2.693), .276),
              ((4.322, 0, 2.536), .141), ((4.671, 0, 2.379), .233),
              ((4.724, 0, 2.184), .053)], 'stone', .907, 'horn', 8)
    rod((3.927, 0, 2.827), (3.189, 0, 3.822), .182, 'basalt', .018, 6)
    rod((3.974, 0, 2.79), (3.382, 0, 3.581), .128, 'ironrust', .022, 6)
    for s, _ in SIDES:
        sweep(m, [((3.456, s*.243, 3.095), .276), ((2.934, s*.648, 3.367), .206),
                  ((2.352, s*.748, 3.425), .145), ((1.856, s*.691, 3.941), .018)],
              'stone', .923, 'horn')
        rod((2.966, s*.651, 3.395), (2.237, s*1.012, 3.854), .155, 'basalt', .018, 6)
        ball((3.633, s*.411, 2.872), (.311, .192, .224), 'graphite', (0, .292, -.454*s))
        ball((3.701, s*.544, 2.873), (.218, .083, .09), 'coldwick', (0, .34, -.41*s))
        rod((3.986, s*.238, 2.885), (3.096, s*.763, 3.279), .138, 'stone', .162, 7)
        rod((3.435, s*.386, 2.628), (2.708, s*.942, 2.527), .193, 'stone', .015, 6)
        sweep(m, [((2.446, s*.781, 2.921), .026), ((3.283, s*.541, 2.628), .211),
                  ((3.761, s*.354, 2.481), .156), ((4.283, s*.29, 2.377), .082),
                  ((4.653, s*.141, 2.394), .124)], 'stone', edge='horn')
        rod((4.53, s*.146, 2.39), (4.253, s*.293, 2.76), .112, 'horn', .013, 6)
        for i in range(5):
            x, y, z = 3.751+.193*i, s*(.361-.041*i), 2.481-.041*i
            rod((x, y, z), (x-.044, y, z-.233-.152*(i in (1, 4))), .083, 'stone', .009, 5)
    m.part = 'Jaw'
    ball(m.sockets['Jaw'], (.307, .316, .274), 'basalt')
    for s, _ in SIDES:
        sweep(m, [((3.289, s*.401, 2.657), .126), ((3.439, s*.361, 2.296), .139),
                  ((3.98, s*.284, 1.933), .116), ((4.533, s*.147, 1.779), .093),
                  ((4.679, s*.023, 1.813), .072)], 'stone', edge='horn')
        rod((3.559, s*.267, 2.241), (3.235, s*.431, 1.691), .116, 'horn', .012, 5)
        for i in range(4):
            x, y, z = 3.913+.167*i, s*(.294-.041*i), 1.973-.055*i
            rod((x, y, z), (x+.059, y, z+.211), .058, 'stone', .009, 5)


def dragon(m):
    m.sockets.update(Mouth=(4.7, 0, 2.11), TailEnd=(-6.49, 0, 1.51),
                     WingTipL=(-1.89, 7.07, 1.86), WingTipR=(-1.89, -7.07, 1.86))
    m.colliders = [((0, 0, 2.05), (3.96, 2.07, 2.14))]
    dragon_chest(m)
    dragon_head(m)
    for s, side in SIDES:
        dragon_wing(m, s, side)
    for i, name in enumerate(('Tail', 'TailMid', 'TailTip')):
        to = ('TailMid', 'TailTip', 'TailEnd')[i]
        vertebrae(m, name, m.sockets[name], m.sockets[to], .29-.07*i, .22-.07*i, 4)
    for s, _ in SIDES:
        sweep(m, [((-5.133, 0, 1.19), .105), ((-5.541, s*.43, 1.197), .122),
                  ((-5.987, s*.414, 1.253), .151), ((-6.49, 0, 1.51), .019)], 'basalt', edge='stone')
        m.rod((-5.712, s*.419, 1.25), (-6.261, s*.621, 1.323), .102, 'horn', .016, 6)


def character(kind):
    m = Model(f'NGT_U{kind}_Mesh')
    m.sockets = pivots(kind == 14)
    if kind == 14:
        giant(m)
    else:
        dragon(m)
    assert set(m.parts) == set(pivots(kind == 14))
    return m


def sockets_for(m, kind):
    local = dict(Body=m.sockets)
    if kind == 14:
        local.update(Spine=('Head', 'ShoulderL', 'ShoulderR', 'ArmL', 'ArmR'),
                     BracerL=('FistL',), BracerR=('FistR', 'Fist', 'Stake'), Stake=('StakeTip',))
        for _, side in SIDES:
            local['Thigh'+side] = ('Boot'+side,)
            local['Arm'+side] = ('Bracer'+side,)
    else:
        local.update(Neck=('Head',), Head=('Jaw', 'Mouth'), Tail=('TailMid',), TailMid=('TailTip',),
                     TailTip=('TailEnd',), RibBack=('FireBack',), RibFront=('FireFront',))
        for _, side in SIDES:
            local['Wing'+side] = ('Finger'+side,)
            local['Finger'+side] = ('Tip'+side,)
            local['Tip'+side] = ('WingTip'+side,)
    return local


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    for kind in (14, 15):
        unit = f'NGT_U{kind}'
        entry = export_realm.export('Civilizations/EternalNight', lambda: character(kind))
        model = character(kind)
        bind = pivots(kind == 14)
        local = sockets_for(model, kind)
        for name, pivot in bind.items():
            export_realm.reset()
            sockets = {key: model.sockets[key] for key in local.get(name, ())}
            export_piece(model, name, [name], pivot, FOLDER, unit+'_', sockets)
        entry.update(Pivots=bind, Palette=NIGHT)
        (export_realm.OUT/(unit+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
