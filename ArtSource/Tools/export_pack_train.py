"""EMR_U01. Leaf-mantled mountain pack animal, metre space, +X forward."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.36), Head=(.98, 0, 1.66), Ear=(1.32, -.23, 2.24),
              Thigh=(.78, -.36, 1.26), Hoof=(.78, -.36, .64),
              Bag=(-.18, -.84, 1.81), Buckle=(-.18, -1.24, 1.6),
              Cargo=(-.18, -.84, 1.81), Tail=(-1.08, 0, 1.58))


def pack_train():
    m = Model('EMR_U01_Mesh')
    # FBX converts Blender +Y to the animal's left in Unreal.
    m.sockets = dict(Cargo_L=(-.18, .84, 1.81), Cargo_R=PIVOTS['Cargo'])
    m.colliders = [((0, 0, .99), (2.55, 1.63, 1.87))]
    ball, rod, box = m.ball, m.rod, m.box
    m.part = 'Body'
    ball((-.04, 0, 1.38), (1.37, .62, .69), 'hide')
    ball((.77, 0, 1.49), (.65, .65, .68), 'horn')
    ball((-.81, 0, 1.46), (.58, .58, .64), 'bark')
    box((-.18, 0, 1.95), (1.39, 1.32, .25), 'moss', .09)
    box((-.18, 0, 2.09), (1.21, 1.05, .12), 'leaf')
    for x in (-.69, .33):
        rod((x, -.74, 2.07), (x, .74, 2.07), .085, 'wood', n=8)
        for s in (-1, 1):
            rod((x, s*.58, 2.09), (x, s*.95, 1.74), .069, 'gold', n=6)
    box((-.18, 0, 2.2), (.58, .58, .085), 'lamp', .03, (0, 0, .785))
    m.part = 'Head'
    rod((.94, 0, 1.55), (1.44, 0, 2.08), .49, 'horn', .33, 10)
    ball((1.57, 0, 2.02), (.5, .4, .46), 'bark', (0, .33, 0))
    ball((1.98, 0, 1.8), (.36, .31, .25), 'stone')
    ball((2.23, 0, 1.8), (.13, .24, .15), 'earth', detail=1)
    for s in (-1, 1):
        ball((1.79, s*.34, 2.12), (.097, .075, .12), 'graphite', detail=1)
        rod((1.3, s*.32, 2.18), (1.88, s*.31, 1.73), .05, 'gold', n=6)
        rod((1.52, s*.21, 2.29), (1.29, s*.36, 2.61), .105, 'white', .02, 7)
    ball((1.56, 0, 2.39), (.32, .19, .13), 'bud', (0, .39, 0), detail=1)
    m.part = 'Tail'
    rod((-1.08, 0, 1.58), (-1.51, 0, 1.19), .118, 'earth', .091, 7)
    ball((-1.57, 0, 1.01), (.17, .16, .38), 'moss', (0, .32, 0))
    for s in (-1, 1):
        side = '' if s < 0 else 'R'
        m.part = 'Ear'+side
        ball((1.23, s*.46, 2.34), (.185, .39, .104), 'bark', (.35*s, 0, .3*s))
        ball((1.23, s*.46, 2.4), (.121, .29, .074), 'horn', (.35*s, 0, .3*s), detail=1)
        for front in (1, -1):
            suffix = side + ('Rear' if front < 0 else '')
            x, y = front*.78, s*.36
            m.part = 'Thigh'+suffix
            rod((x, y, 1.26), (x, y, .64), .233, 'hide', .141, 9)
            ball((x, y, .64), (.161, .161, .17), 'horn', detail=1)
            m.part = 'Hoof'+suffix
            rod((x, y, .64), (x, y, .12), .134, 'horn', .103, 8)
            rod((x, y, .32), (x, y, .25), .141, 'leaf', n=8)
            box((x+.043, y, .096), (.37, .28, .192), 'earth', .043, taper=.82)
        m.part = 'Bag'+side
        box((-.18, s*.84, 1.41), (1.25, .73, .81), 'hide', .11, taper=1.08)
        box((-.18, s*.84, 1.74), (1.39, .86, .19), 'leaf', .059)
        box((-.18, s*.84, 1.834), (1.16, .65, .038), 'earth', .014)
        for x in (-.56, .2):
            box((x, s*1.217, 1.38), (.113, .089, .73), 'horn')
        m.part = 'Buckle'+side
        box((-.18, s*1.24, 1.5), (.33, .12, .43), 'gold')
        box((-.18, s*1.31, 1.49), (.18, .059, .21), 'mint')
        m.part = 'Cargo'+side
        for i, h in enumerate((.44, .7, .53)):
            x = -.53 + i*.35
            y = s*(.76+.149*(i % 2))
            rod((x, y, 1.81), (x, y, 1.81+h*.74), .206, 'crystal', .17, 5)
            rod((x, y, 1.81+h*.74), (x+.071, y, 1.81+h), .17, 'mint', .016, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'PackTrain'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', pack_train)
    export_realm.reset()
    model = pack_train()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'PackTrain', 'EMR_U01_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'PackTrain.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
