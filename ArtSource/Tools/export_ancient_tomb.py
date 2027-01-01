"""NGT_B11. A stepped crypt with two sliding doors and a split dragon vault."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'AncientTomb'
SIDES = ((-1, 'L'), (1, 'R'))
PIVOTS = dict(Base=(0, 0, 0), Lower=(0, 0, .2), Middle=(0, 0, 1.45),
              Upper=(0, 0, 2.73), Rim=(0, 0, 4.14), GateL=(-.96, -3.6, 0),
              GateR=(.96, -3.6, 0), DomeL=(-1.04, 0, 5.25),
              DomeR=(1.04, 0, 5.25), Light=(0, 0, .2))


def courtyard(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    box((0, 0, .10), (9.86, 9.86, .2), 'graphite', .079)
    for s, _ in SIDES:
        box((s*4.788, 0, .225), (.149, 4.633, .079), 'lamp', .018)
        box((s*1.791, -4.422, .208), (.156, .828, .042), 'lamp', .021)
        box((s*1.721, 4.756, .222), (2.898, .171, .077), 'lamp', .019)
        for t, _ in SIDES:
            x, y = s*4.512, t*4.507
            box((x, y, .284), (.546, .546, .173), 'dusk', .051, (0, 0, tau/8))
            box((x, y, .392), (.364, .364, .075), 'lamp', .02, (0, 0, tau/8))
    # A sunken well remains visible through either aperture.
    rod((0, 0, .198), (0, 0, .228), 1.878, 'basalt', n=16)
    m.part = 'Light'
    rod((0, 0, .222), (0, 0, .24), 1.571, 'coldwick', n=16)
    rod((0, 0, .239), (0, 0, .254), 1.134, 'graphite', n=8)
    for i in range(8):
        a = tau*i/8
        rod((.191*cos(a), .191*sin(a), .248), (.897*cos(a), .897*sin(a), .253),
            .082, 'coldwick', .031, 5)


def tiers(m):
    box, rod = m.box, m.rod
    for name, lo, hi, extent, inner in (('Lower', .2, 1.45, 4.553, 1.972),
                                       ('Middle', 1.45, 2.73, 3.956, 1.972),
                                       ('Upper', 2.73, 4.14, 3.379, 1.922),
                                       ('Rim', 4.14, 5.25, 2.763, 1.894)):
        m.part = name
        # The gate runs through an unobstructed groove in the bottom two courses.
        front = name in ('Lower', 'Middle')
        near = -3.342 if front else -extent
        for s, _ in SIDES:
            x, w = s*(extent+inner)*.5, extent-inner
            for z0, z1, ledge, mat in ((lo-.016, hi-.261, -.086, 'basalt'),
                                      (hi-.283, hi-.17, -.025, 'dusk'),
                                      (hi-.187, hi, .047, 'graphite')):
                h, z = z1-z0, .5*(z0+z1)
                box((x+s*ledge*.5, (near+extent)*.5, z),
                    (w+ledge, extent-near+(0 if front else 2)*ledge, h),
                    mat, .071 if h > .5 else .032)
                if s == 1 or not front:
                    box((0, s*(extent+inner+ledge)*.5, z), (2*inner+.061, w+ledge, h),
                        mat, .063 if h > .5 else .025)
            if front:
                box((s*3.208, -4.269, (lo+hi)*.5), (2.397, .527, hi-lo+.031), 'basalt', .074)
                box((s*3.217, -4.294, hi-.132), (2.499, .63, .259), 'graphite', .061)
            # Names and bone-veined piers on both side elevations.
            for t, _ in SIDES:
                y = t*(extent-.548) if t > 0 or not front else -2.815
                box((s*(extent-.134), y, (hi+lo)*.5), (.649, .84, hi-lo-.012),
                    'dusk', .067, taper=.806)
                rod((s*(extent+.201), y, lo+.041), (s*(extent+.122), y, hi-.061),
                    .128, 'horn', .065, 6)
            for i in range(5):
                y = (i-2)*.591
                # Shallow relief reads as a row of crypt tablets from above.
                top = hi-(.332 if i % 2 == 0 else .466)
                rod((s*(extent-.096), y, lo+.047), (s*(extent-.096), y, top),
                    .23, 'graphite', .196, 4)
                rod((s*(extent+.043), y, lo+.154), (s*(extent+.091), y, top+.009),
                    .049, 'coldwick' if i == 2 else 'stone', .029, 5)
            if front:
                continue
            # A pointed lintel on the high front and back courses.
            for t, _ in SIDES:
                a = (s*1.988, t*(extent-.01), lo+.021)
                b = (s*1.202, t*(extent+.167), lo+.453)
                c = (0, t*(extent+.126), hi-.19)
                rod(a, b, .163, 'horn', .096, 6)
                rod(b, c, .109, 'stone', .063, 6)
                rod((s*.12, t*(extent-.041), lo+.164),
                    (s*.832, t*(extent-.081), lo+.308), .132, 'dusk', .036, 5)
        if front:
            continue
        for t, _ in SIDES:
            box((0, t*(extent+.061), hi-.374), (.397, .361, .598),
                'ironrust', .073, taper=1.36)
            rod((0, t*(extent+.181), hi-.389), (0, t*(extent+.328), hi-.389),
                .192, 'coldwick', .147, 4)


def vestibule(m, s, side):
    box, rod = m.box, m.rod
    # Hooded wardens on either side of the entrance, well outside the travel slot.
    for band, lo, hi in (('Lower', .2, 1.45), ('Middle', 1.45, 2.73)):
        m.part = band
        x = s*2.403
        box((x, -4.437, (lo+hi)*.5), (.769, .716, hi-lo+.029), 'graphite', .053)
        box((x, -4.469, hi-.123), (.822, .799, .24), 'dusk', .041)
        rod((x, -4.773, lo+.03), (x, -4.773, hi-.154), .133, 'horn', .084, 6)
        for j in range(3):
            box((s*3.547, -4.543, lo+.318+j*.215),
                (.953-.182*j, .119, .107), 'dusk', .019)
    x = s*2.405
    rod((x, -4.318, 2.684), (x, -4.318, 2.919), .49, 'basalt', .368, 8)
    rod((x, -4.318, 2.894), (x, -4.318, 3.493), .279, 'coldwick', .22, 8)
    rod((x, -4.318, 3.456), (x, -4.318, 3.721), .427, 'graphite', .152, 8)
    rod((x, -4.318, 3.651), (x, -4.318, 4.256), .154, 'horn', .022, 5)
    for i in range(4):
        a = i*tau/4
        u, v = x+.292*cos(a), -4.318+.292*sin(a)
        rod((u, v, 2.853), (u, v, 3.502), .051, 'ironrust', n=5)
    m.part = 'Upper'
    box((s*1.069, -3.649, 2.875), (2.167, .891, .309), 'graphite', .056)
    rod((s*2.098, -3.771, 2.901), (s*1.322, -3.476, 3.646), .242, 'basalt', .171, 6)
    rod((s*1.322, -3.476, 3.646), (0, -3.448, 4.069), .173, 'basalt', .127, 6)
    # Each light is inset in its moving door.
    m.part = 'Gate'+side
    x = s*.966
    box((x, -3.595, 1.433), (1.902, .334, 2.404), 'basalt', .074)
    box((x, -3.768, 1.441), (1.553, .117, 1.974), 'graphite', .041)
    for z in (.397, 2.421):
        box((x, -3.801, z), (1.817, .139, .152), 'dusk', .031)
    for t, _ in SIDES:
        a = (x+t*.616, -3.833, 1.355)
        rod((x, -3.806, .543), a, .109, 'horn', .071, 5)
        rod(a, (x, -3.806, 2.362), .072, 'stone', .079, 5)
    rod((x, -3.811, 1.428), (x, -3.917, 1.428), .404, 'ironrust', .367, 4)
    rod((x, -3.908, 1.428), (x, -3.972, 1.428), .276, 'coldwick', .203, 4)
    box((s*.128, -3.795, 1.432), (.113, .102, 2.297), 'coldwick', .027)


# Slice heights and the small, alternating offsets along the fractured centre seam.
VAULT = ((-2.49, 1.63, .44, .032), (-2.205, 2.041, .788, -.054),
         (-1.69, 2.387, 1.152, .084), (-1.1, 2.478, 1.413, -.052),
         (-.479, 2.512, 1.546, .073), (.082, 2.512, 1.579, -.061),
         (.709, 2.504, 1.527, .088), (1.264, 2.452, 1.381, -.093),
         (1.69, 2.387, 1.152, .027), (2.205, 2.041, .788, -.072),
         (2.49, 1.63, .44, .045))


def vault(m, s, side):
    m.part = 'Dome'+side
    rod = m.rod
    # Sweep from the front lip to the rear. Both leaves share exactly the same fault line.
    verts = []
    for y, w, h, dx in VAULT:
        seam = dx+s*.028
        section = ((seam, 0), (s*(w-.069), 0), (s*w, .081), (s*w, .211),
                   (s*w*.904, .28+.171*h), (s*w*.689, .079+.627*h),
                   (s*w*.411, .007+.888*h), (s*w*.191, .968*h),
                   (seam+s*.052, h), (seam, h-.064))
        verts.extend((x, y, 5.25+z) for x, z in section)
    faces = prism(10, len(VAULT))
    m.add(verts, [tuple(reversed(f)) for f in faces] if s > 0 else faces, 'basalt')
    for a, b in zip(VAULT, VAULT[1:]):
        y, w, h, dx = a
        v, r, k, ex = b
        for mat, x0, x1, z0, z1, tube in (
                ('ironrust', w, r, .17, .17, .067),
                ('dusk', w*.898, r*.898, .28+h*.171, .28+k*.171, .079),
                ('coldwick', s*dx+.123, s*ex+.123, h-.017, k-.017, .049)):
            rod((s*x0, y, 5.25+z0), (s*x1, v, 5.25+z1), tube, mat, n=6)
    # A spine and swept ivory ribs, divided at the seam to preserve both half silhouettes.
    for i in (1, 2, 3, 4, 5, 6, 7, 8, 9):
        y, w, h, dx = VAULT[i]
        p = (s*.261, y, 5.235+h)
        q = (s*w*.413, y-.135, 5.287+h*.891)
        r = (s*w*.693, y-.067, 5.313+h*.624)
        t = (s*w*.931, y+.218, 5.437+h*.168)
        rod(p, q, .106, 'stone', .144, 6)
        rod(q, r, .141, 'horn', .114, 6)
        rod(r, t, .131, 'horn', .026, 6)
        rod(p, (s*.409, y+.143, 5.51+h), .152, 'graphite', .058, 5)
    # Hooks at the four corners keep the open stone leaves legible from the gameplay camera.
    for t, _ in SIDES:
        p = (s*1.432, t*2.201, 5.531)
        q = (s*1.721, t*2.393, 6.149)
        r = (s*1.682, t*2.362, 6.513)
        rod(p, q, .238, 'dusk', .162, 7)
        rod(q, r, .163, 'horn', .108, 7)
        rod(r, (s*1.458, t*2.184, 6.946), .116, 'stone', .017, 6)


def ancient_tomb():
    m = Model('NGT_B11_Mesh')
    m.sockets = dict(PIVOTS, Exit=(0, -7.5, 0), AirExit=(0, -7.5, 12))
    m.colliders = [((0, 0, .1), (9.76, 9.76, .2))]
    courtyard(m)
    tiers(m)
    for s, side in SIDES:
        vestibule(m, s, side)
        vault(m, s, side)
        m.colliders.append(((s*2.692, 0, 2.675), (1.44, 6.572, 4.95)))
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', ancient_tomb)
    model = ancient_tomb()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B11_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'AncientTomb.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
