"""TAI_U01. Bamboo joints, jade axles and square gathering basket, metres."""
from math import pi
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.24), Basket=(-.86, 0, 1.46), Cargo=(-.86, 0, 2.32),
              Latch=(-1.52, 0, 2.18), Arm=(.16, .74, 2.04), Hand=(.45, .78, 1.18),
              Thigh=(0, .38, 1.23), Foot=(.09, .38, .68))


def puppet():
    m = Model('TAI_U01_Mesh')
    m.sockets = dict(Cargo=PIVOTS['Cargo'])
    m.colliders = [((-.22, 0, 1.35), (2.26, 2.04, 2.7))]
    box, rod = m.box, m.rod
    box((0, 0, 1.29), (.73, 1.11, .35), 'bark', .07)
    box((.08, 0, 1.75), (.72, .94, .91), 'white', .09, taper=1.2)
    box((.46, 0, 1.84), (.14, .59, .56), 'mint', .04, (pi/4, 0, 0))
    rod((.13, -.93, 2.04), (.13, .93, 2.04), .24, 'mint', n=10)
    rod((.19, 0, 2.14), (.19, 0, 2.36), .21, 'wood')
    box((.21, 0, 2.56), (.66, .82, .58), 'bark', .11)
    box((.55, 0, 2.56), (.05, .64, .13), 'lamp', .02)
    rod((.21, 0, 2.79), (.21, 0, 2.93), .72, 'white', .47, 8)
    rod((.21, 0, 2.91), (.21, 0, 3.12), .52, 'mint', .17, 8)
    rod((.21, 0, 3.11), (.21, 0, 3.29), .13, 'signal', .08, 6)
    m.part = 'Basket'
    box((-.86, 0, 1.54), (1.1, 1.52, .2), 'bark')
    for i in range(5):
        z = 1.69+i*.185
        w = .51+.031*i
        for s in (-1, 1):
            box((-.86+s*w, 0, z), (.11, 2*w+.46, .17), 'wood', .03)
            box((-.86, s*(w+.20), z), (2*w, .12, .17), 'wood', .03)
    for i in range(2):
        z, w = (1.68, .53) if i == 0 else (2.53, .69)
        for side in (-1, 1):
            box((-.86+side*w, 0, z), (.15, 2*w+.55, .13), 'mint', .03)
            box((-.86, side*(w+.2), z), (2*w, .16, .13), 'mint', .03)
            rod((-.86+side*.53, -.77, 1.54), (-.86+side*.68, -.94, 2.58), .058, 'bark', n=6)
            rod((-.86+side*.53, .77, 1.54), (-.86+side*.68, .94, 2.58), .058, 'bark', n=6)
    m.part = 'Latch'
    rod((-1.54, -.25, 2.18), (-1.54, .25, 2.18), .084, 'gold')
    box((-1.61, 0, 2.03), (.12, .31, .38), 'signal', .04)
    m.part = 'Cargo'
    for x, y, r, h in ((-.86, 0, .32, 1.08), (-.64, .42, .21, .71), (-1.07, -.38, .24, .84)):
        rod((x, y, 2.09), (x, y, 2.32+h*.58), r*.61, 'crystal', r, 5)
        rod((x, y, 2.32+h*.58), (x, y, 2.32+h), r, 'lamp', .015, 5)
    for s in (1, -1):
        suffix = '' if s == 1 else 'Far'
        m.part = 'Thigh'+suffix
        rod((0, s*.38, 1.26), (.09, s*.38, .68), .21, 'wood', .16, 8)
        rod((.09, s*.14, .68), (.09, s*.62, .68), .19, 'mint', n=8)
        m.part = 'Foot'+suffix
        rod((.09, s*.38, .68), (-.03, s*.38, .22), .15, 'bark', .2, 7)
        box((.11, s*.38, .14), (.8, .49, .28), 'wood', .055, taper=.81)
        box((.35, s*.38, .22), (.34, .51, .18), 'white', .055)
        m.part = 'Arm'+suffix
        rod((.16, s*.74, 2.04), (.45, s*.78, 1.18), .18, 'wood', .135, 8)
        for i in range(3):
            z = 1.39+i*.25
            x = .45-(z-1.18)*.337
            rod((x, s*.76, z), (x-.024, s*.76, z+.065), .185, 'moss', n=8)
        rod((.16, s*.93, 2.04), (.16, s*1.08, 2.04), .23, 'lamp', .17, 8)
        m.part = 'Hand'+suffix
        rod((.45, s*.78, 1.18), (1.22, s*.48, 1.35), .145, 'wood', .2, 8)
        rod((.45, s*.58, 1.18), (.45, s*.98, 1.18), .18, 'mint', n=8)
        box((1.28, s*.46, 1.39), (.35, .33, .31), 'mint', .065)
        for j in range(3):
            box((1.48, s*(.33+.13*j), 1.5), (.34, .085, .17), 'bark', .025, (0, -.5, 0))
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Puppet'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', puppet)
    export_realm.reset()
    model = puppet()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Puppet', 'TAI_U01_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Puppet.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
