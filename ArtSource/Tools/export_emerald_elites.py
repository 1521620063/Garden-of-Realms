"""Emerald late units. Blender metres, forward +X, left +Y."""
from pathlib import Path
from math import sin, cos, tau
import json
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_elf_scout import elf_scout
from export_emerald_mounts import feather
from realm_geometry import Model

FOLDERS = {12: 'LeafHunter', 13: 'ForestPriest', 14: 'AncientMammoth', 15: 'WorldTree'}
SOCKETS = {'Arrow': 'Bow', 'StaffTip': 'Staff', 'Paw': 'ForeFootL',
           'Tusk': 'Head', 'Hand_R': 'HandR', 'Canopy': 'Crown'}
SIDES = (('L', 1), ('R', -1))


def branch(m, points, radii, color, n=8):
    for a, b, r, t in zip(points, points[1:], radii, radii[1:]):
        m.rod(a, b, r, color, t, n)


def hunter(m, bind):
    grip, nock = (.58, .24, 1.49), (.27, .24, 1.49)
    bind.update(Bow=grip, Arrow=grip, StringA=nock, StringB=nock)
    m.sockets['Arrow'] = grip
    m.part = 'Head'
    m.ball((-.1, 0, 2.127), (.391, .343, .421), 'moss')
    m.rod((.14, 0, 2.264), (-.387, 0, 2.466), .222, 'leaf', .045, 9)
    m.ball((.247, 0, 1.984), (.12, .231, .084), 'earth')
    for side, s in SIDES:
        m.part = 'Cape'+side
        bind[m.part] = (-.102, .287*s, 1.729)
        for i in range(6):
            a = (.079-.063*i, (.246-.034*i)*s, 1.747+.026*i)
            b = (-.258-.155*i, (.756-.054*i)*s, 1.25-.092*i)
            feather(m, a, b, .212, ('bud', 'leaf', 'moss')[i%3], 'gold' if i%2 == 0 else 'bud')
        m.part = 'Bow'
        tip = (.27, .24+.81*s, 1.49)
        branch(m, [grip, (.616, .24+.34*s, 1.49), (.492, .24+.646*s, 1.49), tip],
               [.068, .074, .056, .032], 'bark')
        m.ball((.513, .24+.614*s, 1.49), (.111, .127, .073), 'gold')
        m.part = 'StringA' if s == 1 else 'StringB'
        m.rod(nock, tip, .016, 'white', n=6)
    m.part = 'Arrow'
    m.rod(nock, (1.04, .24, 1.49), .036, 'wood', n=6)
    m.rod((1., .24, 1.49), (1.314, .24, 1.49), .123, 'steel', .008, 6)
    return grip, nock


def priest(m, bind):
    grip, tip = (.52, -.42, 1.51), (.72, -.42, 3.34)
    bind.update(Staff=grip, Pod=tip)
    m.sockets['StaffTip'] = tip
    m.part = 'Body'
    m.rod((0, 0, .53), (0, 0, 1.32), .474, 'white', .236, 10)
    m.rod((0, 0, .55), (0, 0, .645), .49, 'gold', .447, 10)
    m.part = 'Head'
    m.ball((-.114, 0, 2.213), (.324, .295, .338), 'white')
    m.rod((0, 0, 2.28), (0, 0, 2.594), .251, 'gold', .107, 7)
    for side, s in SIDES:
        m.part = 'Head'
        feather(m, (.063, .164*s, 2.28), (-.398, .544*s, 2.65), .139, 'mint', 'gold')
        m.part = 'Vine'+side
        bind[m.part] = (-.173, .311*s, 1.765)
        pts = [(-.173-.08*j, (.311+.127*sin(j*1.1))*s, 1.765-.192*j) for j in range(9)]
        branch(m, pts, [.055]*9, 'moss', 6)
        for j in (2, 4, 7):
            feather(m, pts[j], Vector(pts[j])+Vector((-.194, .184*s, -.167)), .115, 'bud')
    m.part = 'Staff'
    fork = (.626, -.42, 2.584)
    branch(m, [(.353, -.42, .099), grip, fork], [.056, .072, .104], 'wood')
    for s in (-1, 1):
        branch(m, [fork, (.687, -.42+.373*s, 2.948), (.72, -.42+.433*s, 3.413),
                   (.774, -.42+.287*s, 3.712)], [.119, .098, .071, .012], 'bark')
        feather(m, (.68, -.42+s*.364, 2.96), (.75, -.42+s*.737, 3.212), .127, 'leaf', 'gold')
    m.rod(fork, tip, .062, 'gold', .039, 7)
    m.part = 'Pod'
    m.ball(tip, (.227, .22, .334), 'amber')
    for j in range(5):
        a = j*tau/5
        m.rod((.71, -.42, 3.), (.72+.227*cos(a), -.42+.227*sin(a), 3.371), .094, 'mint', .013, 6)
    return (.44, .147, 1.61), grip


def humanoid(m, bind, kind):
    scout = elf_scout()
    m.colliders = scout.colliders
    bind.update(Body=(0, 0, 1.11), Head=(.03, 0, 1.86))
    for key in ('Head', 'ThighL', 'Thigh', 'BootL', 'Boot'):
        m.parts[key+'R' if key in ('Thigh', 'Boot') else key] = scout.parts[key]
    m.part = 'Body'
    m.rod((0, 0, .946), (0, 0, 1.309), .325, 'hide', .246)
    m.rod((0, 0, 1.282), (0, 0, 1.856), .235, 'moss', .34)
    m.rod((0, 0, 1.659), (0, 0, 1.849), .499, 'leaf', .275)
    for side, s in SIDES:
        m.ball((.046, .343*s, 1.715), (.215, .164, .178), 'lamp')
        bind['Thigh'+side] = (0, .165*s, 1.11)
        bind['Boot'+side] = (.065, .165*s, .6)
    hands = hunter(m, bind) if kind == 12 else priest(m, bind)
    for (side, s), palm in zip(SIDES, hands):
        shoulder = (0, s*.32, 1.71)
        elbow = (.27, s*.41, 1.382)
        m.part = 'Arm'+side
        bind[m.part] = shoulder
        m.rod(shoulder, elbow, .138, 'leaf', .119, 8)
        m.part = 'Bracer'+side
        bind[m.part] = elbow
        m.rod(elbow, palm, .129, 'bark', .089, 8)
        m.rod(Vector(elbow).lerp(Vector(palm), .61), Vector(elbow).lerp(Vector(palm), .76), .119, 'gold', .114, 7)
        m.ball(palm, (.106, .098, .106), 'horn')


def mammoth(m, bind):
    ball, rod = m.ball, m.rod
    bind.update(Body=(0, 0, 2.45), Head=(1.51, 0, 2.82), Trunk=(2.57, 0, 2.25), TrunkTip=(2.941, 0, 1.091))
    m.sockets.update(Tusk=(2.44, 0, 2.13), Paw=(1.43, .68, 0))
    m.colliders = [((.2, 0, 1.794), (3.81, 2.199, 3.588))]
    ball((-.26, 0, 2.532), (2.081, 1.261, 1.456), 'earth', detail=3)
    ball((.662, 0, 2.802), (1.319, 1.382, 1.412), 'hide', detail=3)
    for side, s in SIDES:
        m.part = 'Body'
        for i in range(7):
            x = -1.735+i*.464
            rod((x, 1.057*s, 2.936), (x-.21, 1.083*s, 1.487-.27*sin(i)), .286, 'hide' if i%2 else 'bark', .048, 7)
        for j in range(3):
            ball((.72-.489*j, 1.101*s, 3.156), (.599, .281, .666), ('moss', 'leaf', 'gold')[j], (s*.412, -.213, 0))
        ball((.155, 1.28*s, 3.33), (.437, .198, .351), 'lamp')
        rod((-.694, .842*s, 3.586), (.64, .78*s, 3.998), .097, 'gold', .083, 8)
        for fore in (True, False):
            x = 1.21 if fore else -1.25
            y = .68*s
            leg = 'Fore' if fore else 'Hind'
            m.part = leg+side
            hip = (x, y, 2.377)
            knee = (x, y, 1.18)
            bind[m.part] = hip
            rod(hip, knee, .535, 'hide', .375)
            ball(hip, (.609, .568, .771), 'earth')
            m.part = leg+'Foot'+side
            bind[m.part] = knee
            rod(knee, (x+.04, y, .18), .392, 'hide', .441)
            rod((x, y, .527), (x, y, .717), .459, 'gold', .433)
            m.box((x+.064, y, .212), (.941, .871, .424), 'earth', .143, taper=.873)
            for j in (-1, 0, 1):
                ball((x+.476, y+j*.249, .131), (.146, .137, .13), 'horn')
        m.part = 'Ear'+side
        bind[m.part] = (1.65, .665*s, 3.021)
        ball((1.387, 1.172*s, 2.798), (.319, .859, .951), 'bark', (.247*s, 0, .432*s))
        ball((1.612, 1.251*s, 2.79), (.204, .591, .669), 'hide', (.247*s, 0, .432*s))
        m.part = 'Tusk'+side
        bind[m.part] = (2.354, .46*s, 2.107)
        arc = [bind[m.part], (2.881, .745*s, 1.663), (3.396, 1.164*s, 1.491),
               (3.877, 1.331*s, 1.627), (4.161, 1.266*s, 2.031), (4.281, .998*s, 2.685)]
        branch(m, arc, [.249, .237, .191, .146, .097, .014], 'white', 10)
        rod(arc[0], Vector(arc[0]).lerp(Vector(arc[1]), .663), .297, 'gold', .273, 10)
    m.part = 'Head'
    ball((1.944, 0, 2.824), (.996, 1.039, 1.179), 'hide', detail=3)
    ball((2.31, 0, 3.384), (.566, .899, .552), 'earth')
    for s in (-1, 1):
        ball((2.621, .601*s, 2.831), (.151, .106, .13), 'graphite')
        ball((2.737, .62*s, 2.854), (.067, .064, .061), 'amber')
        rod((2.869, .133*s, 3.09), (2.447, .851*s, 3.291), .111, 'gold', .065, 8)
    m.part = 'Trunk'
    branch(m, [(2.641, 0, 2.839), bind['Trunk'], (2.891, 0, 1.808), bind['TrunkTip']],
           [.323, .437, .297, .221], 'bark', 10)
    m.part = 'TrunkTip'
    branch(m, [bind['TrunkTip'], (3.187, 0, .636), (3.551, 0, .653), (3.712, 0, .935)],
           [.221, .191, .17, .147], 'bark', 10)
    ball((3.714, 0, .944), (.128, .141, .056), 'earth')


def canopy(m, center, sizes):
    x, y, z = center
    a, b, c = sizes
    m.ball(center, sizes, 'moss')
    for j in range(7):
        angle = tau*j/7
        p = (x+.644*a*cos(angle), y+.643*b*sin(angle), z+c*(.21+.114*sin(j*3)))
        m.ball(p, (.544*a, .572*b, .646*c), ('leaf', 'bud', 'leaf')[j%3])
    m.ball((x-.143*a, y, z+.645*c), (.732*a, .706*b, .642*c), 'bud')


def tree(m, bind):
    rod, ball = m.rod, m.ball
    bind.update(Body=(0, 0, 2.29), Head=(.44, 0, 4.454), Crown=(0, 0, 5.45), Seed=(1.57, -2.46, 1.45))
    m.colliders = [((0, 0, 2.778), (2.641, 3.007, 5.556))]
    m.sockets.update(Hand_R=bind['Seed'], Canopy=(0, 0, 6.9))
    branch(m, [(0, 0, 1.756), (-.237, 0, 3.494), (.08, 0, 5.61)], [1.094, .824, 1.109], 'bark', 10)
    for j in range(8):
        a = tau*j/8
        branch(m, [(.878*cos(a), .871*sin(a), 1.524), (.71*cos(a)-.139, .754*sin(a), 3.55),
                   (.949*cos(a), .949*sin(a), 5.375)], [.221, .171, .314], 'wood' if j%2 else 'earth', 7)
    for side, s in SIDES:
        m.part = 'Body'
        rod((-.132, .577*s, 4.255), (0, 1.593*s, 4.651), .608, 'bark', .532, 9)
        ball((.437, 1.354*s, 4.762), (.439, .487, .339), 'lamp')
        m.part = 'Root'+side
        bind[m.part] = (0, .621*s, 2.162)
        branch(m, [bind[m.part], (-.281, 1.023*s, 1.047), (.092, .861*s, .325)], [.572, .481, .61], 'earth')
        m.box((.116, .861*s, .239), (1.489, 1.223, .478), 'bark', .193, taper=.742)
        for j in range(-2, 3):
            branch(m, [(-.163, .86*s, .611), (.706, .856*s+.267*j, .255),
                       (1.21-abs(j)*.116, .844*s+.31*j, .091)], [.224, .159, .047], 'wood', 7)
        m.part = 'Arm'+side
        bind[m.part] = (0, 1.443*s, 4.538)
        elbow = (-.447, 2.416*s, 3.247)
        wrist = (1.02, 2.46*s, 1.86)
        branch(m, [bind[m.part], elbow, wrist], [.601, .502, .351], 'wood', 9)
        ball(elbow, (.656, .724, .601), 'moss')
        for j in range(3):
            p = (-.273+.342*j, (2.713-.029*j)*s, 3.318-.329*j)
            rod(p, (p[0]-.61, p[1]+.882*s, p[2]+.32), .263, 'bark', .034, 7)
            ball(p, (.54, .412, .391), 'leaf')
        m.part = 'Hand'+side
        bind[m.part] = wrist
        ball((1.19, 2.46*s, 1.427), (.48, .494, .651), 'bark', (0, -.31, 0))
        for j in (-1, 0, 1):
            branch(m, [(1.36, 2.46*s+.254*j, 1.262), (1.733, 2.46*s+.276*j, .911),
                       (2.039, 2.46*s+.223*j, 1.254)], [.172, .151, .051], 'wood')
        m.part = 'Bough'+side
        bind[m.part] = (0, s*.58, 5.143)
        rod(bind[m.part], (-.267, 1.808*s, 5.951), .379, 'wood', .221, 9)
        canopy(m, (-.326, 1.788*s, 6.102+.165*s), (1.479, 1.141, .821))
    m.part = 'Crown'
    rod(bind['Crown'], (0, 0, 6.94), .68, 'bark', .33, 9)
    canopy(m, (0, 0, 6.814), (1.881, 1.627, 1.093))
    m.part = 'Head'
    ball((.773, 0, 4.512), (.657, .818, .899), 'earth')
    for s in (-1, 1):
        rod((1.407, .119*s, 4.53), (1.301, .533*s, 4.738), .091, 'amber', .077, 6)
        rod((1.475, .054*s, 4.796), (1.087, .884*s, 5.016), .141, 'moss', .221, 8)
        rod((1.081, .404*s, 4.371), (1.288, .318*s, 3.465), .262, 'leaf', .043, 8)
    ball((1.431, 0, 4.339), (.171, .152, .294), 'wood')
    m.part = 'Seed'
    ball(bind['Seed'], (.411, .422, .493), 'amber')
    for j in range(5):
        a = tau*j/5
        rod((1.57, -2.46, 1.027), (1.57+.389*cos(a), -2.46+.388*sin(a), 1.611), .166, 'bud', .028, 7)


def elite(kind):
    model = Model(f'EMR_U{kind}_Mesh')
    bind = {}
    if kind < 14:
        humanoid(model, bind, kind)
    elif kind == 14:
        mammoth(model, bind)
    else:
        tree(model, bind)
    assert set(model.parts) == set(bind)
    return model, bind


if __name__ == '__main__':
    root = export_realm.OUT
    for kind, folder in FOLDERS.items():
        export_realm.OUT = root/folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Emerald', lambda: elite(kind)[0])
        model, bind = elite(kind)
        for name, pivot in bind.items():
            export_realm.reset()
            sockets = {key: point for key, point in model.sockets.items() if SOCKETS[key] == name}
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'), sockets)
        entry.update(Pivots=bind)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
