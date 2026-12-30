"""Original FED_U03 rifleman geometry in metre space."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from realm_geometry import Model
from export_parts import export_piece

PIVOTS = dict(Body=(0, 0, .91), Head=(.04, 0, 1.55), Rifle=(.06, -.42, 1.16))


def rifleman():
    m = Model('FED_U03_Mesh')
    box, rod, ball = m.box, m.rod, m.ball
    m.sockets = {'Muzzle': (1.51, -.42, 1.16)}
    m.colliders = [((0, 0, 1.0), (0.76, 0.58, 1.9))]

    # A forward-facing visor, clipped helmet corners and a seat stripe on the crown.
    box((0, 0, .97), (.43, .46, .38), 'graphite', .06)
    box((0, 0, 1.28), (.50, .58, .49), 'ceramic', .08, taper=1.09)
    box((-.29, 0, 1.26), (.20, .45, .54), 'steel', .045)
    box((-.39, 0, 1.39), (.035, .34, .08), 'orange', .01)
    m.part = 'Head'
    ball((.04, 0, 1.59), (.21, .21, .22), 'graphite', detail=2)
    box((.04, 0, 1.77), (.55, .56, .34), 'ceramic', .07)
    box((.265, 0, 1.74), (.15, .50, .14), 'glass', .035)
    box((.08, 0, 1.90), (.63, .61, .10), 'steel', .035)
    box((.08, 0, 1.954), (.48, .17, .035), 'lamp', .01)

    for side in (-1, 1):
        suffix = 'R' if side < 0 else 'L'
        y = side * .19
        knee = (.09 + side * .11, y, .49)
        ankle = (side * .18, y, .13)
        m.part = 'Thigh' + suffix
        PIVOTS[m.part] = (0, y, .91)
        rod((0, y, .91), knee, .141, 'graphite', .12)
        m.part = 'Boot' + suffix
        PIVOTS[m.part] = knee
        rod(knee, ankle, .12, 'steel', .105)
        box((knee[0] + .08, y, .49), (.15, .22, .21), 'ceramic', .04)
        box((ankle[0] + .06, y, .095), (.39, .25, .19), 'graphite', .04)
        m.part = 'Arm' + suffix
        PIVOTS[m.part] = (0, side * .37, 1.37)
        box((0, side * .39, 1.39), (.38, .28, .25), 'ceramic', .045)
        box((0, side * .40, 1.515), (.23, .18, .03), 'lamp', .01)
        elbow = (.07, -.44, .97) if side < 0 else (.39, .26, 1.00)
        hand = (.28, -.42, 1.06) if side < 0 else (.70, -.36, 1.09)
        rod((0, side * .37, 1.37), elbow, .115, 'graphite', .09)
        m.part = 'Forearm' + suffix
        PIVOTS[m.part] = elbow
        rod(elbow, hand, .105, 'steel', .08)
        ball(hand, (.12, .115, .11), 'graphite')

    m.part = 'Rifle'
    box((.62, -.42, 1.16), (1.12, .16, .16), 'steel', .03)
    box((.30, -.42, 1.16), (.38, .20, .24), 'graphite', .03)
    box((.84, -.42, 1.16), (.12, .24, .28), 'orange', .02)
    rod((1.02, -.42, 1.16), (1.42, -.42, 1.16), .045, 'graphite', .025, n=8)
    box((1.45, -.42, 1.16), (.12, .14, .14), 'steel', .02)
    rod((.38, -.42, 1.06), (.57, -.42, .82), .04, 'graphite', .025, n=8)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT / 'Rifleman'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Federation', rifleman)
    export_realm.reset()
    model = rifleman()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Rifleman', 'FED_U03_',
                     sockets=model.sockets if name == 'Rifle' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT / 'Rifleman.json').write_text(
        json.dumps(entry, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
