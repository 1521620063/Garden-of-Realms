"""FED_B09. Twin elevated launch racks with an independent radar, in metres."""
import json
from math import atan2
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Mount=(0, 0, .64), Radar=(0, 0, 1.84),
              RackL=(0, 1.17, 1.65), RackR=(0, -1.17, 1.65), Bolt=(0, 0, 0))


def skyshield(missile=False):
    m = Model('FED_B09_Mesh')
    m.sockets = dict(Rail_L=(.84, 1.17, 2.28), Rail_R=(.84, -1.17, 2.28))
    m.colliders = [((0, 0, .91), (3.65, 3.65, 1.82))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0, 0, .11), (3.92, 3.92, .22), 'graphite', .1)
    box((0, 0, .29), (3.78, 3.78, .29), 'ceramic', .13, taper=.94)
    for s in (-1, 1):
        box((0, s*1.56, .45), (2.56, .28, .15), 'steel')
        box((0, s*1.56, .53), (1.67, .16, .06), 'lamp')
        box((s*1.67, 0, .39), (.22, 1.58, .2), 'graphite')
        for y in (-1.62, 1.62):
            box((s*1.62, y, .33), (.61, .61, .38), 'steel', .08, taper=.82)
            box((s*1.62, y, .54), (.29, .24, .08), 'orange')
        for y in range(-2, 3):
            box((s*1.67, y*.27, .49), (.15, .12, .08), 'track')
    rod((0, 0, .39), (0, 0, .61), 1.33, 'track', end=1.18, n=24)
    rod((0, 0, .61), (0, 0, .69), 1.12, 'orange', n=24)
    m.part = 'Mount'
    rod((0, 0, .64), (0, 0, .88), 1.07, 'graphite', n=24)
    rod((0, 0, .87), (0, 0, 1.05), .96, 'steel', n=20)
    for s in (-1, 1):
        box((0, s*.79, 1.31), (.72, .39, .92), 'orange', .08, taper=.73)
        rod((0, s*.67, 1.65), (0, s*1.31, 1.65), .275, 'track', n=16)
        rod((0, s*1.50, 1.65), (0, s*1.56, 1.65), .19, 'orange', n=12)
    rod((0, 0, .95), (0, 0, 1.84), .23, 'steel', n=12)
    rod((0, 0, 1.39), (0, 0, 1.49), .27, 'lamp', n=12)
    m.part = 'Radar'
    box((0, 0, 2.06), (.25, 1.06, .69), 'graphite', .1)
    for y in (-.32, 0, .32):
        box((.145, y, 2.06), (.075, .29, .49), 'glass')
    box((.16, 0, 2.35), (.08, .68, .06), 'lamp')
    tilt = (0, -atan2(3, 4), 0)
    for s, name in ((1, 'RackL'), (-1, 'RackR')):
        m.part = name
        y = s*1.17
        box((0, y, 1.65), (2.06, .68, .76), 'ceramic', .095, rot=tilt)
        box((-.76, y, 1.08), (.18, .72, .81), 'orange', rot=tilt)
        box((.82, y, 2.265), (.08, .62, .69), 'steel', rot=tilt)
        for side in (-.15, .15):
            for h in (-.17, .17):
                box((.864-.6*h, y+side, 2.298+.8*h), (.09, .24, .26), 'graphite', rot=tilt)
        box((-.25, y, 1.97), (1.26, .18, .055), 'orange', rot=tilt)
    if missile:
        m.part = 'Bolt'
        rod((-.69, 0, 0), (0, 0, 0), .105, 'white', n=8)
        rod((0, 0, 0), (.29, 0, 0), .105, 'orange', end=.02, n=8)
        rod((-1.2, 0, 0), (-.69, 0, 0), .035, 'amber', end=.13, n=8)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'SkyShield'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', skyshield)
    model = skyshield(missile=True)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        label = 'Rail_' + name[-1]
        sockets = {label: model.sockets[label]} if name.startswith('Rack') else None
        export_piece(model, name, [name], pivot, 'SkyShield', 'FED_B09_', sockets)
    entry['Pivots'] = PIVOTS
    (export_realm.OUT/'SkyShield.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
