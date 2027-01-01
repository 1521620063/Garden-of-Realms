"""NGT_B05. Low rib vault, opposing sliding plates and a horizontal bone dart."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, prism

FOLDER = 'BoneWatch'
PIVOTS = dict(Base=(0, 0, 0), RibL=(0, 1.10, .18), RibR=(0, -1.10, .18),
              Rack=(0, 0, 1.24), JawL=(0, .76, 1.74), JawR=(0, -.76, 1.74),
              Heart=(-.98, 0, 1.84), Spike=(.55, 0, 1.74))
MUZZLE = dict(Muzzle=(1.68, 0, 1.74))


def plinth(m):
    m.part = 'Base'
    rod, box = m.rod, m.box
    rod((0, 0, 0), (0, 0, .126), 1.93, 'graphite', 1.915, 12)
    rod((0, 0, .117), (0, 0, .18), 1.877, 'dusk', 1.81, 12)
    rod((0, 0, .169), (0, 0, .191), 1.674, 'basalt', n=12)
    for index in range(12):
        a = tau*(index+.5)/12
        box((1.689*cos(a), 1.689*sin(a), .207), (.195, .821, .139),
            'graphite', .035, (0, 0, a))
        box((1.698*cos(a), 1.698*sin(a), .279), (.104, .688, .044),
            'lamp' if index % 3 != 1 else 'ironrust', .017, (0, 0, a))
    # A recessed well and two engraved steps at each end of the central opening.
    rod((0, 0, .183), (0, 0, .264), .881, 'graphite', .748, 12)
    m.arc((0, 0, .257), .567, .042, 'ironrust', segments=10)
    for x in (-1, 1):
        for i in range(3):
            box((x*(1.451-.241*i), 0, .221+.079*i), (.265, 1.074-.086*i, .127+.158*i),
                'basalt', .041)
            box((x*(1.515-.241*i), 0, .285+.158*i), (.064, .876-.084*i, .036), 'dusk', .01)


def vault(m):
    rod, box = m.rod, m.box
    for sign, name in ((1, 'RibL'), (-1, 'RibR')):
        m.part = name
        box((0, sign*1.164, .279), (1.96, .545, .224), 'graphite', .063)
        for i in range(4):
            x = (i-1.5)*.538
            y = 1.44-.164*abs(x)
            box((x, sign*y, .359), (.435, .418, .344), 'basalt', .062, taper=.834)
            box((x, sign*y, .526), (.392, .397, .115), 'ironrust', .024)
            # Splayed knuckles gather into a narrow bearing beneath the turntable.
            path = [(x, sign*y, .52), (1.069*x, sign*(y+.027), .746),
                    (.88*x, sign*(y-.196), 1.008), (.644*x, sign*.529, 1.096)]
            widths = (.166, .139, .103, .074)
            for j, (p, q) in enumerate(zip(path, path[1:])):
                rod(p, q, widths[j], 'stone' if j else 'horn', widths[j+1], 8)
            for j in (1, 2):
                w = widths[j]
                m.ball(path[j], (w*1.08, w, w), 'stone', detail=1)
            foot = (x*.84, sign*.664, .246)
            rod(foot, path[2], .124, 'basalt', .081, 8)
        box((0, sign*.416, 1.092), (1.226, .549, .157), 'graphite', .039)
        box((0, sign*.633, 1.15), (1.162, .199, .131), 'dusk', .028)
        box((0, sign*.445, 1.212), (.968, .454, .076), 'ironrust', .026)


def carriage(m):
    m.part = 'Rack'
    box, rod = m.box, m.rod
    rod((0, 0, 1.232), (0, 0, 1.338), .873, 'graphite', .92, 12)
    rod((0, 0, 1.326), (0, 0, 1.395), .917, 'dusk', .877, 12)
    box((-.072, 0, 1.41), (2.816, .576, .217), 'basalt', .056)
    box((.359, 0, 1.545), (1.961, .411, .09), 'graphite', .035)
    for sign in (-1, 1):
        box((.365, sign*.194, 1.566), (1.924, .081, .138), 'ironrust', .019)
        for i in range(3):
            box((.796+.177*i, sign*.203, 1.625), (.093, .092, .062), 'horn', .021)
        for x in (-.408, .401):
            box((x, sign*.599, 1.39), (.306, 1.098, .161), 'graphite', .04)
            box((x, sign*.646, 1.462), (.149, .96, .099), 'dusk', .03)
            rod((x, sign*1.08, 1.456), (x, sign*1.08, 1.59), .121, 'ironrust', .094, 8)
    # Protect the blue fire in a bronze-edged socket behind the gun.
    x = PIVOTS['Heart'][0]
    rod((x, 0, 1.403), (x, 0, 1.542), .483, 'graphite', .531, 8)
    rod((x, 0, 1.531), (x, 0, 1.603), .533, 'ironrust', .491, 8)
    rod((x, 0, 1.597), (x, 0, 1.637), .471, 'basalt', n=8)
    for i in range(8):
        a = tau*(i+.5)/8
        end = 2.02 if i in (3, 4) else 1.892
        p = (x+.429*cos(a), .429*sin(a), 1.585)
        q = (x+.39*cos(a), .39*sin(a), end)
        rod(p, q, .086, 'graphite', .049, 6)
        rod(q, (x+.361*cos(a), .361*sin(a), end+.133), .062, 'horn', .009, 5)
    box((-.408, 0, 1.657), (.344, .329, .317), 'dusk', .047)
    rod((-.32, 0, 1.74), (-.194, 0, 1.74), .163, 'ironrust', .123, 8)
    m.part = 'Heart'
    rod((x, 0, 1.592), (x, 0, 1.82), .15, 'coldwick', .302, 7)
    rod((x, 0, 1.82), (x-.045, 0, 2.211), .302, 'coldwick', .024, 7)


def mandibles(m):
    box, rod = m.box, m.rod
    for s, label in ((1, 'JawL'), (-1, 'JawR')):
        m.part = label
        y = .76*s
        box((.014, y, 1.586), (1.258, .321, .229), 'basalt', .047)
        for x in (-.408, .401):
            box((x, y, 1.556), (.268, .418, .153), 'ironrust', .034)
            rod((x, y, 1.595), (x, y, 1.783), .173, 'graphite', .135, 8)
        # The outside ridge bows out; a flat inner edge leaves the dart passage clear.
        sections = [(-.611, .011, 1.709, .17, .126),
                    (-.383, .073, 1.824, .238, .189),
                    (.264, .116, 1.861, .244, .203),
                    (.77, .112, 1.859, .187, .167),
                    (1.169, .024, 1.812, .121, .101),
                    (1.492, -.167, 1.775, .009, .011)]
        points = [(x, y+s*offset+w*cos(a*tau/8), z+h*sin(a*tau/8))
                  for x, offset, z, w, h in sections for a in range(8)]
        m.add(points, prism(8, len(sections)), 'stone')
        # Three swept-back plates repeat the rhythm of the supporting vault.
        for j in range(3):
            x = -.386+.388*j
            z = 1.926+.049*j
            p = (x, y+s*.182, z-.077)
            q = (x-.153, y+s*.438, z+.122)
            tip = (x-.45, y+s*.562, z+.226)
            rod(p, q, .179, 'horn', .093, 6)
            rod(q, tip, .099, 'stone', .008, 6)
            rod((x, y+s*.127, z-.026), (x-.045, y+s*.19, z+.127), .087,
                'ironrust', .063, 7)
        rod((.487, y+s*.114, 2.007), (1.19, y+s*.02, 1.894), .054, 'horn', .021, 5)
        # A broad shoulder cap and pointed trailing spur behind the bone plate.
        rod((-.453, y+s*.045, 1.721), (-.457, y+s*.045, 1.998), .25, 'basalt', .209, 8)
        rod((-.453, y+s*.045, 1.993), (-.457, y+s*.045, 2.061), .217, 'ironrust', .194, 8)
        rod((-.457, y+s*.045, 2.049), (-.457, y+s*.045, 2.119), .112, 'stone', .097, 6)
        rod((-.491, y+s*.158, 1.797), (-.963, y+s*.48, 2.026), .146, 'horn', .106, 8)
        rod((-.942, y+s*.469, 2.015), (-1.338, y+s*.472, 2.35), .111, 'stone', .01, 7)


def dart(m):
    m.part = 'Spike'
    rod = m.rod
    rod((-.20, 0, 1.74), (1.045, 0, 1.74), .103, 'horn', .078, 8)
    for i in range(3):
        x = -.153+.081*i
        rod((x, 0, 1.74), (x+.053, 0, 1.74), .125, 'graphite' if i == 1 else 'ironrust', n=8)
    rod((.866, 0, 1.74), (1.048, 0, 1.74), .102, 'ironrust', .131, 8)
    # A flat, barbed lozenge with a raised centreline.
    m.add([MUZZLE['Muzzle'], (.993, -.194, 1.74), (1.078, 0, 1.871),
           (.993, .194, 1.74), (1.078, 0, 1.609), (.863, 0, 1.74)],
          [(0, 2, 1), (0, 3, 2), (0, 4, 3), (0, 1, 4),
           (5, 1, 2), (5, 2, 3), (5, 3, 4), (5, 4, 1)], 'stone')


def bone_watch():
    m = Model('NGT_B05_Mesh')
    m.sockets = dict(PIVOTS, **MUZZLE)
    m.colliders = [((0, 0, .62), (3.12, 3.12, 1.24))]
    plinth(m)
    vault(m)
    carriage(m)
    mandibles(m)
    dart(m)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= FOLDER
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', bone_watch)
    model = bone_watch()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {'Base': model.sockets, 'Rack': MUZZLE}.get(name)
        export_piece(model, name, [name], pivot, FOLDER, 'NGT_B05_', sockets)
    entry.update(Pivots=PIVOTS, Palette=NIGHT)
    (export_realm.OUT/'BoneWatch.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
