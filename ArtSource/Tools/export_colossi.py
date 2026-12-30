"""Stone bipeds of the Arcane Council. Metres, +X forward, +Z up."""
import json
from math import cos, pi, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model


def hoop(m, center, r, tube, tilt, metal, count=24):
    # Rotate the equatorial plane about Y. The two crowns slope in opposite directions.
    x, y, z = center
    points = [(x+r*cos(a)*cos(tilt), y+r*sin(a), z+r*cos(a)*sin(tilt))
              for a in (i*tau/count for i in range(count))]
    for i, point in enumerate(points):
        m.rod(points[i-1], point, tube, metal if i % 6 else 'crystal', n=6)


def colossus(titan):
    m = Model('ARC_U15_Mesh' if titan else 'ARC_U14_Mesh')
    box, rod = m.box, m.rod
    chest = 3.95 if titan else 3.18
    hip = 1.95 if titan else 1.61
    shoulder = 4.62 if titan else 3.53
    width = 1.83 if titan else 1.53
    pivots = dict(Body=(0, 0, chest))
    m.colliders = [((0, 0, chest*.7), (2.3, 2*width+1, chest*1.4))]
    box((0, 0, hip), (1.2, 2.12, .61), 'indigo', .14, taper=.87)
    rod((0, 0, hip+.14), (0, 0, chest-.74), .52, 'gold', .41, 10)
    box((.58, 0, hip), (.23, .81, .8), 'white', .085, taper=1.39)
    box((.71, 0, hip), (.13, .48, .48), 'lamp', .035, (pi/4, 0, 0))
    head = chest + (1.55 if titan else .98)
    box((0, 0, head), (.95, .97, .79), 'stone', .14, taper=.77)
    box((.18, 0, head+.21), (.76, 1.08, .35), 'white', .085, taper=.79)
    box((.47, 0, head-.05), (.13, .88, .21), 'indigo')
    box((.54, 0, head-.04), (.07, .69, .106), 'lamp', .02)
    # FBX import negates Blender Y. Use UE side labels throughout the rig.
    right = -width
    for sign, side in [(1, 'L'), (-1, 'R')]:
        y = sign*width
        leg = sign*(.8 if titan else .68)
        m.part = 'Body'
        rod((0, sign*.86, shoulder), (0, y, shoulder), .32, 'gold', n=8)
        m.part = 'Foot'+side
        pivots[m.part] = (0, leg, hip)
        rod((0, leg, .79), (-.21, leg, hip), .34, 'indigo', .44, 8)
        box((-.14, leg, hip-.38), (.98, .89, .76), 'stone', .12, taper=.83)
        rod((0, leg-.53, 1.04), (0, leg+.53, 1.04), .32, 'gold', n=8)
        box((.08, leg, .78), (1.03, .92, .96), 'white', .15, taper=.81)
        box((.58, leg, .91), (.18, .35, .66), 'indigo', .05, taper=1.25)
        box((.22, leg, .25), (1.62, 1.16, .5), 'stone', .11, taper=.81)
        for toe in (-.36, 0, .36):
            box((.84, leg+toe, .22), (.72, .34, .44), 'white', .075, taper=.73)
        m.part = 'Arm'+side
        pivots[m.part] = (0, y, shoulder)
        rod((0, y, shoulder), (.23, y, shoulder-1.24), .36, 'indigo', .29, 8)
        box((0, y, shoulder), (1.48, 1.19, 1.15), 'stone', .16, (.37*sign, 0, 0), .77)
        box((0, y+.13*sign, shoulder+.37), (1.39, .95, .51), 'gold', .11, (.37*sign, 0, 0), .79)
        box((0, y+.16*sign, shoulder+.49), (1.22, .77, .43), 'lamp', .09, (.37*sign, 0, 0), .77)
        rod((.23, y, shoulder-1.15), (1.15, y, shoulder-1.53), .42, 'white', .61, 8)
        rod((.98, y, shoulder-1.47), (1.12, y, shoulder-1.53), .62, 'gold', n=8)
        box((1.36, y, shoulder-1.59), (.78, 1.02, .64), 'stone', .11)
        for finger in (-.33, 0, .33):
            box((1.78, y+finger, shoulder-1.53), (.43, .3, .64), 'white', .07,
                (0, -.44 if titan else 0, 0))
        box((1.36, y-.51*sign, shoulder-1.28), (.39, .36, .64), 'white', .08)
    m.part = 'Body'
    if titan:
        center = (0, 0, chest)
        hoop(m, center, 1.13, .24, pi/2, 'white')
        hoop(m, (.18, 0, chest), 1.08, .079, pi/2, 'gold')
        m.sockets = dict(Focus=center, Emitter=(1.55, right, shoulder-1.21))
        pivots.update(Core=center, Gyro=center, Waist=(0, 0, 2.47),
                      CrownA=(0, 0, 5.93), CrownB=(0, 0, 5.93))
        m.part = 'Core'
        rod((0, 0, chest-.54), center, .024, 'rune', .38, 6)
        rod(center, (0, 0, chest+.54), .38, 'crystal', .024, 6)
        m.part = 'Gyro'
        hoop(m, center, .71, .07, .58, 'gold', 18)
        hoop(m, center, .68, .05, -.89, 'gold', 18)
        m.part = 'Waist'
        hoop(m, pivots[m.part], 1.19, .14, 0, 'gold')
        for index, name in enumerate(('CrownA', 'CrownB')):
            m.part = name
            hoop(m, pivots[name], 2.18-index*.26, .118, .43 if index else -.43, 'gold')
    else:
        box((0, 0, chest), (1.67, 2.31, 1.55), 'indigo', .18, taper=1.18)
        for sign in (-1, 1):
            box((.67, sign*.7, chest), (.75, 1.04, 1.36), 'white', .15, (.31*sign, 0, 0), 1.22)
        rod((.88, 0, chest), (1.09, 0, chest), .43, 'gold', .35, 6)
        rod((1.09, 0, chest), (1.29, 0, chest), .32, 'crystal', .04, 6)
        pivots.update(Shield=(1.1, 2.18, 2.45), Spear=(1.93, right, 2.))
        m.sockets = dict(Shield=(2.19, 2.18, 2.45), Fist=pivots['Spear'])
        m.part = 'Shield'
        y, z = 2.18, 2.45
        rod((1.91, y, z), (2.18, y, z), 1.83, 'gold', n=24)
        rod((2.18, y, z), (2.22, y, z), 1.67, 'indigo', n=24)
        for i in range(16):
            a = i*tau/16
            rod((2.26, y+.46*cos(a), z+.46*sin(a)), (2.25, y+1.61*cos(a), z+1.61*sin(a)),
                .083, 'gold' if i % 4 == 0 else 'white', .29, 4)
        rod((2.22, y, z), (2.48, y, z), .69, 'gold', .57, 12)
        rod((2.48, y, z), (2.72, y, z), .49, 'crystal', .21, 6)
        m.part = 'Spear'
        rod((1.57, right, 2.), (2.32, right, 2.), .14, 'gold', .21, 8)
        rod((2.32, right, 2.), (2.71, right, 2.), .15, 'crystal', .34, 5)
        rod((2.71, right, 2.), (3.95, right, 2.), .34, 'white', .018, 5)
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for titan, folder in [(False, 'Sentinel'), (True, 'Titan')]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: colossus(titan)[0])
        model, pivots = colossus(titan)
        anchors = {'Core': 'Focus', 'ArmR': 'Emitter'} if titan else {'Shield': 'Shield', 'ArmR': 'Fist'}
        for name, pivot in pivots.items():
            export_realm.reset()
            socket = anchors.get(name)
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         {socket: model.sockets[socket]} if socket else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
