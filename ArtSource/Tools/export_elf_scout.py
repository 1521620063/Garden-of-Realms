"""EMR_U02. Short bow, swept flight feathers and a leaf mantle in metres."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.11), Head=(.03, 0, 1.86), Plume=(-.09, 0, 2.28),
              Thigh=(0, -.165, 1.11), Boot=(.065, -.165, .6), Bow=(.7, .21, 1.59),
              Arrow=(.7, .21, 1.59), String=(.38, .21, 1.59), Arm=(0, .32, 1.71),
              Bracer=(.34, .36, 1.52))


def elf_scout():
    m = Model('EMR_U02_Mesh')
    m.sockets = dict(Arrow=PIVOTS['Arrow'], Sensor=(.25, 0, 2.07))
    m.colliders = [((0, 0, 1.18), (.86, .97, 2.36))]
    box, rod, ball = m.box, m.rod, m.ball
    rod((0, 0, .91), (0, 0, 1.3), .38, 'moss', .23, 10)
    rod((0, 0, 1.22), (0, 0, 1.79), .22, 'hide', .32, 9)
    rod((0, 0, 1.21), (0, 0, 1.32), .29, 'bark')
    box((.29, 0, 1.27), (.08, .23, .15), 'gold')
    rod((0, 0, 1.67), (0, 0, 1.86), .47, 'leaf', .24, 9)
    for i in (-1, 0, 1):
        ball((-.34, i*.24, 1.49), (.17, .22, .56), 'moss' if i else 'leaf', (i*.23, .46, 0))
    rod((-.42, -.16, 1.07), (-.34, -.42, 1.91), .119, 'wood', .176, 8)
    for i in (-1, 0, 1):
        rod((-.35+i*.072, -.41, 1.87), (-.34+i*.12, -.51, 2.22), .021, 'horn', .049, 5)
    m.part = 'Head'
    ball((.03, 0, 2.064), (.263, .231, .295), 'horn')
    ball((-.044, 0, 2.207), (.31, .273, .24), 'moss')
    rod((.008, 0, 2.149), (.008, 0, 2.21), .287, 'gold', n=12)
    for s in (-1, 1):
        rod((0, s*.187, 2.03), (-.227, s*.482, 2.2), .111, 'horn', .017, 6)
        ball((.269, s*.088, 2.076), (.032, .048, .043), 'graphite', detail=1)
    m.part = 'Plume'
    for i in (-1, 0, 1):
        y = i*.255
        h = 3.35-abs(i)*.24
        rod((-.09, 0, 2.28), (-.34, y, h), .042, 'gold', .014, 6)
        ball((-.23, y*.56, 2.34+(h-2.34)*.56), (.145, .106, (h-2.34)*.56),
             'lamp' if not i else 'bud', (-i*.31, -.24, 0))
    for s in (-1, 1):
        suffix = '' if s == -1 else 'L'
        m.part = 'Thigh'+suffix
        rod((0, s*.165, 1.11), (.065, s*.165, .6), .157, 'hide', .105, 9)
        m.part = 'Boot'+suffix
        rod((.065, s*.165, .624), (-.03, s*.165, .135), .125, 'moss', .092)
        rod((.064, s*.165, .546), (.075, s*.165, .616), .137, 'gold', .15, 8)
        box((.048, s*.165, .096), (.389, .203, .186), 'earth', .043, taper=.74)
        rod((.143, s*.165, .077), (.301, s*.165, .137), .085, 'leaf', .03, 7)
    m.part = 'Arm'
    rod((0, .32, 1.71), (.34, .36, 1.52), .136, 'leaf', .098)
    m.part = 'Bracer'
    rod((.34, .36, 1.52), (.7, .21, 1.59), .119, 'bark', .071)
    rod((.54, .277, 1.56), (.6, .251, 1.57), .114, 'gold', .1)
    ball((.7, .21, 1.59), (.09, .102, .103), 'horn')
    m.part = 'OtherArm'
    rod((0, -.32, 1.71), (.21, -.4, 1.39), .136, 'leaf', .098)
    rod((.21, -.4, 1.39), (.38, .21, 1.59), .1, 'bark', .065)
    m.part = 'Bow'
    for s in (-1, 1):
        pts = [(.7, .21, 1.59), (.72, .21, 1.59+s*.25), (.59, .21, 1.59+s*.54),
               (.38, .21, 1.59+s*.83), (.42, .21, 1.59+s*.95)]
        for i, (a, b) in enumerate(zip(pts, pts[1:])):
            rod(a, b, .062-i*.005, 'gold' if i in (0, 3) else 'wood', .053-i*.005, 8)
    for s in (1, -1):
        m.part = 'String' if s == 1 else 'StringBottom'
        rod((.38, .21, 1.59), (.38, .21, 1.59+s*.83), .013, 'white', n=6)
    m.part = 'Arrow'
    rod((.38, .21, 1.59), (1.22, .21, 1.59), .034, 'horn', n=6)
    rod((1.19, .21, 1.59), (1.47, .21, 1.59), .119, 'mint', .005, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'ElfScout'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', elf_scout)
    export_realm.reset()
    model = elf_scout()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'ElfScout', 'EMR_U02_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'ElfScout.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
