"""FED_U09 quadrotor, tool sockets and ground cue in metres."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE


PIVOTS = dict(Body=(0, 0, 0), Rotor=(.83, 1.02, .71), Shadow=(0, 0, 0))


def drone():
    m = Model('FED_U09_Mesh')
    box, rod = m.box, m.rod
    m.colliders = [((0, 0, .51), (1.94, 1.39, .72))]
    rod((-.67, 0, .41), (-.67, 0, .68), .078, 'steel')
    rod((-.67, 0, .68), (-.67, 0, .77), .089, 'orange')
    box((0, 0, .16), (1.94, 1.20, .59), 'ceramic', .16, taper=.74)
    box((.49, 0, .39), (.76, .87, .29), 'glass', .08)
    box((.94, 0, .15), (.14, .64, .18), 'lamp')
    box((-.32, 0, .47), (.65, .67, .08), 'lamp')
    box((-.94, 0, .12), (.22, .77, .36), 'graphite', .07)
    for s in (-1, 1):
        for x in (-.83, .83):
            y = 1.02*s
            m.part = 'Body'
            rod((0, 0, .14), (x, y, .23), .132, 'steel')
            m.arc((x, y, .31), .50, .084, 'orange', segments=16)
            rod((x, y, .10), (x, y, .39), .105, 'graphite')
            m.part = 'Rotor' if x > 0 and s > 0 else f'Fan{x}_{s}'
            for sign in (-1, 1):
                box((x+.23*sign, y+.03*sign, .32), (.39, .12, .04), 'track')
                box((x+.385*sign, y+.03*sign, .35), (.065, .12, .03), 'white')
    for side, suffix in ((1, 'L'), (-1, 'R')):
        y = side*.69
        m.part = 'Body'
        rod((.26, side*.32, -.02), (.26, y, -.23), .14, 'graphite')
        m.part = 'Arm'+suffix
        PIVOTS[m.part] = (.26, y, .16)
        box((.67, y, -.23), (.89, .22, .22), 'steel', .05)
        box((.71, y, -.10), (.48, .18, .072), 'orange')
        rod((1.1, y-.16, -.23), (1.1, y+.16, -.23), .16, 'graphite')
        m.part = 'Tool'+suffix
        PIVOTS[m.part] = (1.1, y, .16)
        rod((1.1, y, -.23), (1.81, y, -.23), .12, 'ceramic')
        rod((1.62, y, -.23), (1.85, y, -.23), .15, 'orange')
        rod((1.85, y, -.23), (2.04, y, -.23), .11, 'graphite', .055)
        rod((2.04, y, -.23), (2.13, y, -.23), .061, 'lamp')
        m.sockets['Tool_'+suffix] = (2.13, y, .16)
    for vertices, _, _ in m.parts.values():
        for vertex in vertices:
            vertex.z += 39
    return m


if __name__ == '__main__':
    PALETTE['veil'] = '8377A8'
    export_realm.OUT = export_realm.OUT / 'Drone'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', drone)
    model = drone()
    model.part = 'Shadow'
    model.rod((0, 0, 0), (0, 0, .012), .73, 'veil', n=24)
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        sockets = {'Tool_'+name[-1]: model.sockets['Tool_'+name[-1]]} if name.startswith('Tool') else {}
        export_piece(model, name, [name], pivot, 'Drone', 'FED_U09_', sockets)
    entry['Pivots'] = PIVOTS
    entry['Palette'] = {'veil': PALETTE['veil']}
    (export_realm.OUT / 'Drone.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
