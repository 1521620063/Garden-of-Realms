"""TAI_U02. Wind scout with a knotted topknot, split mantle and a willow blade, metres."""
from math import pi
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Body=(0, 0, 1.11), Head=(.03, 0, 1.86), Cape=(-.12, 0, 1.78),
              Sleeve=(0, -.32, 1.75), Palm=(.2, -.49, 1.39), Leaf=(.67, -.34, 1.72),
              Thigh=(0, -.165, 1.11), Boot=(.065, -.165, .6))


def disciple():
    m = Model('TAI_U02_Mesh')
    m.sockets = dict(Hand_R=PIVOTS['Leaf'], Sensor=(.23, 0, 2.12))
    m.colliders = [((0, 0, 1.2), (.81, 1.15, 2.4))]
    box, rod, ball = m.box, m.rod, m.ball
    rod((0, 0, 1.06), (0, 0, 1.81), .205, 'white', .335, 10)
    rod((0, 0, .88), (0, 0, 1.28), .39, 'glass', .215, 12)
    rod((0, 0, 1.17), (0, 0, 1.29), .266, 'mint', .25)
    box((.265, 0, 1.23), (.06, .15, .15), 'gold', .02, (pi/4, 0, 0))
    rod((.04, 0, 1.77), (.04, 0, 1.99), .135, 'horn')
    for s in (-1, 1):
        rod((.13, s*.22, 1.84), (.252, -s*.08, 1.39), .055, 'mint', .041, 6)
        box((-.26, s*.18, 1.04), (.08, .29, .68), 'white', .02, (s*.31, .32, 0), .69)

    m.part = 'Head'
    ball((.057, 0, 2.09), (.226, .2, .263), 'horn')
    ball((-.028, 0, 2.195), (.266, .239, .243), 'graphite')
    for s in (-1, 1):
        rod((.264, s*.048, 2.113), (.229, s*.134, 2.141), .019, 'graphite', .012, 6)
        rod((.073, s*.198, 2.23), (.026, s*.18, 1.917), .072, 'graphite', .006, 7)
    rod((-.088, 0, 2.31), (-.154, 0, 2.53), .127, 'mint', .117)
    rod((-.14, -.33, 2.463), (-.14, .33, 2.463), .027, 'gold')
    ball((-.18, 0, 2.639), (.18, .16, .235), 'graphite', (0, -.34, 0))
    rod((-.16, 0, 2.56), (-.54, 0, 2.37), .127, 'graphite', .088)
    rod((-.54, 0, 2.37), (-.76, 0, 2.14), .09, 'graphite', .008)
    for s in (-1, 1):
        rod((-.13, s*.09, 2.48), (-.72, s*.22, 2.6+s*.105), .052, 'signal', .012, 5)

    m.part = 'Cape'
    rod((0, 0, 1.71), (0, 0, 1.91), .425, 'mint', .23, 12)
    for s in (-1, 1):
        # Separate flared panels leave a notch beneath the topknot.
        a, b = (-.065, s*.265, 1.765), (-.685, s*.534, 1.413)
        rod(a, b, .214, 'mint', .254, 7)
        rod(b, (-.793, s*.56, 1.365), .259, 'white', .276, 7)
        rod((-.783, s*.56, 1.369), (-.917, s*.637, 1.326), .275, 'glass', .161, 7)
        ball((-.444, s*.436, 1.812), (.174, .129, .05), 'lamp', (0, -.41, -s*.41))

    for s in (-1, 1):
        suffix = '' if s == -1 else 'Far'
        m.part = 'Sleeve'+suffix
        rod((0, s*.32, 1.75), (.2, s*.49, 1.39), .164, 'white', .134)
        rod((.12, s*.43, 1.535), (.16, s*.46, 1.45), .157, 'glass', .148)
        m.part = 'Palm'+suffix
        rod((.2, s*.49, 1.39), (.48, s*.4, 1.583), .175, 'white', .103)
        rod((.465, s*.41, 1.573), (.544, s*.388, 1.634), .118, 'mint', .089)
        ball((.566, s*.38, 1.648), (.113, .068, .072), 'horn', (0, -.57, 0))
        for j in (-1, 1):
            rod((.591, s*.382+j*.023, 1.67), (.71, s*.336+j*.029, 1.746), .023, 'horn', .017, 6)
        m.part = 'Thigh'+suffix
        rod((0, s*.165, 1.11), (.065, s*.165, .6), .165, 'graphite', .109)
        m.part = 'Boot'+suffix
        rod((.065, s*.165, .624), (-.03, s*.165, .135), .121, 'glass', .083)
        for j in range(3):
            z = .37+.079*j
            rod((.193*z-.055, s*.165, z), (.193*z-.047, s*.165, z+.041), .12, 'mint', .115, 8)
        box((.048, s*.165, .096), (.389, .203, .186), 'graphite', .043, taper=.74)
        rod((.143, s*.165, .077), (.301, s*.165, .137), .085, 'white', .03, 7)
    m.part = 'Leaf'
    rod((.67, -.34, 1.72), (.87, -.425, 1.92), .014, 'mint', .102, 5)
    rod((.87, -.425, 1.92), (1.046, -.48, 2.254), .102, 'mint', .003, 5)
    rod((.67, -.34, 1.72), (1.046, -.48, 2.254), .02, 'gold', .005, 5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Disciple'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Taixu', disciple)
    export_realm.reset()
    model = disciple()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Disciple', 'TAI_U02_')
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'Disciple.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
