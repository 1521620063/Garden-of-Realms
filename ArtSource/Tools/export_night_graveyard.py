"""NGT_B03. Twelve memorials and a gated processional walk. Metres, exit at -Y."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'NightGraveyard'
ROWS = ('RowA', 'RowB', 'RowC')
PIVOTS = dict(Base=(0, 0, 0), WallL=(-3.66, 0, .24), WallR=(3.66, 0, .24),
              Back=(0, 2.65, .24), Front=(0, -2.53, .24),
              DoorL=(-1.06, -2.53, .24), DoorR=(1.06, -2.53, .24),
              RowA=(0, 1.65, .24), RowB=(0, .28, .24), RowC=(0, -1.09, .24),
              FlameL=(-1.26, 0, .72), FlameR=(1.26, 0, .72), Sigil=(0, .28, .28))


def plaque(m, x, y, z, width, height, depth, color):
    """A pitched crown with clipped shoulders and a chamfer around both faces."""
    outline = [(-.5, 0), (.5, 0), (.5, .69), (.34, .86), (0, 1), (-.34, .86), (-.5, .69)]
    bevel = min(.058, depth*.26)
    layers = [(-depth/2, .885), (-depth/2+bevel, 1.), (depth/2-bevel, 1.), (depth/2, .885)]
    pts = [(x+u*width*k, y-d, z+height*(.5+(v-.5)*k)) for d, k in layers for u, v in outline]
    m.add(pts, prism(len(outline), len(layers)), color)


def memorial(m, x, y, index, inner):
    box, rod = m.box, m.rod
    high = 1.91-.14*index-(.1 if inner else 0)
    box((x, y, .339), (1.067, .832, .211), 'graphite', .07, taper=.87)
    box((x, y, .492), (.923, .605, .154), 'dusk', .052)
    plaque(m, x, y, .49, .833, high-.49, .405, 'basalt')
    plaque(m, x, y-.193, .581, .626, high-.767, .106, 'stone')
    plaque(m, x, y-.245, .655, .464, high-.973, .065, 'graphite')
    # An individual tally below a single inlaid lozenge. The pale coping reads from above.
    for s in (-1, 1):
        a = (x, y, high+.043)
        b = (x+.337*s, y, high-.144)
        c = (x+.432*s, y, high-.364)
        box((x+s*.169, y, high-.05), (.468, .517, .144),
            'stone' if inner else 'horn', .042, (0, .51*s, 0))
        rod(b, c, .086, 'dusk', .051, 6)
        rod(a, b, .061, 'dusk', .048, 6)
    box((x, y-.284, high-.516), (.135, .043, .135), 'coldwick', .016, (0, .785, 0))
    for i in range(2):
        length = .129+.045*((index+i+(x < 0)+inner) % 3)
        rod((x-length/2, y-.277, .747+.092*i), (x+length/2, y-.277, .747+.092*i),
            .021, 'horn', n=5)


def vigil(m):
    rod = m.rod
    for i, row in enumerate(ROWS):
        y = PIVOTS[row][1]
        m.part = row
        for s in (-1, 1):
            memorial(m, s*2.867, y, i, False)
            memorial(m, s*1.747, y, i, True)
        for tag in ('FlameL', 'FlameR'):
            x = PIVOTS[tag][0]
            v = y-.552
            m.part = 'Base'
            rod((x, v, .225), (x, v, .412), .198, 'graphite', .101, 8)
            rod((x, v, .402), (x, v, .578), .092, 'ironrust', .196, 8)
            rod((x, v, .569), (x, v, .737), .13, 'stone', .117, 7)
            # Fixed cups have no shield or handle in common with a recoverable soul lamp.
            for s in (-1, 1):
                rod((x+s*.149, v, .544), (x+s*.159, v, .846), .043, 'graphite', .018, 5)
            m.part = tag
            rod((x, v, .719), (x, v, .839), .064, 'coldwick', .105, 6)
            rod((x, v, .838), (x+.021*(-1)**i, v+.042, 1.081), .106, 'coldwick', .008, 6)


def walls(m):
    box, rod = m.box, m.rod
    for tag in ('WallL', 'WallR'):
        m.part = tag
        x = PIVOTS[tag][0]
        box((x, 0, .483), (.384, 5.649, .514), 'basalt', .056)
        box((x, 0, .767), (.447, 5.661, .158), 'dusk', .043)
        for y in (-2.523, -1.075, .372, 1.82, 2.65):
            box((x, y, .732), (.504, .464, 1.012), 'graphite', .053, taper=.73)
            rod((x, y, 1.174), (x, y, 1.273), .242, 'ironrust', .219, 8)
            rod((x, y, 1.255), (x, y, 1.566), .207, 'basalt', .042, 4)
        rod((x, -2.594, 1.038), (x, 2.685, 1.038), .074, 'horn', n=6)
    m.part = 'Back'
    box((0, 2.65, .732), (7.275, .403, 1.014), 'basalt', .071)
    box((0, 2.65, 1.276), (7.345, .487, .18), 'dusk', .041)
    for s in (-1, 1):
        for i in range(3):
            x = s*(1.32+i*.837)
            box((x, 2.65, 1.38), (.551, .371, .284), 'graphite', .055, taper=.85)
            box((x, 2.452, 1.168), (.153, .134, .709), 'stone', .036)
        # Open register with a rust-coloured spine and two pages on a narrow lectern.
        box((s*.393, 2.534, 1.55), (.834, .676, .193), 'graphite', .048, (.5, -.137*s, 0))
        box((s*.393, 2.447, 1.682), (.764, .602, .127), 'stone', .033, (.5, -.137*s, 0))
        for j in range(3):
            z = 1.659+.075*j
            y = 2.269+.139*j
            rod((s*.185, y, z-.026), (s*(.652-.115*(j % 2)), y, z+.044), .023, 'ironrust', n=5)
    rod((0, 2.119, 1.506), (0, 2.78, 1.861), .066, 'ironrust', n=8)


def entrance(m):
    box, rod = m.box, m.rod
    y = PIVOTS['Front'][1]
    for s, leaf in ((-1, 'DoorL'), (1, 'DoorR')):
        m.part = 'Front'
        x = s*1.401
        box((s*2.569, y, .532), (2.087, .499, .608), 'basalt', .075)
        box((s*2.571, y, .846), (2.105, .557, .185), 'dusk', .046)
        box((s*2.572, y-.259, .576), (1.634, .054, .144), 'lamp', .018)
        for i in range(5):
            u = s*(1.908+.343*i)
            rod((u, y, .921), (u, y, 1.223), .078, 'graphite', n=6)
            rod((u, y, 1.19), (u, y, 1.384), .106, 'ironrust', .013, 4)
        rod((s*1.614, y, 1.137), (s*3.66, y, 1.137), .061, 'graphite', n=6)
        box((x, y, .509), (.741, .717, .556), 'graphite', .072, taper=.87)
        box((x, y, 1.435), (.602, .598, 1.729), 'basalt', .066, taper=.851)
        for delta in (-.218, .218):
            rod((x+delta, y-.288, .72), (x+delta*.83, y-.253, 2.19), .057, 'horn', .049, 6)
        box((x, y-.285, 1.474), (.184, .097, 1.039), 'lamp', .033)
        box((x, y, 2.214), (.679, .648, .195), 'ironrust', .046)
        rod((x, y, 2.288), (x, y, 2.711), .346, 'graphite', .097, 4)
        rod((x, y, 2.653), (x, y, 2.873), .117, 'stone', .015, 4)
        # Hinge spindles are shared with the stone posts. Each leaf swings into the exit apron.
        hinge = s*1.06
        rod((hinge, y, .351), (hinge, y, 2.046), .071, 'ironrust', n=8)
        m.part = leaf
        for z in (.49, 1.67):
            rod((hinge, y, z), (hinge, y, z+.153), .108, 'graphite', n=8)
        rod((hinge, y, .545), (s*.051, y, .545), .078, 'graphite', n=6)
        rod((hinge, y, 1.762), (s*.051, y, 2.127), .083, 'graphite', n=6)
        for i in range(5):
            u, high = s*(.062+.202*i), 2.126-.073*i
            rod((u, y, .394), (u, y, high+.106), .054, 'graphite', n=6)
            rod((u, y, high+.095), (u, y, high+.308), .096, 'ironrust', .009, 4)
        for z in (.706, 1.885):
            rod((s*.064, y-.063, z), (s*.836, y-.063, 1.259), .047, 'horn', n=6)
        rod((s*.072, y-.031, 1.283), (s*.072, y-.137, 1.283), .121, 'ironrust', .081, 6)


def seal(m):
    x, y, z = PIVOTS['Sigil']
    m.part = 'Sigil'
    m.arc((x, y, z), .781, .039, 'coldwick', segments=24)
    for i in range(8):
        a = i*tau/8
        m.rod((.678*cos(a), y+.678*sin(a), z), (.876*cos(a), y+.876*sin(a), z),
              .043, 'coldwick', n=6)
    for s in (-1, 1):
        m.rod((s*.473, y-.481, z), (-s*.3, y+.267, z+.037), .061, 'horn', n=6)
        m.rod((-s*.242, y+.214, z+.033), (-s*.478, y+.481, z+.05), .105, 'coldwick', .014, 6)
    m.rod((0, y+.203, z), (0, y+.497, z+.044), .114, 'coldwick', .022, 6)


def graveyard():
    m = Model('NGT_B03_Mesh')
    m.sockets = dict(PIVOTS, Exit=(0, -5.5, 0))
    m.colliders = [((0, 0, .85), (7.8, 5.8, 1.7))]
    m.part = 'Base'
    m.box((0, 0, .096), (7.86, 5.86, .192), 'graphite', .068)
    m.box((0, 0, .207), (7.722, 5.714, .066), 'basalt', .023)
    for s in (-1, 1):
        for i in range(3):
            m.box((s*2.305, 1.66-i*1.37, .233), (2.362, 1.106, .061), 'dusk', .018)
        m.box((s*1.001, .121, .235), (.092, 4.576, .052), 'horn', .016)
        m.box((s*2.587, -2.827, .228), (1.802, .129, .084), 'lamp', .02)
        for j in range(3):
            m.box((s*.46, -2.102-j*.311, .237), (.901, .299, .062), 'dusk', .017)
    for y in (1.267, -.707):
        m.box((0, y, .233), (.279, .279, .039), 'ironrust', .013, (0, 0, .785))
    walls(m)
    entrance(m)
    vigil(m)
    seal(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', graveyard)
    model = graveyard()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B03_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'NightGraveyard.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
