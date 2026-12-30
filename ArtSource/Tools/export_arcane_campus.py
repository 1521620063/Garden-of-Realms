"""ARC_B02 and ARC_B03. Blender -Y faces the UE +Y dock and exit. Metres."""
import json
from math import asin, cos, pi, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_collector import EXTRA
from export_parts import export_piece
from realm_geometry import Model


def plinth(code, depth):
    m = Model(code)
    m.part = 'Base'
    m.sockets = dict(Exit=(0, -depth/2-2.5, 0))
    m.colliders = [((0, 0, .62), (7.72, depth-.26, 1.24))]
    m.box((0, 0, .13), (7.88, depth-.12, .26), 'stone', .11)
    m.box((0, 0, .28), (7.66, depth-.34, .14), 'gold', .055)
    m.box((0, 0, .41), (7.54, depth-.46, .22), 'indigo', .09)
    for side in (-1, 1):
        m.box((side*2.34, -depth/2+.37, .55), (2.52, .26, .14), 'lamp')
        for y in (-1, 1):
            c = (side*3.43, y*(depth/2-.57))
            m.rod((*c, .38), (*c, .72), .39, 'stone', .32, 8)
            m.rod((*c, .72), (*c, .8), .29, 'gold', .25, 8)
    return m


def purifier():
    m = plinth('ARC_B02_Mesh', 8)
    m.sockets['Dock'] = (0, -5.5, 0)
    pivots = dict(Base=(0, 0, 0), Basin=(0, .72, .52), Spindle=(0, .72, 6.12),
                  Collar=(0, .72, 6.16), Tray=(0, -2.67, .58))
    m.colliders.append(((0, .72, 2.35), (4.92, 4.92, 3.66)))
    box, rod = m.box, m.rod
    for sign, side in [(-1, 'L'), (1, 'R')]:
        m.part = 'Base'
        x = sign*2.61
        rod((x, .72, .49), (x, .72, 3.86), .59, 'stone', .34, 8)
        box((x, .3, 2.21), (.32, .18, 2.79), 'indigo', .05, taper=.65)
        for z, radius in [(.8, .61), (3.56, .44), (3.84, .45)]:
            rod((x, .72, z), (x, .72, z+.17), radius, 'gold', n=8)
        rod((x, .72, 3.96), (sign*2.24, .72, 5.44), .28, 'white', .19, 8)
        rod((sign*2.24, .72, 5.44), (sign*1.91, .72, 6.16), .2, 'gold', .14, 8)
        rod((sign*1.91, .43, 6.16), (sign*1.91, .98, 6.16), .31, 'gold', n=8)
        rod((sign*1.91, .44, 6.16), (sign*1.91, .28, 6.16), .21, 'crystal', .09, 6)
        m.part = 'Clasp'+side
        pivots[m.part] = (sign*1.08, -3.01, .79)
        box(pivots[m.part], (.33, 1.7, .56), 'stone', .08)
        box((sign*1.08, -3.01, 1.09), (.23, 1.66, .12), 'gold')
        box((sign*1.08, -3.69, 1.22), (.34, .33, .21), 'lamp')
    m.part = 'Tray'
    box((0, -2.65, .61), (2.12, 2.51, .21), 'gold', .07)
    box((0, -2.65, .73), (1.86, 2.41, .09), 'indigo')
    for y in (-3.46, -2.88, -2.3):
        box((0, y, .8), (1.51, .11, .06), 'crystal')
    m.part = 'Basin'
    for z, top, radius, end, material in [
            (.5, .97, 2.61, 2.46, 'stone'), (.97, 1.16, 2.47, 2.38, 'gold'),
            (1.16, 2.81, 2.33, 2.18, 'indigo'), (2.81, 3.02, 2.32, 2.36, 'gold'),
            (3.02, 3.58, 2.36, 2.22, 'white'), (3.58, 3.69, 1.86, 1.86, 'rune')]:
        rod((0, .72, z), (0, .72, top), radius, material, end, 8)
    m.arc((0, .72, 3.71), 2.07, .15, 'gold', segments=8)
    for i in range(8):
        a = i*tau/8
        box((2.23*sin(a), .72-2.23*cos(a), 2.), (.57, .34, 2.15),
            'white', .09, (0, 0, a), .8)
        rod((2.4*sin(a), .72-2.4*cos(a), 2.37), (2.56*sin(a), .72-2.56*cos(a), 2.37),
            .29, 'lamp', .12, 4)
    m.part = 'Collar'
    for i in range(24):
        def point(j):
            angle = j*tau/24
            return 1.88*cos(angle), .72+1.61*sin(angle), 6.16+.98*sin(angle)
        rod(point(i), point(i+1), .16, 'gold' if i % 6 else 'crystal', n=8)
    m.part = 'Spindle'
    for start, end, radius, tip, material in [(4.12, 5., .025, .72, 'rune'),
            (5., 7.36, .72, .72, 'rune'), (7.36, 8.33, .72, .025, 'crystal')]:
        rod((0, .72, start), (0, .72, end), radius, material, tip, 6)
    for i in range(3):
        x, y = .72*cos(i*tau/3), .72+.72*sin(i*tau/3)
        rod((x, y, 5.), (x, y, 7.36), .036, 'crystal', n=4)
    return m, pivots


def academy():
    m = plinth('ARC_B03_Mesh', 6)
    pivots = dict(Base=(0, 0, 0))
    box, rod = m.box, m.rod
    for i in range(6):
        box((0, -2.48+i*.66, .54+i*.125), (1.54, .64, .2+i*.25), 'stone', .05)
    # Leave an uninterrupted central aisle for recruits, with a narrow gap between stones.
    for i, radius in enumerate((1.64, 2.39, 3.14)):
        m.part = f'Tier{i}'
        z = .85+i*.41
        pivots[m.part] = (0, -1.36, z)
        start = asin(.91/(radius-.33))
        count = 4+i
        step = (pi/2-start)/count
        for side in (-1, 1):
            for j in range(count):
                angle = side*(start+(j+.5)*step)
                x, y = radius*sin(angle), -1.36+radius*cos(angle)
                width = 2*(radius-.31)*sin(.5*step)-.038
                box((x, y, z), (width, .67, .33), 'white', .049, (0, 0, -angle))
                box((x, y, z-.19), (width*.94, .61, .11), 'gold', .036, (0, 0, -angle))
                box((x, y, (z+.24)/2), (width*.8, .48, z-.72), 'indigo', .035, (0, 0, -angle))
    # Each door and its arch have an independent pivot in the curved colonnade.
    for i, a in enumerate((-.61, 0., .61)):
        def local(u, v, z):
            return (3.74+v)*sin(a)+u*cos(a), -1.36+(3.74+v)*cos(a)-u*sin(a), z
        rot = (0, 0, -a)
        m.part = f'Arch{i}'
        pivots[m.part] = local(0, 0, .5)
        box(local(0, .1, 2.31), (2.26, .52, 3.69), 'indigo', .1, rot)
        box(local(0, .04, 4.18), (2.42, .72, .27), 'gold', .07, rot)
        box(local(0, .04, 4.33), (2.41, .67, .14), 'stone', .05, rot)
        for sign in (-1, 1):
            box(local(sign*.91, -.24, 2.4), (.26, .33, 3.28), 'white', .05, rot)
            box(local(sign*.91, -.28, 3.97), (.37, .4, .2), 'gold', .04, rot)
        for j in range(10):
            t = (j+.5)*pi/10
            box(local(.72*cos(t), -.31, 2.92+.72*sin(t)), (.24, .28, .21),
                'gold' if j not in (4, 5) else 'lamp', .032, (0, -t, -a))
        m.part = f'Door{i}'
        pivots[m.part] = local(0, -.22, 1.28)
        for j in range(-2, 3):
            h = 1.58+(.6**2-(j*.238)**2)**.5
            box(local(j*.238, -.21, 1.28+h/2), (.226, .15, h), 'wood', .03, rot)
        for sign in (-1, 1):
            box(local(.653*sign, -.31, 2.1), (.13, .18, 1.78), 'gold', .035, rot)
            box(local(sign*.13, -.33, 2.04), (.092, .12, .29), 'amber', .025, rot)
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build in [('Purifier', purifier), ('Academy', academy)]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: build()[0])
        model, pivots = build()
        assert set(model.parts) == set(pivots)
        for name, pivot in pivots.items():
            export_realm.reset()
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         model.sockets if name == 'Base' else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
