"""Federation intercept and strike aircraft. All source coordinates in metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, prism


def panel(m, points, z, depth, material):
    area = sum(x*v - y*u for (x, y), (u, v) in zip(points, points[1:]+points[:1]))
    if area < 0:
        points = points[::-1]
    m.add([(x, y, h) for h in (z, z+depth) for x, y in points], prism(len(points), 2), material)


def falcon():
    m = Model('FED_U10_Mesh')
    m.pivots = {'Body': (0, 0, 0), 'Nozzle': (-1.92, 0, .70)}
    m.colliders = [((0, 0, .67), (4.6, 1.14, .85))]
    box, rod = m.box, m.rod
    rod((-2.1, 0, .7), (.92, 0, .7), .39, 'steel', .48, n=12)
    rod((.92, 0, .7), (2.82, 0, .7), .48, 'ceramic', .042, n=12)
    rod((2.39, 0, .7), (2.85, 0, .7), .16, 'orange', .041)
    m.ball((.76, 0, 1.02), (.86, .35, .29), 'glass')
    box((-.64, 0, 1.08), (.96, .31, .13), 'lamp')
    for sign, side in ((1, 'L'), (-1, 'R')):
        m.part = 'Body'
        box((-.45, .45*sign, .55), (2.73, .33, .54), 'ceramic', .1)
        box((.88, .45*sign, .56), (.14, .32, .4), 'graphite')
        box((-1.68, .41*sign, 1.18), (.84, .095, 1.14), 'steel', .04, (-sign*.36, -.43, 0))
        box((-1.90, .60*sign, 1.65), (.65, .13, .16), 'orange', .02, (-sign*.36, -.43, 0))
        panel(m, [(-1.12, sign*.29), (-1.81, sign*1.28), (-2.24, sign*1.28), (-2.01, sign*.29)], .65, .11, 'ceramic')
        m.part = 'Wing'+side
        m.pivots[m.part] = (.25, .42*sign, .70)
        panel(m, [(.95, sign*.32), (-1.14, sign*2.22), (-1.53, sign*2.22), (-.93, sign*.32)], .61, .17, 'ceramic')
        panel(m, [(.44, sign*.67), (-.96, sign*1.95), (-1.26, sign*1.95), (-.15, sign*.67)], .78, .025, 'lamp')
        panel(m, [(-.91, sign*2.01), (-1.15, sign*2.25), (-1.56, sign*2.25), (-1.47, sign*2.01)], .6, .21, 'orange')
        box((-.63, 1.41*sign, .47), (.91, .14, .36), 'steel')
        m.sockets['Rail_'+side] = (-.63, 1.41*sign, .26)
        m.part = 'Flap'+side
        m.pivots[m.part] = (-1.16, 1.04*sign, .7)
        panel(m, [(-.97, sign*.48), (-1.35, sign*1.74), (-1.56, sign*1.74), (-1.23, sign*.48)], .61, .13, 'steel')
        m.part = 'Missile'+side
        m.pivots[m.part] = m.sockets['Rail_'+side]
        y = sign*1.41
        rod((-1.28, y, .26), (.04, y, .26), .135, 'white')
        rod((.04, y, .26), (.39, y, .26), .137, 'orange', .02)
        box((-1.15, y, .26), (.24, .08, .48), 'graphite')
    m.part = 'Nozzle'
    rod((-1.89, 0, .7), (-2.37, 0, .7), .43, 'graphite', .33)
    rod((-2.37, 0, .7), (-2.4, 0, .7), .26, 'lamp')
    return m


def bomber():
    m = Model('FED_U11_Mesh')
    m.pivots = {'Body': (0, 0, 0), 'Bomb': (0, 0, .19)}
    m.sockets['BombBay'] = (0, 0, .15)
    m.colliders = [((0, 0, .8), (5.45, 1.57, 1.15))]
    box, rod = m.box, m.rod
    box((-.02, 0, .87), (5.4, 1.54, .99), 'steel', .25, taper=.86)
    box((.32, 0, 1.23), (4.28, 1.26, .48), 'ceramic', .17, taper=.8)
    m.ball((2.22, 0, .91), (.93, .75, .61), 'ceramic')
    m.ball((2.13, 0, 1.32), (.57, .64, .32), 'glass')
    box((.24, 0, 1.5), (1.94, .55, .1), 'lamp')
    box((-2.34, 0, .95), (1.1, 3.66, .22), 'ceramic', .08)
    for sign, side in ((1, 'L'), (-1, 'R')):
        m.part = 'Body'
        box((-2.34, 1.38*sign, 1.35), (.93, .18, 1.38), 'graphite', .055, (0, -.29, 0))
        box((-2.5, 1.38*sign, 1.97), (.91, .2, .21), 'orange')
        m.part = 'Wing'+side
        m.pivots[m.part] = (0, .61*sign, .91)
        panel(m, [(1.26, sign*.53), (.75, sign*4.21), (-.51, sign*4.21), (-.95, sign*.53)], .83, .29, 'ceramic')
        box((.11, 4.18*sign, .98), (1.31, .24, .32), 'orange')
        box((.11, 3.54*sign, 1.13), (1.32, .52, .055), 'lamp')
        y = 2.12*sign
        rod((-1.38,y,.92), (1.49,y,.92), .46, 'steel', .55, n=12)
        rod((1.49,y,.92), (1.66,y,.92), .55, 'orange', n=12)
        rod((1.66,y,.92), (1.7,y,.92), .44, 'graphite', n=12)
        rod((-1.57,y,.92), (-1.37,y,.92), .29, 'graphite', .44)
        m.part = 'Flap'+side
        m.pivots[m.part] = (0,y,1.4)
        box((0,y,1.4), (1.96,.64,.18), 'graphite', .08)
        for x in (-.61,-.33,-.05):
            box((x,y,1.5), (.12,.56,.045), 'track')
        m.part = 'Door'+side
        m.pivots[m.part] = (0,sign*.62,.24)
        box((0,sign*.32,.09), (2.4,.62,.16), 'graphite')
        box((0,sign*.54,.02), (2.16,.09,.04), 'orange')
    for i in (-1, 0, 1):
        m.part = 'Bomb' if not i else f'Store{i}'
        x = .77*i
        rod((x-.30,0,.19), (x+.17,0,.19), .166, 'steel')
        rod((x+.17,0,.19), (x+.35,0,.19), .166, 'orange', .05)
    return m


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build in [('Falcon', falcon), ('Bomber', bomber)]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Federation', build)
        model = build()
        for name, pivot in model.pivots.items():
            export_realm.reset()
            sockets = {k: v for k, v in model.sockets.items()
                       if name == ('Body' if k == 'BombBay' else 'Wing'+k[-1])}
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'), sockets)
        entry['Pivots'] = model.pivots
        (export_realm.OUT / (folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
