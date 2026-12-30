"""Federation optical walker, authored in metres, +X forward."""
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model


def walker():
    m = Model('FED_U12_Mesh')
    m.pivots = {'Body': (0, 0, 1.54), 'Cannon': (.02, -.65, 1.89)}
    m.sockets = {'Muzzle': (1.49, -.65, 1.89)}
    m.colliders = [((0, 0, 1.39), (.84, 1.14, 2.72))]
    box, rod = m.box, m.rod
    box((0, 0, 1.54), (.49, .85, .31), 'graphite', .07, taper=.82)
    rod((0, 0, 1.61), (0, 0, 2.09), .23, 'steel', .32)
    box((0, 0, 2.18), (.71, .94, .72), 'steel', .11, taper=1.19)
    box((.33, 0, 2.24), (.34, .85, .52), 'ceramic', .08, (0, .24, 0), 1.12)
    box((.517, 0, 2.29), (.055, .52, .117), 'lamp', .02, (0, .24, 0))
    box((.16, 0, 2.67), (.56, .49, .41), 'graphite', .08, taper=.87)
    box((.40, 0, 2.69), (.12, .43, .13), 'lamp')
    box((.17, 0, 2.85), (.64, .53, .16), 'ceramic', .07, taper=.76)
    for sign, side in ((1, 'L'), (-1, 'R')):
        y = sign * .31
        arm = sign * .65
        m.part = 'Body'
        box((-.43, y, 2.23), (.38, .28, .86), 'graphite', .06, (0, -.18, 0))
        for z in (2.21, 2.34, 2.47):
            box((-.63-(z-2.21)*.18, y, z), (.07, .205, .051), 'orange')
        rod((0, y, 2.35), (0, arm, 2.35), .19, 'graphite')
        rod((0, arm, 2.38), (.02, arm, 1.89), .168, 'steel', .125)
        if side == 'L':
            box((.15, arm, 1.72), (.36, .33, .58), 'ceramic', .065, (0, -.49, 0))
            box((.31, arm, 1.42), (.29, .26, .27), 'graphite')
        m.part = 'Shoulder'+side
        m.pivots[m.part] = (0, arm, 2.58)
        box((0, arm, 2.58), (1.19, .59, .145), 'ceramic', .052, (0, 0, -.19*sign), .91)
        box((0, arm, 2.50), (1.09, .53, .05), 'glass', .02, (0, 0, -.19*sign))
        box((-.12, arm+.012*sign, 2.66), (.28, .5, .036), 'lamp', .012, (0, 0, -.19*sign))
        box((.38, arm-.07*sign, 2.66), (.09, .46, .033), 'orange', .01, (0, 0, -.19*sign))
        m.part = 'Thigh'+side
        m.pivots[m.part] = (0, y, 1.54)
        rod((0, y, 1.54), (.23, y, .87), .196, 'steel', .14)
        box((.16, y, 1.21), (.39, .35, .54), 'ceramic', .065, (0, -.33, 0), 1.08)
        m.part = 'Shin'+side
        m.pivots[m.part] = (.23, y, .87)
        rod((.23, y-.218, .87), (.23, y+.218, .87), .175, 'graphite')
        rod((.23, y, .87), (0, y, .2), .161, 'steel', .107)
        rod((.23, y+.213*sign, .87), (.23, y+.232*sign, .87), .112, 'orange')
        m.part = 'Greave'+side
        m.pivots[m.part] = (.269, y, .58)
        box((.269, y, .58), (.09, .37, .614), 'ceramic', .03, (0, .33, 0), 1.19)
        box((.219, y, .59), (.04, .35, .57), 'glass', .015, (0, .33, 0))
        m.part = 'Foot'+side
        m.pivots[m.part] = (0, y, .2)
        box((.08, y, .075), (.73, .43, .15), 'graphite')
        box((.075, y, .18), (.69, .41, .18), 'steel', .05, taper=.65)
        box((.347, y, .145), (.19, .397, .121), 'orange')
    m.part = 'Cannon'
    box((.35, -.65, 1.89), (.94, .42, .418), 'graphite', .08)
    for dy in (-.195, .195):
        box((.46, -.65+dy, 1.93), (.85, .086, .36), 'ceramic', .03)
    box((.51, -.65, 2.11), (.41, .19, .047), 'lamp')
    rod((.8, -.65, 1.89), (1.39, -.65, 1.89), .155, 'steel', .121, 12)
    rod((1.27, -.65, 1.89), (1.468, -.65, 1.89), .147, 'orange', n=12)
    rod((1.468, -.65, 1.89), m.sockets['Muzzle'], .098, 'graphite', n=12)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Optical'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', walker)
    model = walker()
    for name, pivot in model.pivots.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'Optical', 'FED_U12_',
                     model.sockets if name == 'Cannon' else None)
    entry['Pivots'] = model.pivots
    (export_realm.OUT / 'Optical.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
