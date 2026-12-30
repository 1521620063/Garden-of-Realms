"""EMR_U08. Timber siege beast with a counterweighted throwing arm, metre space."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.6), Hoof=(1.25, .87, 1.42), Frame=(0, 0, 2.26),
              Arm=(-.25, 0, 3.58), Weight=(.87, 0, 3.42), Rope=(-2.73, .43, 4.45),
              Rock=(-2.87, 0, 4.21))


def timber_beast():
    m = Model('EMR_U08_Mesh')
    m.sockets = dict(Sling=PIVOTS['Rock'])
    m.colliders = [((0, 0, 1.43), (4.57, 2.83, 2.86))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    ball((-.1, 0, 1.56), (2.34, 1.35, 1.06), 'hide')
    ball((1.99, 0, 1.63), (1.12, .86, .83), 'earth')
    box((2.79, 0, 1.37), (.93, 1.18, .84), 'bark', .2, taper=.76)
    for s in (-1, 1):
        ball((2.47, .684*s, 1.85), (.128, .107, .103), 'amber', detail=1)
        rod((2.42, .52*s, 1.29), (3.06, .94*s, 1.15), .167, 'horn', .127)
        rod((3.06, .94*s, 1.15), (3.54, 1.24*s, 1.81), .13, 'horn', .018)
        for i in range(4):
            x = 1.27-i*.83
            box((x, 1.19*s, 1.88), (.984, .334, 1.23), 'leaf' if i%2 else 'moss',
                .096, (-s*.29, -.21, 0), .78)
            rod((x-.42, s*1.52, 1.42), (x+.44, s*1.52, 1.61), .064, 'gold')
        box((.18, s*1.515, 1.96), (.55, .117, .55), 'lamp', .044, (0, .785, 0))
        for end in (-1, 1):
            x, y = end*1.25, s*.87
            m.part = 'Hoof' if s == 1 and end == 1 else f'Hoof{s}_{end}'
            rod((x, y, 1.66), (x, y, .28), .57, 'hide', .425)
            rod((x, y, .62), (x, y, .42), .495, 'gold', .476)
            box((x+.067, y, .233), (1.03, .933, .466), 'earth', .095, taper=.87)
        m.part = 'Body'
    m.part = 'Frame'
    box((-.15, 0, 2.412), (3.72, 2.67, .33), 'bark', .085)
    for s in (-1, 1):
        y = s*1.099
        for x in (-1.86, 1.52):
            rod((x, y, 2.42), (-.25, y, 3.58), .214, 'wood', .16, 8)
        rod((-1.98, y, 2.56), (1.68, y, 2.56), .154, 'moss')
        rod((-.25, y, 3.58), (-.25, s*1.41, 3.58), .322, 'gold', .249)
    rod((-.25, -1.2, 3.58), (-.25, 1.2, 3.58), .162, 'steel')
    m.part = 'Arm'
    rod((.87, 0, 3.42), (-2.73, 0, 4.03), .255, 'bark', .18, 8)
    for s in (-1, 1):
        rod((-.25, s*.21, 3.58), (-2.73, s*.43, 4.45), .14, 'wood', .112, 8)
        rod((-2.73, s*.43, 4.45), (-2.73, 0, 4.03), .107, 'gold')
    for i in range(3):
        x = -1.05-.41*i
        rod((x, 0, 3.57-x*.17), (x-.13, 0, 3.59-x*.17), .273, 'gold')
    m.part = 'Weight'
    for s in (-1, 1):
        rod((.87, 0, 3.42), (.87, s*.459, 2.991), .069, 'horn')
    box((.87, 0, 2.929), (.81, 1.18, .631), 'slate', .099, taper=.8)
    box((.87, 0, 2.929), (.88, .217, .707), 'gold', .047)
    m.part = 'Rock'
    ball((-2.87, 0, 4.21), (.529, .51, .496), 'stone')
    m.part = 'Rope'
    rod((-2.73, .43, 4.45), (-2.87, .31, 3.84), .054, 'horn', n=7)
    m.part = 'RopeR'
    rod((-2.73, -.43, 4.45), (-2.87, -.31, 3.84), .054, 'horn', n=7)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'TimberBeast'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', timber_beast)
    export_realm.reset()
    model = timber_beast()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'TimberBeast', 'EMR_U08_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'TimberBeast.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
