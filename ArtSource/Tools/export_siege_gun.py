"""FED_U08 in travelling pose. Split the gun, outriggers and suspension at their pivots."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_rail_tank import add_track
from realm_geometry import Model

PIVOT = (-.78, 0, 2.02)
HINGE = (1.32, 1.87, 1.23)
PIVOTS = dict(Body=(0, 0, 0), Turret=PIVOT, Barrel=PIVOT, Track=(0, 1.43, .50),
              Link=(-2., 1.43, .95), Arm=(-1.32, 1.87, 1.23),
              Jack=(-.32, 1.87, 1.23), Foot=(-.32, 1.87, .73))


def siege():
    m = Model('FED_U08_Mesh')
    m.sockets = dict(Muzzle=(5.24, 0, 2.02), Turret=PIVOT,
                     Brace_L=HINGE, Brace_R=(1.32, -1.87, 1.23))
    m.colliders = [((0, 0, .81), (4.9, 3.73, 1.58))]
    box, rod = m.box, m.rod
    box((0, 0, .78), (4.56, 2.23, .84), 'graphite', .18)
    box((0, 0, 1.24), (5.06, 3.51, .34), 'steel', .13, taper=.91)
    box((1.49, 0, 1.39), (1.97, 2.19, .38), 'ceramic', .15, (0, .14, 0), .90)
    box((1.72, 0, 1.56), (.56, 1.44, .23), 'graphite', .08)
    for i in range(6):
        box((-2.34 + .13*i, 0, 1.43), (.07, 1.64, .12), 'graphite')
    rod((-.78, 0, 1.37), (-.78, 0, 1.61), 1.02, 'track', n=16)
    for s in (1, -1):
        suffix = '' if s == 1 else 'R'
        m.part = 'Body'
        box((1.75, s*.44, 1.78), (.47, .19, .51), 'orange', .055)
        box((1.84, s*1.39, 1.43), (1.16, .62, .32), 'ceramic', .10)
        box((1.83, s*1.39, 1.60), (.83, .26, .07), 'lamp')
        box((-1.62, s*1.37, 1.49), (1.50, .63, .31), 'ceramic', .1)
        box((-1.94, s*1.39, 1.66), (.32, .48, .08), 'orange')
        box((.19, s*1.34, 1.48), (1.73, .57, .18), 'graphite')
        for i in range(6):
            box((-.46+i*.25, s*1.34, 1.58), (.11, .47, .12), 'track')
        add_track(m, s, suffix)
        for end in (-1, 1):
            label = suffix + ('Front' if end > 0 else '')
            m.part = 'Body'
            box((end*1.32, s*1.72, 1.21), (.52, .65, .42), 'steel', .09)
            rod((end*1.32, s*1.87, .97), (end*1.32, s*1.87, 1.60), .23, 'orange', n=12)
            m.part = 'Arm' + label
            box((end*.82, s*1.87, 1.23), (1., .32, .28), 'steel')
            box((end*.94, s*1.87, 1.39), (.61, .33, .14), 'ceramic')
            box((end*.54, s*1.87, 1.39), (.12, .34, .12), 'orange')
            m.part = 'Jack' + label
            rod((end*.32, s*1.87, .73), (end*.32, s*1.87, 1.23), .117, 'track', n=10)
            m.part = 'Foot' + label
            box((end*.32, s*1.87, .73), (.53, .59, .18), 'graphite')
            box((end*.32, s*1.87, .84), (.48, .52, .12), 'orange')
            rod((end*.32, s*1.87, .87), (end*.32, s*1.87, 1.52), .212, 'steel', n=10)
            rod((end*.32, s*1.87, 1.52), (end*.32, s*1.87, 1.58), .16, 'orange', n=10)
        m.part = 'Turret'
        box((-.81, s*.68, 1.88), (1.66, .48, .81), 'ceramic', .13, taper=.76)
        box((-.97, s*.68, 2.30), (.79, .23, .08), 'lamp')
    rod((-.78, -.92, 2.02), (-.78, .92, 2.02), .28, 'steel', n=12)
    m.part = 'Barrel'
    box((-.89, 0, 2.02), (1.82, .94, .74), 'graphite', .11)
    box((-.99, 0, 2.41), (.89, .72, .14), 'steel')
    for i in range(3):
        box((-1.29+i*.28, 0, 2.49), (.1, .56, .06), 'orange')
    rod((-.10, 0, 2.02), (4.86, 0, 2.02), .32, 'steel', .206, n=16)
    rod((.13, 0, 2.02), (1.56, 0, 2.02), .375, 'ceramic', .33, n=12)
    for x in (.15, 1.53, 3.94):
        rod((x, 0, 2.02), (x+.16, 0, 2.02), .39 if x < 2 else .259, 'orange', n=12)
    box((4.79, 0, 2.02), (.89, .67, .62), 'graphite', .1)
    for s in (1, -1):
        box((4.78, s*.31, 2.02), (.68, .16, .53), 'ceramic')
    rod((5.19, 0, 2.02), (5.24, 0, 2.02), .213, 'glass', n=14)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'SiegeGun'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', siege)
    export_realm.reset()
    model = siege()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'SiegeGun', 'FED_U08_')
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'SiegeGun.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
