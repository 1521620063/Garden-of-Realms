"""TAI_B05. Three parallel launch cradles and two orbiting short swords, in metres."""
import json
from math import pi, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_mountain_gate import COLORS
from export_parts import export_piece
from export_spirit_circle import band, radial
from realm_geometry import Model, prism

SOCKETS = dict(Muzzle=(1.81, 0, 1.54))
PIVOTS = dict(Base=(0, 0, 0))


def sword(m, origin, scale, direction=1):
    def point(x, y=0, z=0):
        return (origin[0]+x*scale*direction, origin[1]+y*scale*direction, origin[2]+z*scale)

    # Diamond section, broad near the guard. A narrow jade spine stops before the tip.
    for width, height, end, material in ((.26, .085, 1.81, 'white'), (.093, .118, 1.32, 'mint')):
        vertices = []
        for x, w in ((-.69, .76), (-.46, 1), (end-.66, .67), (end, .015)):
            vertices.extend([point(x, width*w), point(x, 0, height*w),
                             point(x, -width*w), point(x, 0, -height*w)])
        m.add(vertices, prism(4, 4), material)
    m.rod(point(-1.49), point(-.62), .097*scale, 'graphite', n=8)
    for x in (-1.46, -1.31, -.89, -.71):
        m.rod(point(x-.044), point(x+.044), .124*scale, 'gold', n=8)
    for side in (-1, 1):
        m.rod(point(-.7), point(-.52, side*.4), .14*scale, 'gold', .083*scale, 6)
        m.rod(point(-.52, side*.4), point(-.32, side*.43), .085*scale, 'patina', .024*scale, 6)
        m.rod(point(-1.54), point(-1.75, side*.11, -.14), .057*scale, 'lacquer', .08*scale, 6)
    m.ball(point(-.68), (.18*scale, .17*scale, .18*scale), 'glass', detail=1)
    m.ball(point(-1.52), (.13*scale, .14*scale, .14*scale), 'mint', detail=1)


def ward():
    m = Model('TAI_B05_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0, 0, .29), (3.48, 3.48, .58))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    for low, high, r, cap, mat in (
            (0, .17, 1.96, 1.89, 'slate'), (.17, .23, 1.9, 1.9, 'gold'),
            (.23, .42, 1.9, 1.82, 'patina'), (.42, .54, 1.88, 1.86, 'silk'),
            (.54, .58, 1.67, 1.65, 'graphite'), (.58, .69, 1.27, 1.14, 'slate')):
        rod((0, 0, low), (0, 0, high), r, mat, cap, 8)
    for j in range(8):
        a = j*tau/8
        band(m, a+.035, a+pi/4-.035, 1.32, 1.5, .57, .62, 'mint', 4)
        box(radial(a, 1.72, .57), (.19, .19, .1), 'gold', .02, (0, 0, a+pi/4))
        box(radial(a+pi/8, 1.74, .33), (.085, .78, .155), 'lamp', rot=(0, 0, a+pi/8))
    for i, y in enumerate((0, -.86, .86)):
        scale = .79 if i else 1
        z = 1.19 if i else 1.54
        m.part = f'Rack{i}'
        PIVOTS[m.part] = (0, y, .58)
        for x in (-.55, .55):
            box((x, y, (z+.26)/2), (.42, .48, z-.9), 'patina', .036, taper=.76)
            box((x, y, z-.34), (.46, .52, .11), 'gold')
        box((0, y, z-.24), (2.18*scale, .61*scale, .19), 'graphite', taper=1.12)
        for side in (-1, 1):
            offset = y+side*.31*scale
            box((0, offset, z-.13), (2.31*scale, .1, .17), 'lacquer', .022)
            for sign in (-1, 1):
                rod((sign*.78*scale, offset, z-.15), (sign*1.24*scale, offset, z+.08),
                    .092, 'gold', .021, 6)
        m.part = f'Blade{i}'
        PIVOTS[m.part] = (0, y, z)
        sword(m, PIVOTS[m.part], scale)
    for i, side in enumerate((-1, 1)):
        m.part = f'Patrol{i}'
        PIVOTS[m.part] = (0, 0, .82)
        sword(m, (0, 1.71*side, .82), .39, -side)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SwordWard'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', ward)
    model = ward()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'SwordWard', 'TAI_B05_', SOCKETS if name == 'Base' else None)
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'SwordWard.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
