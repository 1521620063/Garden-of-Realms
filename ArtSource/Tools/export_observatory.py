"""ARC_B12. Dimensions in metres, optical axis (3, 0, 4) / 5."""
import json
from math import cos, sin, pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_arcane_industry import ring
from export_arcane_towers import plinth, radial
from export_collector import EXTRA
from export_parts import export_piece


def optical(t, r=0, angle=0):
    u = r*cos(angle)
    return .6*t+.8*u, r*sin(angle), 5.34+.8*t-.6*u


def observatory():
    m = plinth('ARC_B12_Mesh', 4.9, 1.22)
    m.sockets = dict(Emitter=optical(5.2))
    pivots = dict(Base=(0, 0, 0), Orbit=(0, 0, 1.3), Dial=(0, 0, 1.48),
                  Fork=(0, 0, 1.63), Scope=optical(0))
    for i in range(4):
        a = pi/4+i*pi/2
        for z, end, r, cap, mat in [(.53, 1.54, .51, .27, 'white'), (1.54, 1.7, .37, .4, 'gold'),
                                     (1.7, 2.03, .24, .29, 'crystal'), (2.03, 2.85, .29, .02, 'crystal')]:
            m.rod(radial(a, 5.99, z), radial(a, 5.99, end), r, mat, cap, 8)
    m.part = 'Orbit'
    for r, w, z, h, mat in [(4.35, 1.2, 1.32, .27, 'stone'), (4.38, .13, 1.49, .14, 'gold'),
                             (4.19, .87, 1.49, .1, 'white'), (3.35, .15, 1.54, .16, 'gold')]:
        ring(m, (0, 0, z), r, w, h, mat, count=52)
    # The thirteen college divisions never indicate meteor count.
    for i in range(13):
        a = tau*i/13
        m.box(radial(a, 3.83, 1.56), (.69, .12, .076), 'gold', .018, (0, 0, a))
        m.rod(radial(a, 4.26, 1.56), radial(a, 4.26, 1.78), .15, 'indigo', .045, 5)
    m.part = 'Dial'
    m.rod((0, 0, 1.24), (0, 0, 1.59), 3.16, 'indigo', n=36)
    for r in (1.09, 1.99, 2.59, 3.12):
        ring(m, (0, 0, 1.6), r, .055, .042, 'gold')
    for i in range(12):
        a = tau*i/12
        m.rod((0, 0, 1.63), radial(a, 2.99, 1.63), .087, 'gold', .016, 4)
        m.rod(radial(a+.2, 2.28, 1.59), radial(a+.2, 2.28, 1.77), .12, 'white', .015, 4)
    m.part = 'Fork'
    for s in (-1, 1):
        y = s*1.42
        m.box((0, y, 1.81), (2.77, 1., .36), 'gold', .1)
        m.box((0, y, 2.13), (2.58, .93, .32), 'stone', .08, taper=.8)
        m.box((0, y, 3.8), (1.53, .71, 3.12), 'white', .115, taper=.8)
        m.box((0, s*1.8, 3.49), (.49, .093, 2.33), 'indigo', .04, taper=.62)
        for j in (-1, 1):
            m.rod((j*1.04, y, 2.16), (j*.48, y, 5.31), .19, 'stone', .13, 8)
            m.rod((j*.83, s*1.8, 2.17), (j*.44, s*1.8, 5.18), .07, 'gold', n=6)
        m.rod((0, s*.69, 5.34), (0, s*1.91, 5.34), .69, 'gold', n=16)
        m.rod((0, s*1.9, 5.34), (0, s*1.98, 5.34), .55, 'indigo', n=16)
        for i in range(8):
            a = i*pi/4
            m.rod((0, s*2., 5.34), (.51*cos(a), s*2., 5.34+.51*sin(a)), .108, 'gold', .01, 5)
    m.part = 'Scope'
    for t, end, r, cap in [(-3.85, -3.17, .29, .31), (-3.17, -2.11, .4, .51),
                            (-2.11, -.8, .56, .66), (-.8, 1.13, .71, .75),
                            (1.13, 3.51, .79, .95), (3.51, 4.79, 1., 1.16)]:
        m.rod(optical(t), optical(end), r, 'indigo', cap, 24)
        m.rod(optical(t-.075), optical(t+.12), r+.087, 'gold', n=24)
        m.rod(optical(end-.092), optical(end+.03), cap+.055, 'gold', n=24)
    m.rod(optical(-4.), optical(-3.89), .34, 'crystal', .41, 12)
    for i in range(8):
        a = tau*i/8
        m.rod(optical(1.32, .8, a), optical(3.37, .95, a), .042, 'gold', .025, 5)
        if i%2 == 0:
            m.rod(optical(4.52, 1.16, a), optical(5., 1.09, a), .12, 'gold', .066, 6)
            m.rod(optical(5., 1.09, a), optical(5.14, .83, a), .075, 'gold', .01, 6)
    # Each lens quadrant is a closed solid and pivots at the same optical centre.
    for i in range(4):
        m.part = f'Lens{i}'
        pivots[m.part] = optical(4.81)
        vertices = [optical(4.81), optical(5.2)]
        faces = []
        for j in range(6):
            a = (i+j/5)*pi/2
            vertices.extend([optical(4.81, 1.06, a), optical(5.06, .87, a)])
            if j < 5:
                k = 2+j*2
                faces.extend([(0, k+2, k), (k, k+2, k+3, k+1), (1, k+1, k+3)])
        faces.extend([(0, 2, 3, 1), (0, 1, 13, 12)])
        m.add(vertices, faces, 'crystal')
    m.part = 'Mark'
    pivots['Mark'] = (2.84, 0, 1.66)
    m.box((2.84, 0, 1.71), (.56, .36, .11), 'gold', .03)
    m.rod((2.84, 0, 1.76), (2.84, 0, 2.18), .21, 'lamp', .035, 5)
    return m, pivots


if __name__ == '__main__':
    folder = 'Observatory'
    export_realm.OUT = export_realm.OUT / folder
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', lambda: observatory()[0])
    model, pivots = observatory()
    assert set(model.parts) == set(pivots)
    for name, pivot in pivots.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, folder, 'ARC_B12_',
                     model.sockets if name == 'Scope' else None)
    entry.update(Pivots=pivots, Palette=EXTRA)
    (export_realm.OUT/'Observatory.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
