"""EMR_U06. Heavy forest bear with overlapping shoulder plates, metre space."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.78), Head=(1.39, 0, 2.03), Jaw=(2.29, 0, 1.78),
              Ear=(1.84, .49, 2.55), Plate=(.94, .93, 2.15), Leg=(1.08, .73, 1.54),
              Paw=(1.08, .73, .66), Wave=(1.96, 0, .12))


def armored_bear():
    m = Model('EMR_U06_Mesh')
    m.sockets = dict(Paw=PIVOTS['Wave'], Mouth=(2.83, 0, 1.78))
    m.colliders = [((.08, 0, 1.26), (4.14, 2.44, 2.52))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    ball((-.24, 0, 1.6), (1.92, 1.038, 1.09), 'earth')
    ball((-1.18, 0, 1.45), (1.04, 1.09, .99), 'hide')
    ball((.9, 0, 1.87), (1.18, 1.23, 1.29), 'bark')
    ball((-2.12, 0, 1.65), (.27, .31, .32), 'bark', detail=1)
    for i in range(4):
        x = -1.49+.49*i
        z = 2.24+.147*i
        box((x, 0, z), (.68, 1.55+.125*i, .29), 'steel', .113, (0, -.275, 0), .82)
        box((x-.254, 0, z+.061), (.112, 1.34+.12*i, .164), 'gold', .026, (0, -.275, 0))
    box((.81, 0, 3.063), (1.12, 1.45, .23), 'moss', .095, (0, -.08, 0), .77)
    box((.83, 0, 3.22), (.62, .62, .1), 'lamp', .03, (0, 0, .785))
    m.part = 'Head'
    ball((1.97, 0, 2.094), (.812, .764, .744), 'hide')
    ball((2.51, 0, 1.98), (.53, .447, .32), 'horn')
    ball((2.898, 0, 2.041), (.201, .29, .173), 'graphite')
    box((2.22, 0, 2.64), (.79, .688, .254), 'moss', .086, (0, .355, 0), .73)
    for s in (-1, 1):
        ball((2.522, .413*s, 2.23), (.108, .103, .097), 'amber', detail=1)
        rod((2.44, .599*s, 2.405), (2.674, .254*s, 2.34), .092, 'earth', .061, 7)
        rod((2.823, s*.237, 1.872), (2.841, s*.237, 1.632), .061, 'white', .015, 7)
    m.part = 'Jaw'
    ball((2.53, 0, 1.721), (.432, .357, .157), 'earth')
    ball((2.667, 0, 1.811), (.281, .27, .071), 'signal', detail=1)
    for s in (1, -1):
        suffix = '' if s == 1 else 'R'
        m.part = 'Ear'+suffix
        ball((1.796, s*.568, 2.738), (.205, .286, .29), 'earth')
        ball((1.913, s*.568, 2.756), (.115, .172, .173), 'horn', detail=1)
        m.part = 'Plate'+suffix
        ball((.9, s*1.052, 2.137), (.915, .82, .922), 'steel')
        for j in range(3):
            box((1.33-.445*j, s*1.312, 2.483+.17*j), (.671, 1.247, .332), 'moss' if j == 1 else 'leaf',
                .103, (-s*.618, .314, 0), .86)
        rod((1.47, s*1.817, 2.102), (.19, s*1.886, 2.54), .088, 'gold', .093, 8)
        for x in (.41, .88, 1.35):
            ball((x, s*1.778, 2.01), (.119, .124, .119), 'gold', detail=1)
        for end in (1, -1):
            x, y = 1.08*end, s*.73
            key = suffix + ('Back' if end < 0 else '')
            m.part = 'Leg'+key
            rod((x, y, 1.54), (x, y, .66), .526, 'hide', .339, 10)
            ball((x, y, .71), (.36, .36, .36), 'bark', detail=1)
            m.part = 'Paw'+key
            rod((x, y, .73), (x+.114, y, .248), .313, 'earth', .375, 9)
            rod((x+.028, y, .594), (x+.068, y, .435), .359, 'gold', .373, 10)
            box((x+.248, y, .185), (1.028, .801, .37), 'bark', .132, taper=.82)
            for i in (-1, 0, 1):
                rod((x+.575, y+i*.231, .204), (x+.936, y+i*.231, .062), .107, 'horn', .017, 6)
    m.part = 'Wave'
    for s in (-1, 1):
        for j in range(2):
            x = 1.96-j*.416
            rod((x, 0, .12), (x-.36, s*.697, .117), .108, 'amber' if j == 0 else 'gold', .035, 6)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'ArmoredBear'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', armored_bear)
    export_realm.reset()
    model = armored_bear()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'ArmoredBear', 'EMR_U06_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'ArmoredBear.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
