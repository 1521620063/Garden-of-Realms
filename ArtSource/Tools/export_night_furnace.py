"""NGT_B02. A hinged crucible and two breakaway rails. Metres, dock toward Blender -Y."""
import json
from math import cos, sin, pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_collector import EXTRA
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightFurnace'
PIVOTS = dict(Base=(0, 0, 0), Frame=(0, 0, .32), Door=(1.44, -.29, 1.68),
              Stack=(-1.72, .91, .32), Bricks=(-1.72, .91, .32),
              Vent=(2.84, 2.44, 4.36), Lid=(-1.72, 2.44, 3.90),
              RailL=(-3.36, -2.77, .94), RailR=(3.36, -2.77, .94),
              Lift=(0, -2.77, 1.), Tray=(0, -2.77, 1.26), Crystals=(0, -2.77, 1.5))


def curb(m, xy, low, high, inner, outer, color, sides=12, gap=.008, flare=0.):
    """One course of wedge-shaped blocks. Leave a real opening between the inner faces."""
    x, y = xy
    for i in range(sides):
        a = i*tau/sides
        pts = [(x+r*cos(t), y+r*sin(t), z)
               for z, extra in ((low, 0), (high, flare))
               for r, t in ((inner, a-pi/sides+gap), (outer+extra, a-pi/sides+gap),
                            (outer+extra, a+pi/sides-gap), (inner, a+pi/sides-gap))]
        m.add(pts, prism(4, 2), color)


def forge(m):
    x, y, _ = PIVOTS['Stack']
    rod, box = m.rod, m.box
    m.part = 'Stack'
    rod((x, y, .3), (x, y, .8), 2.01, 'graphite', 1.78, 12)
    rod((x, y, .78), (x, y, 2.72), 1.49, 'basalt', 1.45, 12)
    rod((x, y, 2.71), (x, y, 3.04), 1.46, 'coldwick', 1.42, 12)
    curb(m, (x, y), 2.99, 3.7, 1.08, 1.48, 'graphite')
    curb(m, (x, y), 3.64, 3.87, 1.06, 1.64, 'ironrust', flare=.09)
    curb(m, (x, y), 3.83, 3.92, 1.04, 1.15, 'coldwick')
    for i in range(12):
        a = tau*i/12
        u, v = cos(a), sin(a)
        rod((x+1.5*u, y+1.5*v, .67), (x+1.49*u, y+1.49*v, 2.78), .104, 'coldwick', .066, 6)
        rod((x+.75*u, y+.75*v, 2.91),
            (x+.53*u, y+.53*v, 3.4+.24*(i % 3)), .24, 'crystal', .017, 5)
    m.part = 'Bricks'
    for z, radius, hue in ((.65, 1.85, 'dusk'), (1.02, 1.73, 'basalt'),
                           (2.54, 1.62, 'dusk'), (3.32, 1.71, 'basalt')):
        curb(m, (x, y), z, z+.343, 1.36, radius, hue)
    for i in range(12):
        a = (i+.5)*tau/12
        u, v = cos(a), sin(a)
        box((x+u*1.54, y+v*1.54, 1.96), (.28, .644, 1.26), 'basalt', .07, (0, 0, a), .79)
        box((x+u*1.47, y+v*1.47, 3.12), (.27, .523, .51), 'basalt', .051, (0, 0, a), 1.17)
        if i % 2:
            rod((x+1.82*u, y+1.82*v, .61), (x+1.69*u, y+1.69*v, 2.02), .23, 'graphite', .168, 7)
            rod((x+1.69*u, y+1.69*v, 1.93), (x+1.62*u, y+1.62*v, 3.6), .114, 'stone', .06, 7)
            rod((x+1.8*u, y+1.8*v, .75), (x+1.68*u, y+1.68*v, 1.35), .197, 'horn', .043, 7)
    for s in (-1, 1):
        box((x+s*.96, 2.36, 3.7), (.34, .53, .57), 'basalt', .07)
        rod((x+s*.8, 2.44, 3.9), (x+s*1.19, 2.44, 3.9), .167, 'ironrust', n=10)

    m.part = 'Lid'
    # Caged eye. The centre remains open even when the lid is latched.
    curb(m, (x, y), 3.91, 4.08, .84, 1.56, 'basalt', 8, .002, -.11)
    curb(m, (x, y), 4.075, 4.13, 1.3, 1.45, 'dusk', 8)
    curb(m, (x, y), 4.075, 4.21, .79, .96, 'horn', 8, .007, -.07)
    rod((x-1.11, 2.44, 3.9), (x+1.11, 2.44, 3.9), .113, 'ironrust', n=10)
    for s in (-1, 1):
        box((x+s*.56, 2.16, 4.01), (.182, .72, .245), 'ironrust')
    for i in range(8):
        a = (i+.5)*tau/8
        u, v = cos(a), sin(a)
        rod((x+1.36*u, y+1.36*v, 4.09), (x+.85*u, y+.85*v, 4.19), .085, 'ironrust', .128, 6)
        rod((x+.85*u, y+.85*v, 4.18), (x+.48*u, y+.48*v, 4.36), .115, 'stone', .037, 6)
    rod((x-.39, y-1.43, 4.03), (x+.39, y-1.43, 4.03), .125, 'ironrust', n=8)


def gatehouse(m):
    box, rod = m.box, m.rod
    x = 1.44
    m.part = 'Frame'
    box((1.84, 1.87, 1.91), (3.45, 3.54, 3.21), 'basalt', .133)
    box((x, -.03, 1.83), (2.67, .48, 3.06), 'graphite', .081)
    # A pointed arch continues into the pitched roof. A narrow exhaust cage flanks it.
    for s in (-1, 1):
        u = x+s*1.33
        box((u, -.28, 1.58), (.351, .84, 2.55), 'dusk', .092, taper=.76)
        box((u, -.34, .57), (.512, .923, .54), 'graphite', .059)
        box((u, -.4, 2.77), (.47, .72, .18), 'ironrust')
        rod((u, -.71, .76), (u, -.69, 2.79), .083, 'horn', .069, 6)
        rod((u, -.69, 2.79), (x, -.69, 3.81), .124, 'stone', .074, 7)
        rod((u, -.38, 2.79), (u+s*.1, -.38, 3.9), .173, 'basalt', .082, 8)
        rod((u+s*.1, -.38, 3.87), (u+s*.13, -.38, 4.23), .091, 'horn', .01, 6)
        box((x+s*.71, .44, 3.77), (1.91, 2.06, .236), 'dusk', .05, (0, s*.586, 0))
        for i in range(4):
            v = -.6+.686*i
            rod((x, v, 4.32), (x+s*1.56, v, 3.31), .117, 'basalt', .161, 6)
        box((x+s*.74, .534, 3.89), (.25, 1.64, .09), 'lamp', .034, (0, s*.586, 0))
    rod((x, -.77, 4.33), (x, 1.63, 4.33), .14, 'ironrust', n=8)
    for v in (-.5, .85, 1.51):
        rod((x, v, 4.31), (x, v+.18, 4.72), .126, 'stone', .018, 6)
    # Recessed lancets at the back and a side service duct.
    for i in range(4):
        u = .39+i*.44
        rod((u, 2.39, 3.42), (u, 2.39, 3.96), .244, 'graphite', .17, 8)
        rod((u, 2.39, 3.93), (u, 2.39, 4.07), .212, 'dusk', .154, 8)
    for i in range(3):
        v = .52+i*.79
        box((3.56, v, 1.97), (.113, .39, 1.8), 'graphite')
        box((3.63, v, 1.98), (.087, .161, 1.46), 'coldwick')
    rod((3.52, .33, .62), (3.52, .33, 2.83), .229, 'ironrust', n=9)
    rod((3.52, .33, 2.83), (3.52, 2.49, 2.83), .23, 'ironrust', n=9)
    for v in (.49, 1.44, 2.29):
        rod((3.52, v, 2.83), (3.52, v+.129, 2.83), .281, 'graphite', n=9)
    u, v, z = PIVOTS['Vent']
    rod((u, v, 3.28), (u, v, 4.23), .99, 'basalt', .73, 8)
    rod((u, v, 4.19), (u, v, z), .92, 'ironrust', .82, 8)
    for i in range(8):
        a = i*tau/8
        dx, dy = cos(a), sin(a)
        rod((u+.754*dx, v+.754*dy, z-.05), (u+.62*dx, v+.62*dy, 4.93), .077, 'graphite', .054, 6)
        rod((u+.621*dx, v+.621*dy, 4.91), (u+.325*dx, v+.325*dy, 5.34), .079, 'horn', .027, 6)
    curb(m, (u, v), 4.86, 5.02, .48, .77, 'basalt', 8, .002, -.1)
    m.part = 'Vent'
    for i in range(6):
        a = i*tau/6
        rod((u+.31*cos(a), v+.31*sin(a), 4.27),
            (u+.22*cos(a), v+.22*sin(a), 4.98+.18*(i % 2)), .17, 'coldwick', .067, 6)
    rod((u, v, 4.29), (u, v, 5.29), .269, 'coldwick', .039, 6)
    m.part = 'Door'
    for i in range(9):
        box((x, -.29, .52+i*.29), (2.37, .182, .287), 'basalt' if i % 2 else 'graphite', .034)
    rod((.24, -.37, .433), (2.64, -.37, .433), .089, 'ironrust', n=8)
    # The two pens are picked out against the portcullis.
    for s in (-1, 1):
        rod((x+s*.57, -.442, .91), (x-s*.62, -.442, 2.16), .067, 'horn', .043, 6)
        rod((x+s*.44, -.442, 2.02), (x+s*.76, -.442, 2.31), .079, 'stone', .012, 6)
        rod((x, -.449, 2.13), (x+s*.35, -.449, 2.61), .071, 'ironrust', n=6)
    box((x, -.479, 1.84), (.237, .118, .433), 'coldwick')


def track(m):
    box, rod = m.box, m.rod
    y = PIVOTS['Tray'][1]
    for s, tag in ((-1, 'RailL'), (1, 'RailR')):
        m.part = 'Frame'
        for u in (s*3.36, s*1.19):
            box((u, y, .578), (.43, 1.17, .527), 'basalt', .067, taper=.806)
            box((u, y, .781), (.38, 1.12, .124), 'ironrust')
        box((s*3.36, y, 1.029), (.35, 1.38, .502), 'graphite')
        rod((s*3.36, y-.84, .94), (s*3.36, y+.82, .94), .193, 'ironrust', n=8)
        rod((s*3.36, y-.93, .94), (s*3.36, y-.81, .94), .113, 'horn', n=6)
        m.part = tag
        for offset in (-.451, .451):
            box((s*1.684, y+offset, .914), (3.356, .211, .191), 'graphite')
            box((s*1.684, y+offset, 1.024), (3.356, .156, .087), 'stone', .022)
            box((s*1.684, y+offset-.107, .931), (3.356, .035, .081), 'lamp')
        for j in range(8):
            u = s*(.219+.423*j)
            rod((u, y-.465, .911), (u, y+.465, .911), .104, 'ironrust' if j % 3 == 0 else 'dusk', n=7)
    m.part = 'Lift'
    # Interleaved dark and bright sleeves telescope from the carriage to the trunnions.
    for s in (-1, 1):
        for j, mat in enumerate(('graphite', 'ironrust', 'dusk', 'graphite')):
            z = 1.+j*.062
            rod((s*.61, y, z), (s*.61, y, z+.071), .192-.027*j, mat, n=8)
    box((0, y, 1.043), (1.61, 1.161, .076), 'graphite', .018)
    m.part = 'Tray'
    outline = [(-.77, -.59), (.77, -.59), (1., -.32), (.87, .58), (-.87, .58), (-1., -.32)]
    m.add([(x, y+d, z) for z in (1.242, 1.396) for x, d in outline], prism(6, 2), 'basalt')
    for i, (x, d) in enumerate(outline):
        u, v = outline[(i+1) % 6]
        h = .45 if i != 3 else .17
        slab = [(a*k, y+b*k, z) for z, r in ((1.32, 1.), (1.32+h, 1.09))
                for a, b, k in ((x, d, r), (u, v, r), (u, v, r-.14), (x, d, r-.14))]
        m.add(slab, prism(4, 2), 'ironrust' if i % 2 else 'dusk')
        rod(slab[4], slab[5], .053, 'horn', n=6)
    for s in (-1, 1):
        rod((s*.59, y, 1.26), (s*1.13, y, 1.26), .117, 'ironrust', n=8)
        rod((s*1.02, y, 1.26), (s*1.16, y, 1.26), .172, 'graphite', n=8)
    box((0, y-.635, 1.53), (.946, .092, .185), 'lamp')
    m.part = 'Crystals'
    for i in range(7):
        u, v = (i-3)*.221, y+.149*(-1)**i
        top = 2.094+.084*(i % 2)-.11*abs(i-3)
        rod((u, v, 1.381), (u, v, top-.127), .192, 'crystal', .145, 5)
        rod((u, v, top-.127), (u*1.076, v, top), .146, 'coldwick', .008, 5)


def furnace():
    m = Model('NGT_B02_Mesh')
    m.sockets = dict(PIVOTS, Dock=(0, -5.5, 0), Exit=(0, -6.5, 0), Mouth=(-1.72, .91, 3.90))
    m.colliders = [((0, 0, 1.45), (7.8, 7.8, 2.9))]
    m.part = 'Base'
    m.box((0, 0, .115), (7.86, 7.86, .23), 'graphite', .092)
    m.box((0, 0, .256), (7.67, 7.67, .129), 'basalt', .049)
    for s in (-1, 1):
        m.box((s*2.27, -3.772, .299), (2.716, .187, .121), 'lamp')
        m.box((s*3.76, .31, .308), (.153, 6.89, .11), 'dusk')
        for j in range(4):
            m.box((s*(.36+.873*j), -1.653, .337), (.858, .701, .089), 'dusk', .028)
        for u in (1.09, 2.79, 3.66):
            m.rod((s*u, -3.617, .302), (s*u, -3.617, .409), .139, 'ironrust', n=6)
    forge(m)
    gatehouse(m)
    track(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', furnace)
    model = furnace()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B02_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette={**NIGHT, 'crystal': EXTRA['crystal']})
    (export_realm.OUT/'NightFurnace.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
