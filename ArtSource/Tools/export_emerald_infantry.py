"""Emerald village infantry. All dimensions are metres before FBX conversion."""
import json
from math import cos, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_elf_scout import elf_scout
from export_parts import export_piece
from realm_geometry import Model

FOLDERS = {3: 'LongbowElf', 4: 'VineGuard', 5: 'HawkArcher'}
GRIP = (.70, .21, 1.59)
STOCK = (.60, -.35, 1.64)
SHIELD = (.68, .37, 1.25)


def pivots(kind):
    parts = dict(Body=(0, 0, 1.11), Head=(.03, 0, 1.86))
    for side, s in (('L', 1), ('R', -1)):
        parts['Thigh'+side] = (0, s*.165, 1.11)
        parts['Boot'+side] = (.065, s*.165, .6)
        parts['Arm'+side] = (0, s*.32, 1.71)
        parts['Bracer'+side] = (.34, .36, 1.52) if s == 1 else (.21, -.4, 1.39)
    if kind == 4:
        parts.update(Crossbow=STOCK, Arrow=STOCK, Shield=SHIELD,
                     RootL=(.68, .68, .36), RootR=(.68, .06, .36))
    else:
        parts.update(Bow=GRIP, Arrow=GRIP, StringA=string_origin(kind), StringB=string_origin(kind))
        if kind == 5:
            parts['Plume'] = (-.09, 0, 2.28)
    return parts


def bow_point(kind, x, span=0):
    # The longbow lies across the shoulders. The hawk bow is pitched up 34 degrees.
    if kind == 3:
        return (.7+x, .21+span, 1.59)
    a = .593412
    return (.7+x*cos(a)-span*sin(a), .21, 1.59+x*sin(a)+span*cos(a))


def string_origin(kind):
    return bow_point(kind, -.39 if kind == 3 else -.32)


def archery(m, kind):
    longbow = kind == 3
    profile = [(0, 0), (.035, .37), (-.05, .78), (-.24, 1.17), (-.39, 1.43)] if longbow else [
        (0, 0), (-.06, .33), (-.29, .65), (-.32, .96), (-.18, 1.18)]
    for s, suffix in ((1, 'A'), (-1, 'B')):
        m.part = 'Bow'
        pts = [bow_point(kind, x, s*y) for x, y in profile]
        for i, (a, b) in enumerate(zip(pts, pts[1:])):
            m.rod(a, b, .082-.008*i, ('bark', 'wood', 'moss', 'gold')[i], .074-.008*i, 8)
        tip = pts[-1] if longbow else pts[-2]
        m.ball(tip, (.079, .079, .079), 'amber', detail=1)
        if longbow:
            m.ball((.49, .21+s*1.23, 1.65), (.094, .29, .081), 'bud', (0, 0, s*.52))
        else:
            m.rod(pts[-1], bow_point(kind, .04, s*1.24), .065, 'white', .008, 6)
        m.part = 'String'+suffix
        m.rod(string_origin(kind), tip, .016, 'white', n=6)
    m.part = 'Arrow'
    m.rod(string_origin(kind), bow_point(kind, .54), .033, 'wood', n=6)
    m.rod(bow_point(kind, .49), bow_point(kind, .83), .129, 'amber' if longbow else 'mint', .008, 5)
    m.sockets = dict(Arrow=GRIP)


def vine_guard(m):
    box, rod = m.box, m.rod
    m.part = 'Crossbow'
    box((.72, -.35, 1.59), (1.21, .23, .24), 'bark', .045)
    for s in (-1, 1):
        y = -.35+s*.57
        rod((1.12, -.35, 1.64), (.89, y, 1.64), .09, 'wood', .058, 7)
        rod((.89, y, 1.64), (.44, -.35, 1.7), .022, 'white', n=6)
        box((.91, -.35+s*.106, 1.73), (.91, .051, .072), 'gold')
    m.part = 'Arrow'
    rod((.44, -.35, 1.75), (1.36, -.35, 1.75), .046, 'horn', n=7)
    rod((1.3, -.35, 1.75), (1.64, -.35, 1.75), .155, 'steel', .01, 5)
    m.part = 'Shield'
    box(SHIELD, (.17, 1.19, 1.79), 'bark', .08)
    for i in range(-2, 3):
        y = .37+i*.217
        box((.779, y, 1.25), (.104, .207, 1.64-.058*abs(i)), 'leaf' if i%2 else 'moss', .032)
    for s in (-1, 1):
        y = .37+s*.57
        rod((.77, y, .37), (.77, y, 2.13), .092, 'wood', .065, 7)
        for i in range(8):
            def curl(t):
                return (.77+.086*cos(t*1.56), y+.082*sin(t*1.56), .39+t*.21)
            rod(curl(i), curl(i+1), .048, 'bud', n=6)
        for z in (.49, 1.94):
            rod((.84, .37, z), (.84, y, z+.11), .063, 'horn', n=6)
        for z in (1.12, 1.39):
            rod((.87, .37, z-.23), (.87, .37+s*.39, z+.08), .058, 'gold', n=6)
    for s, side in ((1, 'L'), (-1, 'R')):
        m.part = 'Root'+side
        x, y, z = pivots(4)[m.part]
        knee = (x+.27, y+s*.1, .18)
        rod((x, y, z), knee, .117, 'moss', .087, 8)
        for d in (-1, 1):
            rod(knee, (x+.56, y+s*.19+d*.15, .044), .087, 'wood', .022, 6)
    m.sockets = dict(Muzzle=(1.51, -.35, 1.75), Root=(.68, .37, .36))


def infantry(kind):
    scout = elf_scout()
    m = Model(f'EMR_U0{kind}_Mesh')
    m.colliders = scout.colliders
    # Use the scout's established proportions and pointed ears, with independent limb pivots.
    for name in ('Body', 'Head', 'ThighL', 'BootL', 'Thigh', 'Boot'):
        m.parts[name+'R' if name in ('Thigh', 'Boot') else name] = scout.parts[name]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Body'
    for s in (-1, 1):
        ball((-.13, .34*s, 1.69), (.29, .185, .176), 'lamp', (s*.27, -.32, 0))
        ball((-.32, .28*s, 1.24), (.18, .205, .48), 'white' if kind == 5 else 'leaf', (s*.28, .36, 0))
        rod((.19, .23*s, 1.68), (.24, 0, 1.47), .039, 'gold', n=6)
    box((-.49, 0, 1.32), (.104, .41, .26), 'lamp', .04)
    m.part = 'Head'
    if kind == 3:
        for s in (-1, 1):
            for i in range(3):
                ball((-.18-i*.106, s*(.21+.08*i), 2.28+.08*i),
                     (.125, .112, .246), 'bud' if i == 1 else 'leaf', (-.51*s, -.85, 0))
        ball((.254, 0, 2.23), (.085, .09, .129), 'amber', detail=1)
    elif kind == 4:
        rod((0, 0, 2.19), (0, 0, 2.53), .397, 'bark', .19, 8)
        rod((0, 0, 2.16), (0, 0, 2.25), .448, 'gold', .43, 8)
        for s in (-1, 1):
            box((.16, s*.242, 2.02), (.19, .105, .33), 'wood')
    else:
        m.part = 'Plume'
        for i in (-1, 0, 1):
            start = (-.09, 0, 2.28)
            end = (-.59, i*.28, 3.64-.34*abs(i))
            rod(start, end, .062, 'gold', .014, 6)
            ball((-.345, i*.14, 2.99-.17*abs(i)), (.126, .106, .77-.15*abs(i)),
                 'white' if not i else 'mint', (-i*.27, -.36, 0))
        ball((-.11, 0, 2.42), (.185, .187, .22), 'gold', detail=1)
    bind = pivots(kind)
    for side in ('L', 'R'):
        a, b = 'Arm'+side, 'Bracer'+side
        palm = ((.60, .37, 1.25) if side == 'L' else STOCK) if kind == 4 else (
            GRIP if side == 'L' else string_origin(kind))
        m.part = a
        rod(bind[a], bind[b], .148, 'leaf', .107, 9)
        m.part = b
        rod(bind[b], palm, .116, 'bark', .079, 9)
        ball(palm, (.103, .09, .109), 'horn')
    if kind == 4:
        vine_guard(m)
    else:
        archery(m, kind)
    assert set(bind) == set(m.parts)
    return m


if __name__ == '__main__':
    root = export_realm.OUT
    for kind, folder in FOLDERS.items():
        export_realm.OUT = root/folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Emerald', lambda: infantry(kind))
        model = infantry(kind)
        for name, pivot in pivots(kind).items():
            export_realm.reset()
            sockets = {k: v for k, v in model.sockets.items()
                       if {'Arrow': 'Bow', 'Muzzle': 'Crossbow', 'Root': 'Shield'}[k] == name}
            export_piece(model, name, [name], pivot, folder, f'EMR_U0{kind}_', sockets)
        entry.update(Pivots=pivots(kind))
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
