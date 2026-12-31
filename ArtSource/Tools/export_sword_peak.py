"""TAI_B08. A suspended sword launch walk above a terraced crag, in metres."""
import json
from math import cos, pi, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(AirExit=(0, -7.5, 12))
PIVOTS = dict(Base=(0, 0, 0), Lower=(0, 1.36, .6), Upper=(0, 1.36, 3.17),
              Jade=(0, 1.36, 5.42), Threads=(0, 1.36, 5.56), Deck=(0, 1.36, 6.94),
              CloudL=(0, .63, 5.26), CloudR=(0, .63, 5.26),
              Span0=(0, -.46, 7.4), Span1=(0, -1.91, 7.4), Span2=(0, -3.36, 7.4))


def sword_peak():
    m = Model('TAI_B08_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 1.36, 1.54), (5.52, 5.48, 3.08)), ((0, 1.36, 4.45), (3.4, 3.4, 2.74))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    rod((0, .63, 0), (0, .63, .44), 4.32, 'graphite', 4.17, 12)
    rod((0, .63, .44), (0, .63, .65), 4.18, 'stone', 4.08, 12)
    for side in (-1, 1):
        for j in range(3):
            x, y = side*(2.13+.77*j), -2.54+.71*j
            rod((x, y, .22), (x, y, 1.1+.32*j), .62, 'slate', .43, 6)
            rod((x, y, 1.08+.32*j), (x, y, 1.23+.32*j), .47, 'gold', .47, 6)
            rod((x, y, 1.23+.32*j), (x, y, 1.43+.32*j), .41, 'lamp', .35, 6)
    for i in range(5):
        box((0, -3.04-i*.36, .72-.15*i), (2.54-.15*i, .42, .18), 'silk', .04)
    for step, (part, z, r, h) in enumerate((('Lower', .6, 3.22, 2.57), ('Upper', 3.17, 2.22, 2.69))):
        m.part = part
        rod((0, 1.36, z), (0, 1.36, z+h), r, 'steel', r*.6, 9)
        for i in range(11):
            a = (i+.36*step)*2*pi/11
            x, y = r*.78*cos(a), r*.78*sin(a)
            height = h*(.54+.14*((i*3+step) % 4))
            rod((x, y+1.36, z), (x*.75, .75*y+1.36, z+height), r*.294,
                ('slate', 'graphite', 'steel')[i % 3], r*.18, 6)
            if i % 3 != 1:
                rod((x*.75, .75*y+1.36, z+height-.11), (x*.75, .75*y+1.36, z+height+.08),
                    r*.2, 'moss', r*.17, 7)
        rod((0, 1.36, z+h-.27), (0, 1.36, z+h), r*.82, 'stone', r*.85, 9)
        rod((0, 1.36, z+h), (0, 1.36, z+h+.09), r*.85, 'patina', r*.84, 9)
    for s in (-1, 1):
        root = (s*1.21, 2.3, 3.46)
        knee = (s*2.48, 2.63, 4.19)
        rod(root, knee, .24, 'earth', .17, 7)
        for i in range(3):
            tip = (s*(2.46+.38*i), 2.47-.54*i, 5.61-.47*i)
            rod(knee, tip, .15, 'bark', .058, 7)
            m.ball(tip, (.94, .83, .39), 'leaf' if i == 1 else 'moss', detail=2)
    m.part = 'Jade'
    for z, radius, width, mat in ((5.45, 2.33, .11, 'gold'), (5.76, 2.43, .22, 'mint'),
                                  (6.05, 2.48, .1, 'gold')):
        m.arc((0, 1.36, z), radius, width, mat, -pi*.39, 1.78*pi, 22)
    for i in range(6):
        a = (i+.5)*pi/3
        x, y = 2.43*cos(a), 2.43*sin(a)
        m.part = 'Jade'
        rod((x*.48, 1.36+y*.48, 5.08), (x, 1.36+y, 5.82), .17, 'patina', .25, 7)
        m.ball((x, 1.36+y, 5.91), (.28, .28, .38), 'gold', detail=1)
        m.part = 'Threads'
        for d in (-.15,.15):
            rod((x, 1.36+y, 5.95), (x*.74+d, 1.36+y*.74, 7.12), .054, 'mint', .035, 6)
    m.part = 'Deck'
    for z, r, h, mat in ((6.94,2.03,.21,'graphite'), (7.15,2.26,.12,'gold'), (7.27,2.35,.22,'patina'),
                          (7.49,2.21,.1,'silk'), (7.59,1.68,.06,'mint'), (7.65,1.53,.05,'glass')):
        rod((0, 1.36, z), (0, 1.36, z+h), r, mat, n=12)
    for s in (-1, 1):
        x = s*1.42
        y = 1.72 + s*.79
        rod((x, y, 7.55), (x, y, 8.03), .45, 'gold', .28, 8)
        rod((x, y, 8.03), (x, y, 8.64), .165, 'lacquer', n=8)
        box((x, y, 8.58), (.35, 1.44, .19), 'gold', .05)
        rod((x, y, 8.61), (x, y, 10.51), .34, 'silk', .19, 4)
        rod((x, y, 10.5), (x, y, 11.19), .19, 'mint', .014, 4)
        for u in (-1, 1):
            rod((x+.34*u, y, 8.63), (x+.18*u, y, 10.54), .058, 'patina', .038, 5)
    for i in range(3):
        m.part = f'Span{i}'
        _, y, z = PIVOTS[m.part]
        for j in range(4):
            box((0, y-.18-.36*j, z+.19), (1.63, .34, .18), 'wood' if j % 2 else 'bark')
        for s in (-1, 1):
            box((s*.81, y-.725, z), (.19, 1.45, .37), 'patina')
            box((s*.81, y-.725, z+.26), (.15, 1.45, .17), 'gold')
            rod((s*.81, y-1.32, z), (s*.81, y-1.32, z+.74), .12, 'lacquer', n=7)
            rod((s*.81, y-1.32, z+.74), (s*.81, y-1.32, z+.94), .15, 'mint', n=7)
            box((s*.29, y-.73, z+.317), (.105, .76, .07), 'silk', rot=(0, 0, -s*.84))
        if i == 2:
            box((0, y-1.31, z+.27), (2.11, .34, .16), 'gold')
            m.ball((0, y-1.31, z+.41), (.32, .2, .13), 'mint', detail=1)
    for s, name in ((-1,'CloudL'), (1,'CloudR')):
        m.part = name
        for i in range(21):
            a = -.42*pi+i*.042*pi
            point = (s*3.77*cos(a), .63+3.77*sin(a), 5.26+s*.28*sin(3*a))
            if i:
                rod(prev, point, .105, 'silk', .128, 7)
            if i in (1, 2, 4, 9, 11, 14, 15, 18):
                m.ball(point, (.44+.14*(i%3), .28, .25+.12*(i%2)), 'white', (0, 0, s*a+pi/2), detail=2)
            prev = point
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SwordPeak'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', sword_peak)
    model = sword_peak()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'SwordPeak', 'TAI_B08_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'SwordPeak.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
