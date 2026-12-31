"""EMR_U07, U10 and U11. Joint locations in metres, Blender +X forward."""
from pathlib import Path
import json
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, prism

FOLDERS = {7: 'OrcRider', 10: 'EagleKnight', 11: 'ThunderEagle'}


def feather(m, start, tip, width, color, band=None):
    a, b = Vector(start), Vector(tip)
    side = Vector((0, 0, 1)).cross(b-a).normalized() * width
    normal = (b-a).cross(side).normalized() * .078
    rings = [(0, .32), (.32, 1), (.75, .73), (1, .025)]
    pts = [a.lerp(b, t)+r*(side*x+normal*y) for t, r in rings
           for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1))]
    m.add(pts, prism(4, 4), color)
    if band:
        m.rod(a.lerp(b, .22)+normal, a.lerp(b, .79)+normal*.68, .035, band, .012, 5)


def horse(m, joints):
    ball, rod = m.ball, m.rod
    joints.update(Body=(0, 0, 1.28), Head=(.89, 0, 1.52), Tail=(-1.1, 0, 1.47))
    m.colliders = [((0, 0, 1.24), (2.38, 1.14, 2.48))]
    ball((0, 0, 1.27), (1.29, .55, .56), 'hide', detail=3)
    ball((.68, 0, 1.4), (.56, .64, .63), 'earth')
    ball((-.81, 0, 1.28), (.58, .58, .61), 'hide')
    for s, side in ((1, 'L'), (-1, 'R')):
        m.part = 'Body'
        for j in range(3):
            ball((.88-.16*j, s*.54, 1.52-.095*j), (.246, .149, .465), ('gold', 'leaf', 'moss')[j],
                 (s*.21, -.454, 0))
        ball((-.84, s*.49, 1.51), (.42, .13, .32), 'lamp')
        rod((-.33, s*.54, 1.57), (-.29, s*.47, .99), .058, 'gold', n=6)
        for front in (True, False):
            leg = ('Fore' if front else 'Hind')+side
            x = .78 if front else -.84
            hip = (x, s*.36, 1.29)
            knee = (x+(.04 if front else -.17), s*.405, .657)
            ankle = (x+(-.07 if front else .12), s*.405, .2)
            joints[leg], joints[leg+'Shin'], joints[leg+'Hoof'] = hip, knee, ankle
            m.part = leg
            rod(hip, knee, .225 if front else .28, 'hide', .119, 8)
            ball(knee, (.141, .14, .17), 'earth')
            m.part = leg+'Shin'
            rod(knee, ankle, .115, 'bark', .087, 8)
            rod(Vector(ankle).lerp(Vector(knee), .1), Vector(ankle).lerp(Vector(knee), .35), .128, 'horn', .114, 8)
            m.part = leg+'Hoof'
            m.box((ankle[0]+.045, ankle[1], .111), (.365, .249, .222), 'graphite', .04, taper=.69)
    m.part = 'Head'
    rod((.74, 0, 1.43), (1.26, 0, 2.14), .424, 'hide', .267, 9)
    ball((1.389, 0, 2.05), (.483, .291, .333), 'hide', (0, .63, 0))
    ball((1.689, 0, 1.81), (.25, .247, .209), 'earth', (0, .64, 0))
    for j in range(5):
        ball((.69+.103*j, 0, 1.84+.124*j), (.241, .195, .152), 'graphite' if j%2 else 'moss', (0, .48, 0))
    for s in (-1, 1):
        rod((1.216, .143*s, 2.216), (1.116, .227*s, 2.646), .098, 'earth', .018, 6)
        ball((1.486, .251*s, 2.124), (.084, .05, .057), 'amber')
        rod((1.307, .29*s, 2.223), (1.73, .25*s, 1.837), .043, 'gold', n=6)
        rod((1.73, .25*s, 1.837), (.75, .296*s, 2.157), .024, 'wood', n=6)
    m.part = 'Tail'
    rod(joints['Tail'], (-1.635, 0, 1.18), .12, 'graphite', .19, 9)
    for j in (-1, 0, 1):
        rod((-1.57, j*.103, 1.22), (-2.054, j*.181, .68+.052*j), .127, 'earth' if j else 'graphite', .017, 7)


def rider(m, joints, orc):
    ball, rod = m.ball, m.rod
    hip = (-.12, 0, 1.81) if orc else (-.13, 0, 1.57)
    shoulder = (.23, -.34, 2.39) if orc else (.01, -.31, 2.24)
    hand = (.48, -.69, 2.15) if orc else (.36, -.68, 2.27)
    joints.update(Rider=hip, ThrowArm=shoulder, ReinArm=(shoulder[0], -shoulder[1], shoulder[2]), Spear=hand)
    m.sockets['Hand_R'] = hand
    m.part = 'Body'
    ball(hip, (.5, .58, .18), 'bark')
    m.part = 'Rider'
    x, _, z = shoulder
    skin = 'bud' if orc else 'horn'
    rod(hip, (x, 0, z), .26, 'moss', .37, 9)
    rod((x-.08, 0, z-.119), (x+.029, 0, z+.07), .424, 'leaf', .279, 10)
    h = x+.173 if orc else x+.059
    ball((h, 0, z+.28), (.271, .246, .291), skin)
    ball((h-.043, 0, z+.437), (.318, .29, .202), 'earth' if orc else 'white')
    rod((h, 0, z+.36), (h, 0, z+.43), .292, 'gold', n=10)
    if orc:
        ball((h+.177, 0, z+.19), (.173, .21, .132), 'bud')
    for s in (-1, 1):
        ball((h+.246, .09*s, z+.29), (.038, .051, .045), 'graphite', detail=1)
        rod((h, .187*s, z+.28), (h-.205, s*.433, z+.415), .096, skin, .011, 6)
        if orc:
            rod((h+.287, s*.135, z+.151), (h+.361, s*.143, z+.297), .051, 'white', .009, 6)
        else:
            feather(m, (h-.115, s*.12, z+.49), (h-.873, s*.242, z+.893), .117, 'mint', 'gold')
        knee = (.29, s*.611, hip[2]-.32)
        foot = (-.013, s*.642, hip[2]-.762)
        rod(hip, knee, .149, 'hide', .137, 7)
        rod(knee, foot, .127, 'bark', .096, 7)
        m.box((.052, s*.642, foot[2]), (.337, .186, .153), 'earth')
        ball((x-.03, s*.306, z), (.222, .201, .184), 'gold')
    for part in ('ReinArm', 'ThrowArm'):
        m.part = part
        a = joints[part]
        b = (x+.202, .48, z-.306) if part == 'ReinArm' else (x-.154, -.591, z-.286)
        c = ((.75, .29, 2.157) if orc else (.66, .273, 1.774)) if part == 'ReinArm' else hand
        rod(a, b, .145, 'leaf', .118, 8)
        rod(b, c, .113, skin, .089, 8)
        rod(Vector(b).lerp(Vector(c), .4), Vector(b).lerp(Vector(c), .84), .126, 'bark', .112, 7)
        ball(c, (.122, .108, .115), skin)
    m.part = 'Spear'
    axis = Vector((1., 0., .073 if orc else .221))
    def along(t):
        return Vector(hand)+axis*t
    rod(along(-1.06), along(2.133), .049, 'wood', n=8)
    for t in (-1.06, -.214, .214, 1.99):
        rod(along(t), along(t+.101), .075, 'gold', n=8)
    rod(along(2.069), along(2.251), .067, 'horn', .171, 5)
    rod(along(2.251), along(2.871), .171, 'white', .009, 5)
    for s in (-1, 1):
        feather(m, along(1.992), along(1.377)+Vector((0, s*.143, -.226)), .085, 'leaf', 'gold')


def eagle(m, joints, giant):
    ball, rod = m.ball, m.rod
    k = 1.32 if giant else 1.
    joints.update(Body=(0, 0, .96), Head=(.83*k, 0, 1.225), Tail=(-1.08*k, 0, .969), Claws=(.31, 0, .83))
    m.colliders = [((0, 0, 1.03), (2.53*k, 1.24*k, 1.56))]
    if giant:
        m.sockets['Claw'] = (.84, 0, .07)
    else:
        m.sockets['Shield'] = (0, 0, 1.63)
    ball((0, 0, 1.013), (1.51*k, .59*k, .587*k), 'moss' if giant else 'earth', detail=3)
    ball((.55*k, 0, 1.16), (.73*k, .638*k, .633*k), 'leaf' if giant else 'hide')
    for s in (-1, 1):
        ball((.61*k, .519*s*k, 1.495), (.53*k, .184*k, .205), 'lamp', (0, -.23, 0))
        for j in range(4):
            feather(m, (.56*k, .39*k*s, 1.55), (-(.51+.231*j)*k, (.55-.094*j)*k*s, 1.224), .19, 'leaf' if j%2 else 'bud')
    m.part = 'Head'
    ball((1.11*k, 0, 1.464), (.592*k, .415*k, .444*k), 'white')
    rod((1.398*k, 0, 1.456), (1.926*k, 0, 1.347), .204*k, 'gold', .11*k, 7)
    rod((1.921*k, 0, 1.36), (1.881*k, 0, 1.08), .118*k, 'wood', .014, 7)
    for s in (-1, 1):
        ball((1.432*k, s*.31*k, 1.562), (.112*k, .063*k, .082*k), 'graphite')
        ball((1.464*k, s*.352*k, 1.566), (.054*k, .044*k, .046*k), 'amber', detail=1)
        rod((1.519*k, s*.208*k, 1.593), (.956*k, s*.448*k, 1.926), .069*k, 'moss', .11*k, 7)
        for j in range(3):
            feather(m, (1.09*k, .231*s*k, 1.644), ((.52-.138*j)*k, (.46-.087*j)*s*k, 1.39+.204*j), .117, 'white')
    m.part = 'Tail'
    for j in range(-3, 4):
        feather(m, joints['Tail'], (-(2.71-abs(j)*.221)*k, j*.301*k, .934+.069*abs(j)), .243*k,
                ('earth', 'gold', 'moss', 'white')[abs(j)], 'horn')
    m.part = 'Claws'
    for s in (-1, 1):
        ankle = (.38, s*.245, .208)
        rod((.013, s*.26, .881), ankle, .151, 'gold', .093, 8)
        for j in (-1, 0, 1):
            point = (.747-.062*abs(j), s*.245+j*.152, .131)
            rod(ankle, point, .078, 'gold', .047, 6)
            rod(point, (point[0]+.112, point[1], .019), .058, 'graphite', .019, 6)
        m.box((.478, s*.245, .085), (.243, .16, .17), 'wood')
    for s, side in ((1, 'L'), (-1, 'R')):
        m.part = 'Wing'+side
        joint = (.22, s*.39*k, 1.341)
        wrist = (.61*k, s*1.74*k, 1.624)
        joints[m.part] = joint
        rod(joint, wrist, .311*k, 'moss', .214*k, 9)
        for j in range(7):
            t = j/6
            start = Vector(joint).lerp(Vector(wrist), t)
            end = ((-.99-.35*t)*k if giant else -.766-.165*t, s*(.651+1.32*t)*k, 1.02+.248*t)
            feather(m, start, end, .264*k, ('earth', 'leaf', 'moss')[j%3], 'bud')
        for j in range(5):
            t = .08+j*.205
            root = Vector(joint).lerp(Vector(wrist), t)+Vector((.088*k, 0, (.28-.089*t)*k))
            edge = root+Vector((-.712*k, s*(.34+.117*t)*k, -.168))
            feather(m, root, edge, .269*k, ('bud', 'leaf', 'moss')[j%3], 'gold')
        rod(Vector(joint)+Vector((.293*k, 0, .092)), Vector(wrist)+Vector((.198*k, 0, .082)), .044*k, 'gold', .027*k, 7)
        m.part = 'Fan'+side
        joints[m.part] = wrist
        count = 10 if giant else 7
        for j in range(count):
            t = j/(count-1)
            start = Vector(wrist)+Vector((-.76*t, s*.121*t, -.184*t))
            tip = ((.725-2.451*t if giant else .133-1.336*t)*k,
                   s*(3.735-(1.45*t*t if giant else 1.17*t*t)-(.32 if giant and j%2 else 0))*k, 1.626-.312*t)
            color = ('mint', 'moss', 'leaf', 'white')[j%4] if giant else ('hide', 'earth', 'horn')[j%3]
            feather(m, start, tip, .22*k if giant else .179, color, 'gold' if giant else 'horn')
        ball(wrist, (.317*k, .354*k, .221*k), 'leaf')
        for j in range(4):
            root = Vector(wrist)+Vector((-.187*k*j, .081*s, .164-.037*j))
            tip = root+Vector(((.21-.163*j)*k, s*(.791-.055*j)*k, -.063))
            feather(m, root, tip, .17*k, 'white' if giant and j%2 == 0 else 'bud', 'gold')


def mount(kind):
    model = Model(f'EMR_U{kind:02d}_Mesh')
    joints = {}
    if kind == 7:
        horse(model, joints)
    else:
        eagle(model, joints, kind == 11)
    if kind != 11:
        rider(model, joints, kind == 7)
    assert set(model.parts) == set(joints)
    return model, joints


if __name__ == '__main__':
    root = export_realm.OUT
    for kind, folder in FOLDERS.items():
        export_realm.OUT = root/folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Emerald', lambda: mount(kind)[0])
        model, bind = mount(kind)
        for name, pivot in bind.items():
            export_realm.reset()
            sockets = {key: point for key, point in model.sockets.items()
                       if {'Hand_R': 'ThrowArm', 'Shield': 'Body', 'Claw': 'Claws'}[key] == name}
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'), sockets)
        entry.update(Pivots=bind)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
