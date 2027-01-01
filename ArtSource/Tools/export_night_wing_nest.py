"""NGT_B08. Inverted basalt ribs, paired bat eaves and a folding stone roost."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_night_wings import membrane
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model

FOLDER = 'NightWingNest'
SIDES = ((1, 'L'), (-1, 'R'))
PIVOTS = dict(Base=(0, 0, 0))
for part, pivot in (('Frame', (0, 2.68, .28)), ('Eave', (0, 2.92, 4.22)),
                    ('Roof', (0, 2.04, 4.92)), ('Claw', (-1.26, 1.53, 3.76)),
                    ('Slab', (0, 2.70, 1.12))):
    for sign, suffix in SIDES:
        PIVOTS[part+suffix] = (pivot[0], sign*pivot[1], pivot[2])


def basin(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    rod((0, 0, 0), (0, 0, .184), 4.93, 'graphite', 4.86, 16)
    rod((0, 0, .178), (0, 0, .28), 4.843, 'basalt', 4.763, 16)
    rod((0, 0, .249), (0, 0, .338), 2.418, 'graphite', n=12)
    for i in range(16):
        a = tau*(i+.5)/16
        box((4.482*cos(a), 4.482*sin(a), .301), (.318, 1.633, .219),
            'dusk', .049, (0, 0, a))
        box((4.481*cos(a), 4.481*sin(a), .416), (.197, 1.421, .057),
            'lamp' if i % 4 in (0, 3) else 'ironrust', .021, (0, 0, a))
    # The recessed blue seam remains below the horizontal shutters.
    for i in range(12):
        a = tau*i/12
        m.arc((0, 0, .367), 1.77, .057, 'coldwick', a+.041, tau/12-.082, 2)
        for r, h in ((1.361, .385), (2.142, .421)):
            m.arc((0, 0, h), r, .086, 'basalt', a, tau/12, 1)
    for s in (-1, 1):
        for x in (-1.652, 1.652):
            box((x, s*1.693, .543), (.313, 3.462, .543), 'graphite', .046)
            box((x, s*1.693, .8478), (.186, 3.422, .109), 'ironrust', .036)
        for j in range(4):
            u = 3.924-j*.474
            box((s*u, 0, .324+j*.071), (.492, 3.042-j*.174, .184+j*.142), 'basalt', .053)
            box((s*(u+.172), 0, .418+j*.142), (.103, 2.859-j*.173, .043), 'dusk', .017)
        for t in (-1, 1):
            x, y = s*2.698, t*1.427
            rod((x, y, .267), (x, y, 1.01), .313, 'graphite', .217, 8)
            rod((x, y, .983), (x, y, 1.198), .256, 'ironrust', .187, 8)
            rod((x, y, 1.178), (x, y, 1.69), .174, 'stone', .012, 4)


def stone_rack(m, s, side):
    m.part = 'Frame'+side
    box, rod = m.box, m.rod
    for t in (-1, 1):
        x, y = t*2.314, s*2.694
        box((x, y, .697), (.919, 1.575, .871), 'graphite', .106, taper=.838)
        box((x, y, 2.448), (.737, 1.211, 3.011), 'basalt', .071, taper=.714)
        for z, w, hue in ((1.076, 1.451, 'ironrust'), (1.794, 1.313, 'dusk'), (3.639, 1.17, 'ironrust')):
            box((x, y, z), (.882, w, .231), hue, .054)
        for k in (-1, 1):
            rod((x+t*.423, y+k*.459, 1.103), (x+t*.309, y+k*.317, 3.559),
                .074, 'horn', .047, 6)
            rod((x+t*.282, y+k*.268, 3.499), (x+t*.215, y, 4.042), .094, 'stone', .062, 7)
        box((x+t*.345, y, 2.549), (.136, .164, 1.717), 'coldwick', .041, (0, -.053*t, 0))
        rod((x, y, 3.787), (x, y, 4.401), .434, 'graphite', .341, 8)
        rod((x, y, 4.356), (x+t*.188, y, 4.981), .322, 'dusk', .092, 4)
        rod((x+t*.157, y, 4.849), (x+t*.322, y, 5.472), .142, 'stone', .011, 4)
        # Inverted rib: a weighted keystone hangs from each lintel.
        elbow = (t*1.563, y, 3.077)
        rod((x, y, 1.457), elbow, .303, 'graphite', .252, 8)
        rod(elbow, (t*.173, y, 3.966), .246, 'graphite', .228, 8)
        rod((t*2.212, y-.217*s, 1.43), (t*1.461, y-.217*s, 3.074), .102, 'stone', .073, 6)
        rod((t*1.523, y-.217*s, 3.026), (0, y-.217*s, 3.968), .093, 'horn', .051, 6)
    box((0, s*2.627, 3.962), (4.91, .759, .459), 'basalt', .081)
    box((0, s*2.496, 4.223), (4.182, .711, .159), 'dusk', .04)
    for i in range(-2, 3):
        x = i*.794
        z = 1.693+.249*abs(i)
        rod((x, s*2.946, 3.997), (x, s*2.946, 3.197), .328, 'graphite', .249, 6)
        rod((x, s*2.946, 3.253), (x, s*2.946, 3.094), .276, 'ironrust', .231, 6)
        rod((x, s*2.946, 3.137), (x, s*2.946, z), .234, 'dusk', .026, 6)
    # Independent pinions carry the eave, grille and hanging talons.
    rod((-1.837, s*2.92, 4.22), (1.837, s*2.92, 4.22), .157, 'ironrust', n=10)
    for x in (-.652, 1.903):
        rod((x, s*2.611, 4.002), (x, s*2.04, 4.92), .154, 'graphite', .112, 8)
        rod((x-.17, s*2.04, 4.92), (x+.17, s*2.04, 4.92), .189, 'ironrust', n=8)
    for x in (-1.854, -.666):
        rod((x, s*2.506, 4.028), (x, s*1.53, 3.76), .153, 'graphite', .084, 7)
    rod((-1.959, s*1.53, 3.76), (-.557, s*1.53, 3.76), .094, 'ironrust', n=8)


def eave(m, s, side):
    m.part = 'Eave'+side
    root = (1.589, s*2.956, 4.233)
    joint = (.309, s*3.679, 4.773)
    # A stiff leading spar fans into a deeply scalloped trailing edge.
    outline = [(1.813, s*2.966, 4.195), (1.904, s*3.671, 4.46),
               (1.532, s*4.784, 5.609), (.786, s*4.304, 5.029),
               (-.034, s*4.781, 5.053), (-.773, s*4.168, 4.439),
               (-1.844, s*4.509, 4.278), (-1.535, s*3.872, 4.261),
               (-1.913, s*3.533, 4.198), (-1.513, s*2.946, 4.178)]
    # Split the canopy into two fans from the leading joint.
    membrane(m, joint, outline[:5], .119, True)
    membrane(m, joint, outline[4:], .119, True)
    m.rod(root, joint, .144, 'graphite', .131, 7)
    m.rod(root, (-1.556, s*2.959, 4.228), .122, 'graphite', n=8)
    m.rod(outline[0], root, .123, 'graphite', .119, 7)
    m.rod(outline[9], outline[8], .083, 'dusk', .041, 6)
    m.rod(joint, (-1.557, s*2.959, 4.228), .122, 'graphite', .076, 7)
    for i in (0, 2, 4, 6, 8, 9):
        end = outline[i]
        m.rod(joint, end, .104, 'horn', .032, 6)
    m.ball(joint, (.179, .176, .165), 'ironrust', detail=2)


def roof(m, s, side):
    m.part = 'Roof'+side
    box, rod = m.box, m.rod
    rod((-.702, s*2.04, 4.92), (2.12, s*2.04, 4.92), .116, 'graphite', n=10)
    for j in range(4):
        x = -.34+j*.697
        v = .155 if j % 2 else .264
        rod((x, s*2.041, 4.919), (x, s*.478, 5.019), .192, 'basalt', .134, 8)
        rod((x, s*.543, 5.017), (x-.096, s*v, 4.754), .146, 'dusk', .029, 6)
        rod((x, s*1.904, 5.073), (x, s*.499, 5.139), .069, 'stone', .039, 6)
        box((x, s*1.723, 4.989), (.395, .232, .346), 'ironrust', .039)
    box((.709, s*.603, 4.947), (2.413, .174, .178), 'graphite', .031)
    box((.709, s*1.717, 4.972), (2.423, .173, .182), 'graphite', .039)
    # Hanging iron lamp on the inner lip of the rack.
    rod((.699, s*.624, 4.958), (.699, s*.624, 4.498), .164, 'ironrust', .105, 6)
    rod((.699, s*.624, 4.51), (.699, s*.624, 4.193), .115, 'coldwick', .014, 6)


def talons(m, s, side):
    m.part = 'Claw'+side
    rod = m.rod
    rod((-1.758, s*1.53, 3.76), (-.761, s*1.53, 3.76), .163, 'basalt', n=10)
    for j in (-1, 0, 1):
        x = -1.26+.318*j
        p = (x, s*1.531, 3.738)
        q = (x, s*.901, 3.347)
        r = (x, s*(.711+.079*abs(j)), 2.943)
        tip = (x, s*(.298+.102*abs(j)), 3.096)
        rod(p, q, .132, 'dusk', .106, 8)
        m.ball(q, (.137, .145, .133), 'ironrust', detail=1)
        rod(q, r, .119, 'horn', .099, 7)
        rod(r, tip, .105, 'stone', .011, 7)


def shutters(m, s, side):
    m.part = 'Slab'+side
    box, rod = m.box, m.rod
    box((0, s*2.706, 1.083), (3.541, 1.767, .361), 'graphite', .059)
    box((0, s*2.718, 1.273), (3.383, 1.557, .122), 'basalt', .046)
    for k in (-1, 1):
        box((k*1.414, s*2.697, 1.34), (.13, 1.437, .076), 'ironrust', .028)
        rod((0, s*1.945, 1.35), (k*1.291, s*2.956, 1.35), .064, 'dusk', n=6)
    for i in range(-2, 3):
        box((.572*i, s*1.913, 1.255), (.294, .216, .189), 'horn', .041)


def night_wing_nest():
    m = Model('NGT_B08_Mesh')
    m.sockets = dict(PIVOTS, AirExit=(0, -7.5, 12))
    m.colliders = [((0, 0, .72), (6.92, 6.92, 1.44)),
                   ((0, 2.68, 2.63), (5.26, 1.19, 2.38)), ((0, -2.68, 2.63), (5.26, 1.19, 2.38))]
    basin(m)
    for s, side in SIDES:
        stone_rack(m, s, side)
        eave(m, s, side)
        roof(m, s, side)
        talons(m, s, side)
        shutters(m, s, side)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', night_wing_nest)
    model = night_wing_nest()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B08_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'NightWingNest.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
