"""NGT_B01. Three lancets, a broken cornice and the register of Tomorrow."""
from math import cos, sin, tau
from pathlib import Path
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_soul_cart import NIGHT
from realm_geometry import Model, PALETTE

COLORS = dict(NIGHT, vellum='FFE2AB', iris='7066BD')
PALETTE.update(COLORS)
PIVOTS = dict(Base=(0, 0, 0), Hall=(-2.65, 0, .86), Arch=(-1.55, 3.46, .86),
              Door=(3.14, .59, 2.13), Glass=(-1.24, 0, 4.05), Beacon=(-2.7, 0, 7.62),
              Keeper=(.16, 2.28, .92), Page=(.83, 2.28, 1.94), Crack=(-2.65, 0, .86))


def night_court():
    m = Model('NGT_B01_Mesh')
    m.sockets = dict(Exit=(8.5, 0, 0), Beacon=PIVOTS['Beacon'])
    m.colliders = [((-.2, 0, .46), (8.52, 9.54, .92)), ((-2.7, 0, 2.94), (3.1, 4.2, 4.08))]
    box, rod, ball = m.box, m.rod, m.ball
    m.part = 'Base'
    for z, x, y, mat in ((.16, 8.96, 10.38, 'graphite'), (.46, 8.61, 9.97, 'dusk'), (.76, 8.33, 9.69, 'basalt')):
        box((-.43, 0, z), (x, y, .32), mat, .11)
    for i in range(6):
        box((3.9+.351*i, 0, .42-.071*i), (.419, 2.92, .84-.142*i), 'dusk', .049)
    for s in (-1, 1):
        for i in range(4):
            box((2.55, s*(1.52+i*.847), 1.41), (1.92, .81, 1.), 'graphite', .105)
            box((2.55, s*(1.52+i*.847), 1.99), (2.01, .797, .234), 'dusk', .085)
        for x in (1.78, 3.28):
            y = 1.39*s
            rod((x, y, .92), (x, y, 3.21), .242, 'basalt', .151, 8)
            rod((x, y, 3.21), (x-.27, y, 3.93), .211, 'horn', .009, 7)
        box((3.09, s*1.39, 2.69), (.35, .27, .81), 'lamp', .066)
        rod((3.14, 1.44*s, 3.13), (3.14, 0, 4.04), .142, 'dusk', .15, 7)
        m.part = 'Door' if s == 1 else 'DoorMirror'
        box((3.14, .59*s, 2.13), (.192, 1.178, 2.42), 'ironrust', .069)
        box((3.24, .59*s, 2.13), (.094, .905, 2.11), 'basalt', .034)
        rod((3.31, .18*s, 1.41), (3.31, .955*s, 2.85), .065, 'horn')
        m.part = 'Base'
    # Warm book light stays on the desk, away from the blue lancets.
    box((.83, 2.28, 1.32), (.65, 2.34, .87), 'wood', .083)
    box((.83, 2.28, 1.81), (.939, 2.81, .158), 'ironrust', .071)
    for s in (-1, 1):
        box((.83, 2.28+.298*s, 1.929), (.694, .591, .083), 'vellum', .022)
        rod((.83, 2.28+1.09*s, 1.88), (.83, 2.28+1.09*s, 2.14), .122, 'graphite')
        ball((.83, 2.28+1.09*s, 2.24), (.152, .152, .237), 'amber', detail=1)
    m.part = 'Page'
    box((.83, 2.561, 2.01), (.64, .564, .04), 'vellum', .012)
    for i in range(3):
        box((.64+.168*i, 2.56, 2.034), (.043, .41, .015), 'ironrust')
    m.part = 'Keeper'
    rod((.16, 2.28, .92), (.16, 2.28, 2.13), .416, 'iris', .242, 8)
    ball((.232, 2.28, 2.369), (.279, .285, .343), 'graphite')
    box((.464, 2.28, 2.34), (.086, .276, .064), 'coldwick')
    for s in (-1, 1):
        rod((.16, 2.28+.25*s, 2.03), (.659, 2.28+.43*s, 2.04), .132, 'dusk', .071)
    # Repeated pointed vaults. The two wings use the same chipped cap.
    def vault(x, y, width, spring, peak, depth):
        box((x, y, (spring+.89)/2), (depth, width*2, spring-.88), 'basalt', .163)
        for s in (-1, 1):
            edge = y+s*width
            rod((x, edge, .91), (x, edge, spring+.12), .305, 'dusk', .227, 8)
            rod((x, edge, spring), (x, y, peak), .319, 'dusk', .204, 8)
            front = x+depth*.51
            for a, b in (((front, edge, 1.08), (front, edge, spring)),
                         ((front, edge, spring), (front, y, peak))):
                rod(a, b, .124, 'horn', .102, 7)
            for i in range(3):
                z = spring+(peak-spring)*i/3
                rod((x-depth*.46, y+s*width*(1-i/3), z),
                    (x+depth*.46, y+s*width*(1-i/3), z), .181 if i else .245, 'graphite', n=8)
        rod((x, y, spring-.4), (x, y, peak+.2), width*.973, 'basalt', .16, 8)

    for s in (1, -1):
        m.part = 'Arch' if s == 1 else 'ArchMirror'
        vault(-1.55, s*3.46, 1.021, 3.67, 5.18, 2.46)
        for j in range(3):
            box((-.29, s*(3.46+(j-1)*.427), 2.71), (.124, .239, 1.78 if j == 1 else 1.35), 'coldwick', .045)
        for i in range(4):
            box((-.338, s*(2.711+i*.431), 3.728), (.61, .372, .26 if i < 3 else .112), 'dusk', .037)
        rod((-1.55, 3.46*s, 5.01), (-1.55, 3.46*s, 5.83), .228, 'ironrust', .022, 7)
    m.part = 'Hall'
    vault(-2.65, 0, 1.791, 4.96, 6.91, 2.62)
    for s in (-1, 1):
        rod((-2.69, s*1.73, 4.81), (-2.69, s*1.73, 6.06), .287, 'ironrust', .026, 7)
        rod((-1.197, s*1.33, 1.09), (-1.197, s*1.33, 3.82), .148, 'graphite')
        rod((-1.197, s*1.33, 3.82), (-1.197, 0, 5.85), .158, 'graphite')
    m.part = 'Glass'
    rod((-1.34, 0, 4.05), (-1.18, 0, 4.05), 1.24, 'iris', n=16)
    for i in range(8):
        a = tau*i/8
        rod((-1.149, .27*cos(a), 4.05+.27*sin(a)),
            (-1.149, 1.047*cos(a), 4.05+1.047*sin(a)), .108, 'coldwick', .212, 6)
        rod((-1.114, 1.178*cos(a), 4.05+1.178*sin(a)),
            (-1.114, 1.178*cos(a+tau/8), 4.05+1.178*sin(a+tau/8)), .067, 'horn', n=6)
    ball((-1.07, 0, 4.05), (.152, .28, .28), 'lamp', detail=1)
    for i in range(-2, 3):
        box((-1.248, i*.41, 2.07), (.187, .224, 1.56), 'coldwick', .049)
    m.part = 'Beacon'
    rod((-2.7, 0, 6.68), (-2.7, 0, 7.25), .317, 'ironrust', .635, 8)
    for i in range(6):
        a = tau*i/6
        rod((-2.7+.481*cos(a), .481*sin(a), 7.16),
            (-2.7+.829*cos(a), .829*sin(a), 7.86 if i else 7.46), .168, 'horn', .027, 7)
    ball((-2.7, 0, 7.62), (.338, .338, .546), 'lamp')
    m.part = 'Crack'
    for s in (1, -1):
        pts = [(-.94, s*y, z) for y, z in ((.71, 5.05), (.32, 4.35), (.71, 3.88), (.42, 3.01), (.91, 2.32))]
        for a, b in zip(pts, pts[1:]):
            rod(a, b, .081, 'graphite', n=5)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'NightCourt'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/EternalNight', night_court)
    export_realm.reset()
    model = night_court()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'NightCourt', 'NGT_B01_')
    entry.update(Pivots=PIVOTS, Palette=COLORS)
    (export_realm.OUT/'NightCourt.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
