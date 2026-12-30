"""Taiyue heavy walker. Metres, +X forward, separate shoulder and shield hinges."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model


def taiyue():
    m = Model('FED_U14_Mesh')
    m.sockets = dict(Muzzle=(2.69, -1.38, 2.91), Shield=(.91, 0, 3.19))
    m.pivots = dict(Body=(0, 0, 2.16))
    m.colliders = [((0, 0, 2.18), (1.66, 2.15, 4.3))]
    box, rod = m.box, m.rod
    box((0, 0, 2.16), (.96, 1.78, .63), 'graphite', .12, taper=.87)
    rod((0, 0, 2.28), (0, 0, 2.8), .63, 'track', .79, 12)
    box((0, 0, 3.19), (1.47, 1.93, 1.46), 'steel', .19, taper=1.12)
    box((.615, 0, 3.24), (.51, 1.79, 1.09), 'ceramic', .13, (0, .12, 0), 1.08)
    rod((.81, 0, 3.19), (.935, 0, 3.19), .378, 'graphite', n=6)
    rod((.935, 0, 3.19), (.955, 0, 3.19), .283, 'glass', n=6)
    for w, h in ((.36, .09), (.09, .36)):
        box((.969, 0, 3.19), (.034, w, h), 'lamp', .01)
    box((.16, 0, 4.06), (1.03, .9, .69), 'graphite', .12, taper=.83)
    box((.63, 0, 4.08), (.13, .84, .164), 'lamp')
    box((.19, 0, 4.41), (1.11, 1.01, .22), 'ceramic', .08, taper=.8)
    for s, side in ((1, 'L'), (-1, 'R')):
        y, arm = .59*s, 1.38*s
        m.part = 'Body'
        box((-.88, y, 3.3), (.52, .66, 1.68), 'graphite', .09)
        for i in range(5):
            box((-1.15, y, 3.09+i*.18), (.075, .48, .07), 'orange', .02)
        rod((0, y, 3.52), (0, arm, 3.52), .41, 'track')
        m.part = 'Shoulder'+side
        m.pivots[m.part] = (0, arm, 3.59)
        box((0, arm, 3.73), (1.79, 1.28, 1.11), 'ceramic', .125, taper=.94)
        box((-.22, arm, 4.296), (.45, 1.14, .073), 'lamp', .028)
        box((.53, arm, 4.296), (.16, 1.14, .073), 'orange', .025)
        box((.886, arm, 3.79), (.077, .92, .42), 'graphite')
        for dy in (-.28, 0, .28):
            box((.933, arm+dy, 3.8), (.05, .12, .24), 'orange', .018)
        rod((0, arm, 3.4), (0, arm, 2.91), .32, 'steel')
        m.part = 'Plate'+side
        m.pivots[m.part] = (.71, 1.98*s, 3.72)
        box((.04, 2.056*s, 3.72), (1.54, .21, 1.13), 'graphite', .083)
        box((.05, 2.16*s, 3.72), (1.39, .094, .956), 'steel')
        rod((.04, 2.18*s, 3.72), (.04, 2.265*s, 3.72), .43, 'glass', n=6)
        rod((.04, 2.265*s, 3.72), (.04, 2.29*s, 3.72), .287, 'lamp', n=6)
        m.part = 'Gun'+side
        m.pivots[m.part] = (0, arm, 2.91)
        box((.22, arm, 2.91), (1.79, .97, .74), 'graphite', .10)
        box((.43, arm, 2.92), (1.14, 1.005, .61), 'steel', .10)
        rod((.91, arm, 2.91), (2.43, arm, 2.91), .313, 'track', .211, 12)
        for x in (1.16, 1.45, 1.74):
            rod((x, arm, 2.91), (x+.154, arm, 2.91), .332, 'ceramic', n=10)
        rod((2.16, arm, 2.91), (2.63, arm, 2.91), .315, 'graphite', n=8)
        rod((2.32, arm, 2.91), (2.47, arm, 2.91), .326, 'orange', n=8)
        rod((2.63, arm, 2.91), (2.69, arm, 2.91), .195, 'steel', n=8)
        m.part = 'Thigh'+side
        m.pivots[m.part] = (0, y, 2.16)
        rod((0, y, 2.16), (.32, y, 1.25), .382, 'graphite', .28)
        box((.19, y, 1.73), (.79, .76, .756), 'steel', .097, (0, -.33, 0))
        m.part = 'Shin'+side
        m.pivots[m.part] = (.32, y, 1.25)
        rod((.32, y-.434, 1.25), (.32, y+.434, 1.25), .312, 'graphite')
        rod((.32, y+.43*s, 1.25), (.32, y+.45*s, 1.25), .191, 'orange')
        rod((.32, y, 1.25), (0, y, .34), .296, 'steel', .24)
        box((.35, y, .94), (.583, .777, .985), 'ceramic', .076, (0, .33, 0), .87)
        box((.651, y, 1.04), (.074, .683, .16), 'orange', .026, (0, .33, 0))
        m.part = 'Foot'+side
        m.pivots[m.part] = (0, y, .34)
        box((.15, y, .115), (1.37, .945, .23), 'graphite', .069)
        box((.15, y, .343), (1.30, .928, .31), 'steel', .074, taper=.77)
        for dy in (-.224, .224):
            box((.698, y+dy, .266), (.327, .369, .19), 'track', .054)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'Taiyue'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', taiyue)
    model = taiyue()
    for name, pivot in model.pivots.items():
        export_realm.reset()
        sockets = {k: v for k, v in model.sockets.items()
                   if name == {'Muzzle': 'GunR', 'Shield': 'Body'}[k]}
        export_piece(model, name, [name], pivot, 'Taiyue', 'FED_U14_', sockets)
    entry['Pivots'] = model.pivots
    (export_realm.OUT / 'Taiyue.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
