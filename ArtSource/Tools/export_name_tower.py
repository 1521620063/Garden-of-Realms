"""NGT_B04. Bell cage, keeper's register and armour press. Metres, exit at -Y."""
import json
from math import sin, cos, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model

FOLDER = 'NameTower'
SPINE = (-1.37, .78, 1.71)
PIVOTS = dict(Base=(0, 0, 0), Tower=(1.31, 1.15, .24), Spire=(1.31, 1.15, 5.76),
              Lantern=(-.10, 1.15, 4.38), Wick=(-.10, 1.15, 4.38),
              Desk=(-1.37, .78, .24), Book=SPINE, Cover=SPINE, Page=SPINE, Ink=SPINE,
              ArmorL=(-1.25, -1.71, .24), ArmorR=(1.25, -1.71, .24),
              Gate=(0, -2.60, .25), AirGate=(0, -1.72, 2.58))


def foundation(m):
    m.part = 'Base'
    box, rod = m.box, m.rod
    box((0, 0, .096), (5.86, 5.86, .192), 'graphite', .073)
    box((0, 0, .207), (5.744, 5.744, .066), 'basalt', .024)
    for i in range(4):
        box((0, -.533-.629*i, .245), (1.86, .619, .052), 'dusk', .019)
    for s in (-1, 1):
        box((s*1.91, -2.809, .242), (1.64, .133, .08), 'lamp', .024)
        box((s*2.814, .025, .235), (.082, 5.26, .056), 'horn', .013)
        box((s*1.777, -1.61, .326), (1.39, 2.023, .199), 'graphite', .059)
        # Iron shoes of each travelling half of the breastplate.
        for y in (-1.39, -2.03):
            box((s*1.084, y, .391), (2.032, .146, .121), 'graphite', .026)
            box((s*1.094, y, .452), (2.057, .066, .046), 'ironrust', .014)
        for y in (-1.266, -2.17):
            x = s*2.256
            box((x, y, 1.245), (.452, .443, 1.862), 'basalt', .051, taper=.735)
            rod((x, y, 2.084), (x, y, 2.307), .254, 'dusk', .197, 8)
            rod((x, y, 2.287), (x, y, 2.686), .206, 'graphite', .039, 4)
            rod((x, y, 2.131), (.94*s, -1.72, 2.478), .113, 'horn', .063, 6)
        box((s*2.25, -2.376, 1.115), (.143, .103, 1.103), 'lamp', .031, (.032, 0, 0))
        rod((s*1.022, -2.605, .223), (s*1.022, -2.605, .873), .132, 'graphite', n=8)
        rod((s*1.022, -2.605, .87), (s*1.022, -2.605, 1.125), .146, 'horn', .019, 4)


def belfry(m):
    box, rod = m.box, m.rod
    # Lay out the piers across the front elevation, then turn them to the fixed -X camera.
    x, y = -PIVOTS['Tower'][1], 1.18
    m.part = 'Tower'
    box((x, 1.32, .453), (3.206, 2.811, .457), 'basalt', .088, taper=.925)
    box((x, 1.32, .692), (3.06, 2.689, .159), 'dusk', .048)
    box((x, 2.29, 3.1), (2.331, .661, 4.876), 'graphite', .139, taper=.779)
    for i in range(-2, 3):
        top = 4.791-.314*abs(i)
        box((x+i*.34, 1.987, (top+1.154)/2), (.213, .173, top-1.154), 'basalt', .058)
        box((x+i*.34, 1.882, 1.814), (.069, .064, 1.144), 'dusk', .021)
    # Long, bone-faced ribs and paired pointed arches leave a clear space for the light.
    for s in (-1, 1):
        u = x+1.169*s
        box((u, y, 2.438), (.816, 1.968, 3.569), 'basalt', .086, taper=.625)
        box((u, 1.47, 4.428), (.617, 1.632, 2.634), 'basalt', .081, taper=.792)
        for j in range(4):
            z = .92+.363*j
            box((u, .196+j*.056, z), (.808-.055*j, .771, .345), 'graphite', .056)
        box((u, .291, 1.482), (.162, 1.116, 1.661), 'lamp', .049, (-.145, 0, 0))
        for j, (z, v) in enumerate(((2.382, 1.038), (3.107, 1.153), (5.117, 1.417), (5.754, 1.442))):
            box((u, v, z), (.842-.044*j, 1.811, .222), 'ironrust' if j == 1 else 'dusk', .047)
        for depth in (.483, 1.657):
            joints = [(u+s*.131, depth-.181, 2.326), (u, depth, 4.554),
                      (x+s*.892, depth, 5.206), (x, depth, 5.939)]
            for a, b in zip(joints, joints[1:]):
                rod(a, b, .151, 'graphite', .133, 8)
                rod((a[0], a[1]-.113, a[2]), (b[0], b[1]-.113, b[2]), .095, 'horn', .061, 6)
        for v in (.742, 1.912):
            rod((u, v, 5.792), (u, v, 6.213), .345, 'graphite', .179, 4)
            rod((u, v, 6.179), (u, v, 6.574), .17, 'stone', .027, 4)
    # A shelf projects just below the lantern's forward edge.
    for z, r, w, color in ((.73, .79, .656, 'graphite'), (1., .597, .39, 'dusk'),
                            (1.276, .392, .731, 'basalt'), (1.545, .71, .741, 'ironrust')):
        rod((x, .64, z), (x, .64, z+.276), r, color, w, 8)
    rod((x, .64, 1.81), (x, .64, 1.846), .646, 'graphite', n=8)
    m.arc((x, .64, 1.869), .461, .037, 'coldwick', segments=8)
    m.part = 'Spire'
    box((x, 1.391, 5.888), (1.922, 2.269, .292), 'graphite', .063)
    box((x, 1.384, 6.063), (2.059, 2.33, .159), 'ironrust', .039)
    for low, high, r, end, mat in ((6.109, 6.361, 1.047, .832, 'dusk'),
                                    (6.32, 6.786, .897, .658, 'basalt'),
                                    (6.76, 6.867, .693, .723, 'horn'),
                                    (6.844, 7.685, .688, .139, 'graphite'),
                                    (7.666, 7.81, .227, .169, 'ironrust'),
                                    (7.796, 8.20, .147, .021, 'stone')):
        rod((x, 1.73, low), (x, 1.73, high), r, mat, end, 8)
    for j in range(4):
        a = j*tau/4 + tau/8
        rod((x+.646*cos(a), 1.73+.646*sin(a), 6.81),
            (x+.115*cos(a), 1.73+.115*sin(a), 7.702), .064, 'dusk', .033, 5)


    # The narrow twin arms overhang the nave without covering the exposed wick.
    for s in (-1, 1):
        rod((x+s*.525, .44, 5.885), (x+s*.64, -.23, 5.557), .12, 'graphite', .096, 7)
        rod((x+s*.64, -.23, 5.557), (x+s*.64, -.23, 5.24), .098, 'ironrust', .073, 6)
    for name in ('Tower', 'Spire'):
        for point in m.parts[name][0]:
            point.x, point.y = point.y + 13., -point.x


def lantern(m):
    x, y, z = PIVOTS['Lantern']
    rod = m.rod
    m.part = 'Lantern'
    for low, high, w, end, mat in (
            (-1.381, -1.127, .045, .278, 'stone'), (-1.14, -.786, .254, .781, 'graphite'),
            (-.799, -.644, .79, .826, 'ironrust'), (-.656, -.568, .706, .688, 'horn')):
        rod((x, y, z+low), (x, y, z+high), w, mat, end, 8)
    # A split crown leaves the upper half of the flame exposed from above.
    for s in (-1, 1):
        rod((x, y+s*.648, z-.667), (x, y+s*.847, z+.129), .075, 'graphite', .091, 7)
        rod((x, y+s*.847, z+.129), (x, y+s*.64, z+.931), .091, 'graphite', .078, 7)
        rod((x, y+s*.64, z+.857), (x, y+s*.64, z+.983), .155, 'stone', .143, 7)
        m.ball((x, y+s*.847, z+.129), (.136, .163, .191), 'horn', detail=1)
        rod((x+.447, y+s*.547, z-.644), (x+.653, y+s*.365, z+.45), .067, 'ironrust', .055, 6)
        rod((x+.653, y+s*.365, z+.45), (x, y+s*.64, z+.931), .055, 'horn', .041, 6)
        rod((x-.446, y+s*.472, z-.623), (x-.593, y+s*.609, z+.289), .077, 'graphite', .049, 6)
        rod((x-.593, y+s*.609, z+.289), (x, y+s*.64, z+.737), .047, 'stone', .032, 6)
    m.part = 'Wick'
    m.ball((x, y, z-.072), (.627, .634, .574), 'coldwick')
    rod((x, y, z-.091), (x-.294, y+.064, z+.844), .532, 'coldwick', .025, 8)


def lectern(m):
    x, y, z = SPINE
    box, rod = m.box, m.rod
    m.part = 'Desk'
    box((x, y, .388), (2.565, 2.121, .343), 'graphite', .083)
    for s in (-1, 1):
        for v in (-.726, .726):
            box((x+s*.941, y+v, .973), (.476, .468, 1.011), 'basalt', .073, taper=.69)
            box((x+s*.941, y+v, .617), (.544, .514, .169), 'ironrust', .028)
        rod((x+s*.989, y-.728, 1.279), (x+s*.018, y-.733, .61), .083, 'horn', .045, 7)
        box((x+s*.797, 2.247, .977), (.729, .661, 1.521), 'basalt', .085, taper=.849)
        for i in range(3):
            box((x+s*.797, 2.261, 1.794+.131*i), (.623, .595, .141), 'dusk', .026, (0, 0, s*.19*i))
        for i in range(2):
            u = x+s*(.697+.227*i)
            rod((u, 2.228, 2.11), (u-s*.281, 2.201, 2.702+.3*i), .078, 'horn', .032, 7)
            rod((u-s*.256, 2.205, 2.672+.3*i), (u-s*.443, 2.203, 3.153+.3*i), .129, 'stone', .008, 6)
    box((x, y, 1.44), (2.722, 2.222, .243), 'dusk', .069)
    rod((x, y-.996, z), (x, y+.993, z), .103, 'ironrust', n=8)
    for s, name in ((-1, 'Book'), (1, 'Cover')):
        m.part = name
        box((x+s*.614, y, z-.073), (1.243, 1.995, .148), 'graphite', .052, (0, -.061*s, 0))
        box((x+s*.605, y, z+.042), (1.151, 1.849, .139), 'horn', .04, (0, -.061*s, 0))
        for i in range(2):
            box((x+s*1.076, y+(-1)**i*.886, z+.071), (.273, .207, .147), 'ironrust', .027)
        if s == 1:
            m.part = 'Page'
        box((x+s*.602, y, z+.145), (1.111, 1.752, .079), 'stone', .016, (0, -.062*s, 0))
        for i in range(5):
            length = (.537, .821, .701, .596, .848)[i]
            center = .196 + length*.5
            box((x+s*center, y+.646-.315*i, z+.166+.062*center), (length, .116, .056),
                'ironrust' if i == 0 else 'graphite', .01, (0, -.062*s, 0))
    m.part = 'Ink'
    for i in range(4):
        length = .891-.156*(i % 2)
        center = .152+length*.5
        box((x-center, y+.331-.315*i, z+.203+.062*center), (length, .191, .074), 'coldwick', .018, (0, .062, 0))


def release(m):
    box, rod = m.box, m.rod
    for s, name in ((-1, 'ArmorL'), (1, 'ArmorR')):
        m.part = name
        x, y, z = PIVOTS[name]
        box((x, y, .541), (.809, .997, .163), 'graphite', .033)
        box((x, y, 1.243), (.673, .614, 1.331), 'basalt', .061, taper=1.142)
        box((x+.203*s, y, 1.796), (.697, .817, .487), 'graphite', .096, (0, .36*s, 0))
        box((x+.236*s, y, 1.958), (.639, .767, .219), 'stone', .051, (0, .351*s, 0))
        box((x-.213*s, y-.307, 1.401), (.247, .139, 1.146), 'ironrust', .039)
        for i in range(3):
            rod((x-.311*s, y-.403, .851+.269*i), (x+.254*s, y-.294, 1.064+.269*i), .085,
                'horn', .137, 6)
        box((x-.283*s, y-.379, 1.742), (.175, .072, .218), 'coldwick', .021, (0, .273*s, 0))
    m.part = 'Gate'
    for z in (.327, .722):
        rod((-.933, -2.6, z), (.933, -2.6, z), .082, 'ironrust', n=6)
    for i in range(-3, 4):
        x = i*.267
        rod((x, -2.6, .261), (x, -2.6, .831), .061, 'graphite', n=6)
        rod((x, -2.6, .809), (x, -2.6, 1.023), .098, 'stone', .013, 4)
    m.part = 'AirGate'
    x, y, z = PIVOTS['AirGate']
    m.arc((x, y, z), .959, .093, 'graphite', segments=8)
    m.arc((x, y, z+.021), .843, .039, 'coldwick', segments=8)
    for i in range(8):
        a = i*tau/8
        box((.953*cos(a), y+.953*sin(a), z+.029), (.299, .149, .218),
            'ironrust' if i % 2 else 'horn', .043, (0, 0, a))


def name_tower():
    m = Model('NGT_B04_Mesh')
    m.sockets = dict(PIVOTS, Exit=(0, -5.50, 0), AirExit=(0, -5.50, 12.))
    m.colliders = [((0, 0, 1.23), (5.8, 5.8, 2.46)), ((1.46, 1.15, 4.13), (2.38, 3.02, 3.34))]
    foundation(m)
    belfry(m)
    lantern(m)
    lectern(m)
    release(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', name_tower)
    model = name_tower()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B04_', model.sockets if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'NameTower.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
