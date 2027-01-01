"""Original BAY station, in metres. Run in a factory-startup Blender background job.

The existing BAY_Tile provides the walkable surface. Place the visual assembly at
UE (-10500, 0, 5) cm with zero rotation. Local Blender +Y maps to UE -Y.
The default camera looks along +X. The near roof is a separate removable piece.
"""
import json
from math import atan2, cos, pi, sin, tau
from pathlib import Path
import sys

from mathutils import Euler, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from bay_village_letters import NAMES
from bay_village_tags import lettering
from realm_geometry import Model, PALETTE, prism

FOLDER = 'BayStation'
PAINT = dict(bayBrick='AC5340', bayBrickLight='CE8058', bayTile='BE896B',
             bayRoof='297271', bayCopper='57A296', bayIron='344A53',
             bayCream='F0D19B', bayBrass='C69348', bayLeather='9B442C',
             bayLining='61352C', bayNewLeaf='AED462', bayGreen='479847')
PALETTE.update(PAINT)
PIVOTS = dict(Platform=(0, 0, 0), Colonnade=(0, 0, 0),
              NearRoof=(-3, 0, 5.2), FarRoof=(3, 0, 5.2),
              Benches=(3, 0, 0), Case=(3, 3, 0))
SEEDS = [(3+(.21 if i % 2 else -.21), 3.60-.2*i, .8) for i in range(7)]


def block(m, center, size, material, angle=0):
    # Plain masonry joints and rolled roof ribs use a single chart per flat face.
    x, y, z = [d*.5 for d in size]
    vertices = [(a*x, b*y, h) for h in (-z, z) for a, b in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    m.add(vertices, prism(4, 2), material, center, (0, 0, angle))


def paving(m):
    m.part = 'Platform'
    box = m.box
    # A thin overlay only within the roof footprint. The original 56 m deck stays intact.
    box((0, 0, .012), (8.995, 21, .024), 'bayTile', .009)
    for s in (-1, 1):
        for i in range(14):
            y = -9.75+1.5*i
            block(m, (s*3.217, y, .027), (1.654, 1.482, .014), 'bayBrickLight' if i % 3 else 'bayTile')
            block(m, (s*4.263, y, .028), (.454, 1.486, .023), 'stone')
            block(m, (s*2.255, y, .024), (.206, 1.48, .016), 'bayCream')
        for i in range(21):
            y = -10+i
            block(m, (s*1.061, y, .022), (2.101, .983, .011), 'stone' if i % 4 else 'bayCream')
        for t in (-1, 1):
            # Brass inlay follows the two banks, leaving the walking lane clear.
            for j in range(3):
                block(m, (s*(2.414+j*.19), t*10.241, .041), (.094, .456, .026), 'bayIron')


def colonnade(m):
    m.part = 'Colonnade'
    box, rod = m.box, m.rod
    for s in (-1, 1):
        x = 4.3*s
        for i in range(7):
            y = -9+3*i
            box((x, y, .162), (.514, .586, .298), 'bayIron', .036)
            for j in range(4):
                block(m, (x, y, .383+.167*j), (.428, .51, .159),
                      'bayBrick' if (i+j) % 3 else 'bayBrickLight')
            box((x, y, .987), (.494, .561, .156), 'stone', .031)
            rod((x, y, 1.029), (x, y, 4.611), .193, 'bayIron', .131, 8)
            rod((x, y, 1.046), (x, y, 1.307), .236, 'bayCopper', .179, 8)
            rod((x, y, 4.209), (x, y, 4.503), .169, 'bayCopper', .262, 8)
            for z in (1.329, 4.161):
                rod((x, y, z-.056), (x, y, z+.057), .191, 'bayBrass', n=8)
            box((x, y, 4.611), (.458, .531, .244), 'bayIron', .041)
            # The angled steel knees support the canopy from the outside of the lane.
            for t in (-1, 1):
                a = (x, y, 3.472)
                b = (x, y+.347*t, 3.927)
                c = (x, y+1.362*t, 4.684)
                rod(a, b, .113, 'bayIron', .078, 6)
                rod(b, c, .081, 'bayIron', .126, 6)
                rod((x, y+.476*t, 4.015), (x, y+.476*t, 4.602), .046, 'bayBrass', n=5)
            if (s, i) in ((-1, 1), (-1, 5), (1, 0), (1, 4)):
                # Young creepers follow the ironwork, well clear of the entrance.
                starts = [(x+.193*s*cos(.82*j), y+.206*sin(.82*j), .914+j*.216)
                          for j in range(13)]
                for j, (a, b) in enumerate(zip(starts, starts[1:])):
                    rod(a, b, .024, 'moss', .019, 5)
                    leaf(m, a, .83*j+(pi if s < 0 else 0), .253, -.132, .106,
                         'leaf' if j % 2 else 'bud')
            if i % 3 == 0:
                # Warm, steady platform lamps sit on the columns, clear of the two entrances.
                u = x-.419*s
                rod((x, y, 3.451), (u, y, 3.451), .058, 'bayIron', n=6)
                rod((u, y, 3.416), (u, y, 3.528), .251, 'bayBrass', .082, 8)
                rod((u, y, 3.108), (u, y, 3.427), .128, 'amber', .177, 8)
                rod((u, y, 2.991), (u, y, 3.126), .032, 'bayIron', .183, 8)
        box((x, 0, 4.657), (.314, 20.997, .226), 'bayIron', .047)
        for i in range(6):
            y = -7.5+3*i
            for z in (.292, 1.166):
                block(m, (x, y, z), (.139, 2.807, .144), 'bayIron')
            block(m, (x, y, 1.257), (.176, 2.769, .054), 'bayBrass')
            for t in (-1, 1):
                rod((x, y-1.322, .716+t*.372), (x, y+1.322, .716-t*.372),
                    .055, 'bayCopper', n=5)


def canopy(m, s):
    m.part = 'NearRoof' if s < 0 else 'FarRoof'
    box, rod = m.box, m.rod
    # A shallow, folded copper roof with a raised rolled edge and a cream fascia.
    profile = [(1.2, 4.971), (1.296, 5.094), (2.489, 5.444), (3.228, 5.487),
               (4.601, 5.111), (4.8, 4.994)]
    for j, ((x0, z0), (x1, z1)) in enumerate(zip(profile, profile[1:])):
        angle = -s*atan2(z1-z0, x1-x0)
        width = ((x1-x0)**2+(z1-z0)**2)**.5
        mid = s*(x0+x1)*.5
        z = (z0+z1)*.5
        box((mid, 0, z-.104), (width+.064, 20.941, .219),
            'bayRoof' if j in (1, 3) else 'bayCopper', .039, (0, angle, 0))
        for t in (-1, 1):
            box((mid, t*10.378, z-.126), (width+.071, .238, .409),
                'bayCream', .047, (0, angle, 0))
        for i in range(14):
            y = -9.75+1.5*i
            a = (s*x0, y, z0+.014)
            b = (s*x1, y, z1+.014)
            rod(a, b, .042, 'bayCopper', n=5)
    for u, z in ((1.262, 4.971), (4.723, 4.952)):
        box((s*u, 0, z-.151), (.228, 21, .317), 'bayIron', .044)
        box((s*u, 0, z+.038), (.216, 20.989, .101), 'bayBrass', .03)
    for i in range(7):
        y = -9+3*i
        a = (s*4.285, y, 4.321)
        b = (s*3.772, y, 4.65)
        c = (s*1.227, y, 4.818)
        rod(a, b, .126, 'bayIron', .089, 6)
        rod(b, c, .099, 'bayIron', .059, 6)
        rod((s*4.581, y, 4.726), (s*2.66, y, 5.186), .142, 'bayIron', .106, 6)
        rod((s*2.659, y, 5.187), c, .114, 'bayIron', .08, 6)
    # Matching round station dials at the ends, with no written names or numbers.
    for t in (-1, 1):
        x = s*2.896
        y = t*10.169
        z = 4.851
        rod((x, y-t*.089, z), (x, y+t*.246, z), .682, 'bayIron', n=16)
        rod((x, y+t*.234, z), (x, y+t*.302, z), .593, 'bayBrass', n=16)
        rod((x, y+t*.294, z), (x, y+t*.319, z), .509, 'bayCream', n=16)
        front = y+t*.325
        for j in range(12):
            a = tau*j/12
            rod((x+.392*cos(a), front, z+.392*sin(a)), (x+.466*cos(a), front, z+.466*sin(a)),
                .024, 'bayIron', n=4)
        rod((x, front, z), (x-.157*t, front, z+.197), .038, 'bayIron', n=5)
        rod((x, front, z), (x+.284*t, front, z+.186), .032, 'bayIron', n=5)


def seating(m):
    m.part = 'Benches'
    box, rod = m.box, m.rod
    for y in (-6, 6):
        for t in (-1, 1):
            v = y+t*1.501
            for side in (-1, 1):
                rod((3+side*.331, v, .034), (3+side*.251, v, .563), .074, 'bayIron', .048, 6)
            box((3, v, .519), (.938, .146, .126), 'bayIron', .031)
            rod((3.306, v, .456), (3.444, v, 1.371), .066, 'bayIron', n=7)
            rod((2.681, v, .598), (2.711, v, .849), .049, 'bayIron', n=7)
            rod((2.697, v, .85), (3.39, v, .85), .066, 'bayBrass', n=7)
        for j in range(5):
            box((2.608+j*.188, y, .619), (.169, 3.798, .092),
                'wood' if j % 2 else 'bark', .022)
        for j in range(4):
            box((3.293+.026*j, y, .743+.179*j), (.091, 3.796, .162),
                'bark' if j % 2 else 'wood', .02, (0, .14, 0))


def leaf(m, origin, angle, length, lift, width, material):
    # A folded leaf with a raised midrib and a real underside for the close camera.
    along = Vector((cos(angle), sin(angle), 0))
    across = Vector((-sin(angle), cos(angle), 0))
    up = Vector((0, 0, 1))
    base = Vector(origin)
    tip = base+along*length+up*lift
    center = base+along*length*.491+up*(lift*.606+.019)
    verts = [base, center-across*width, tip, center+across*width, center+up*.021, center-up*.011]
    faces = []
    for i in range(4):
        faces.extend(((i, (i+1) % 4, 4), ((i+1) % 4, i, 5)))
    m.add(verts, faces, material)


def seedling(m, i, position):
    x, y, z = position
    m.part = f'Seedling{i+1}'
    rod = m.rod
    rod((x, y, z-.093), (x, y, z+.018), .133, 'bayBrick', .146, 10)
    rod((x, y, z+.017), (x, y, z+.037), .119, 'earth', .123, 10)
    h = (.496, .443, .468, .501, .417, .473, .492)[i]
    a = .704+i*2.37
    knee = (x+.024*cos(a), y+.016*sin(a), z+h*.492)
    head = (x+.043*cos(a), y+.039*sin(a), z+h)
    rod((x, y, z+.026), knee, .019, 'moss', .014, 6)
    rod(knee, head, .015, 'leaf', .011, 6)
    for j in range(4):
        p = Vector(knee).lerp(Vector(head), j/3)
        # Keep the near row's leaves clear of the three tags behind it.
        angle = a+j*2.403
        if i % 2 == 0 and sin(angle) > .25:
            angle = -.12 if cos(angle) >= 0 else pi+.12
        leaf(m, p, angle, .168-.012*j, .064+.016*j, .074-.006*j,
             ('leaf', 'bayGreen', 'bud', 'bayNewLeaf')[j])
    leaf(m, head, a-.179, .069, .114, .04, 'bayNewLeaf')
    # Follow the order engraved on the signal lamp in the original story.
    m.part = f'Tag{i+1}'
    u, v = x-.102, y-.061
    center = Vector((u-.021, v, z+.183))
    tilt = Euler((0, .44, .092)).to_matrix()
    rod((u, v, z+.006), center+tilt @ Vector((.014, 0, .011)), .011, 'bark', n=5)
    m.box(center, (.026, .166, .093), 'bayCream', .006, tilt)
    rod(center+tilt @ Vector((-.021, .053, 0)), center+tilt @ Vector((-.011, .053, 0)),
        .01, 'bayBrass', n=6)
    lettering(m, NAMES[i], center, tilt, 'bayIron')


def luggage(m):
    m.part = 'Case'
    box, rod = m.box, m.rod
    # Restored leather travelling case with a deep open lid and stitched corner guards.
    box((3, 3, .344), (1.092, 1.599, .616), 'bayLeather', .069)
    box((3, 3, .679), (1.061, 1.55, .098), 'bayLining', .028)
    box((3, 3, .731), (.976, 1.482, .061), 'earth', .016)
    for s in (-1, 1):
        box((3+s*.508, 3, .719), (.071, 1.57, .153), 'bayLeather', .018)
        box((3, 3+s*.758, .716), (1.045, .076, .151), 'bayLeather', .019)
        box((3, 3+s*.502, .355), (1.119, .114, .611), 'bayLining', .028)
        box((2.426, 3+s*.502, .524), (.043, .158, .14), 'bayBrass', .016)
        for t in (-1, 1):
            box((3+s*.487, 3+t*.74, .134), (.143, .149, .191), 'bayBrass', .041)
            box((3+s*.505, 3+t*.748, .753), (.099, .112, .107), 'bayBrass', .015)
        rod((2.467, 3+s*.192, .419), (2.367, 3+s*.192, .368), .031, 'bayBrass', n=6)
    rod((2.363, 2.804, .366), (2.363, 3.196, .366), .042, 'bayLining', n=8)
    angle = .334
    box((3.649, 3, 1.031), (.127, 1.561, .826), 'bayLeather', .042, (0, angle, 0))
    box((3.589, 3, 1.052), (.04, 1.414, .694), 'bayLining', .012, (0, angle, 0))
    for t in (-1, 1):
        box((3.529, 3+t*.563, .702), (.128, .194, .116), 'bayBrass', .015)
        rod((3.264, 3+t*.729, .777), (3.637, 3+t*.729, 1.211), .017, 'bayBrass', n=6)
    for i, position in enumerate(SEEDS):
        seedling(m, i, position)


def station():
    model = Model('BAY_Station_Mesh')
    model.sockets = dict(PIVOTS, **{f'Seedling{i+1}': p for i, p in enumerate(SEEDS)})
    paving(model)
    colonnade(model)
    for s in (-1, 1):
        canopy(model, s)
    seating(model)
    luggage(model)
    return model


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Environment/Bay', station)
    model = station()
    for name, pivot in PIVOTS.items():
        groups = [name]
        if name == 'Case':
            groups.extend(k for k in model.parts if k.startswith(('Tag', 'Seedling')))
        export_realm.reset()
        export_piece(model, name, groups, pivot, FOLDER, 'BAY_Station_',
                     model.sockets if name == 'Platform' else None)
    entry.update(Pivots=PIVOTS, Palette=PAINT, OriginUEcm=(-10500, 0, 5),
                 Pivot='centre of station tile at deck level', Surface='existing BAY_Tile',
                 Collision=[], SeedlingCount=7, TagCount=7, VillageNames=NAMES)
    (export_realm.OUT/'BayStation.json').write_text(json.dumps(entry, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
