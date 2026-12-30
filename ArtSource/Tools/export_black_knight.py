"""NGT_U06. Heavy mount and coffin shield, metre space."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

PIVOTS = dict(Body=(0, 0, 1.68), Neck=(1.08, 0, 1.92), Rider=(-.12, 0, 2.22),
              Shield=(.53, 1.08, 2.47), Corner=(1.04, 1.12, 3.04),
              Spike=(1.09, 1.09, 2.55), Rib=(.16, 1.12, 2.49),
              Thigh=(1.02, .48, 1.61), Hoof=(1.02, .48, .65))


def black_knight():
    m = Model('NGT_U06_Mesh')
    m.sockets = dict(Hand_R=(.57, -.55, 2.51), Shield=PIVOTS['Shield'])
    m.colliders = [((0, 0, 1.51), (3.6, 1.89, 3.02))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    ball((0, 0, 1.65), (1.82, .728, .797), 'graphite')
    ball((-1.02, 0, 1.68), (.88, .79, .76), 'basalt')
    rod((-1.63, 0, 1.84), (-2.22, 0, .71), .264, 'dusk', .063, 8)
    box((-.12, 0, 2.157), (1.44, 1.48, .276), 'ironrust', .077)
    for s in (-1, 1):
        for i in range(5):
            x = 1.338-.639*i
            box((x, s*.682, 1.758), (.814, .251, 1.056), 'basalt' if i%2 else 'dusk',
                .101, (s*.26, -.176, 0), .78)
            rod((x-.281, s*.817, 1.457), (x+.324, s*.817, 1.544), .044, 'horn', n=6)
        for end in (-1, 1):
            x, y = end*1.02, s*.48
            key = '' if end == s == 1 else f'{end}_{s}'
            m.part = 'Thigh'+key
            rod((x, y, 1.61), (x, y, .65), .348, 'basalt', .233, 8)
            ball((x, y, .65), (.242, .227, .238), 'dusk', detail=1)
            m.part = 'Hoof'+key
            rod((x, y, .65), (x, y, .197), .152, 'graphite', .174, 8)
            rod((x, y, .38), (x, y, .241), .19, 'ironrust', .222, 8)
            box((x+.064, y, .133), (.528, .445, .266), 'graphite', .069, taper=.77)
        m.part = 'Body'
    m.part = 'Neck'
    rod((1.08, 0, 1.79), (1.587, 0, 2.723), .568, 'basalt', .338, 9)
    ball((1.852, 0, 2.522), (.622, .418, .501), 'dusk', (0, .641, 0))
    rod((1.843, 0, 2.529), (2.364, 0, 2.024), .343, 'graphite', .236, 8)
    for s in (-1, 1):
        rod((1.584, s*.175, 2.796), (1.497, s*.277, 3.197), .122, 'horn', .016, 6)
        ball((2.074, s*.355, 2.598), (.128, .054, .062), 'coldwick', detail=1)
        rod((2.25, s*.225, 2.174), (1.27, s*.402, 2.049), .047, 'ironrust', n=6)
    box((1.925, 0, 2.846), (.812, .516, .137), 'horn', .04, (0, .652, 0))
    m.part = 'Rider'
    rod((-.12, 0, 2.22), (-.15, 0, 3.071), .335, 'basalt', .492, 8)
    for s in (-1, 1):
        rod((-.12, s*.26, 2.34), (.301, s*.821, 2.021), .204, 'graphite', .172)
        rod((.301, s*.821, 2.021), (.169, s*.859, 1.432), .173, 'basalt', .127)
        box((.28, s*.859, 1.432), (.481, .286, .21), 'horn', .054)
        ball((-.158, s*.477, 3.014), (.413, .327, .276), 'dusk')
        box((-.141, s*.542, 3.174), (.595, .445, .16), 'lamp', .061, (-s*.32, 0, 0))
        rod((-.091, s*.477, 2.996), (.182, s*.632, 2.592), .175, 'graphite', .132)
    rod((.182, -.632, 2.592), (.57, -.55, 2.51), .144, 'horn', .108)
    rod((.57, -.55, 2.51), (1.415, -.363, 2.08), .038, 'ironrust', n=6)
    rod((-.15, 0, 3.124), (-.15, 0, 3.656), .343, 'basalt', .285, 8)
    box((.15, 0, 3.456), (.084, .459, .071), 'coldwick', .014)
    rod((-.15, 0, 3.647), (-.277, 0, 3.982), .312, 'dusk', .047, 8)
    m.part = 'Shield'
    outline = [(-.15, 1.231), (1.21, 1.231), (1.398, 2.73), (1.061, 3.521), (-.01, 3.521), (-.336, 2.73)]
    for y, scale, mat in ((1.1, 1., 'horn'), (1.207, .901, 'basalt'), (1.29, .76, 'dusk')):
        m.add([(.53+(x-.53)*scale, plane, 2.47+(z-2.47)*scale)
               for plane in (y+.075, y-.071) for x, z in outline], prism(6, 2), mat)
    box((.53, 1.402, 2.418), (.162, .109, 1.593), 'horn', .025)
    box((.53, 1.416, 2.713), (.893, .108, .161), 'horn', .024)
    box((.53, 1.488, 2.713), (.253, .09, .253), 'coldwick', .019, (0, .785, 0))
    m.part = 'Corner'
    rod((1.04, 1.12, 3.04), (1.224, 1.12, 3.686), .197, 'ironrust', .015, 6)
    m.part = 'Spike'
    rod((1.09, 1.09, 2.55), (2.065, 1.09, 2.55), .134, 'horn', .005, 7)
    rod((1.893, 1.09, 2.55), (1.644, 1.09, 2.789), .097, 'horn', .014, 6)
    for end in (1, -1):
        for j in range(3):
            m.part = 'Rib' if end == 1 and j == 1 else f'Rib{end}_{j}'
            x = .53-.37*end
            z = 2.49+(j-1)*.359
            rod((x, 1.12, z), (x-.646*end, .954, z), .093, 'horn', .062, 7)
            rod((x-.646*end, .954, z), (x-.932*end, .533, z-.085), .074, 'coldwick', .009, 6)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'BlackKnight'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', black_knight)
    export_realm.reset()
    model = black_knight()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'BlackKnight', 'NGT_U06_')
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'BlackKnight.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
