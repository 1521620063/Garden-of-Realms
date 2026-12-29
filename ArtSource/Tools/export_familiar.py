"""ARC_U02. Star-eyed ground familiar, +X forward, coordinates in metres."""
from math import pi, sin, cos, tau
from pathlib import Path
import sys
import json

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model
from export_collector import EXTRA

PIVOTS = dict(Body=(0, 0, .81), Ear=(.64, .32, 1.43), Eye=(1.23, 0, 1.19),
              Paw=(.5, .32, .74), Tail=(-.76, 0, .9), Spark=(1.51, 0, 1.19))


def familiar():
    m = Model('ARC_U02_Mesh')
    m.sockets = dict(Sensor=PIVOTS['Eye'], Muzzle=PIVOTS['Spark'])
    m.colliders = [((.16, 0, .82), (2.35, 1.14, 1.62))]
    m.ball((-.09, 0, .85), (1., .53, .52), 'indigo', detail=3)
    m.ball((-.51, 0, .86), (.52, .58, .55), 'indigo')
    m.ball((.49, 0, .88), (.53, .57, .62), 'white')
    m.rod((.52, 0, 1.), (.68, 0, 1.17), .6, 'gold', .55, 12)
    m.ball((.91, 0, 1.26), (.49, .58, .52), 'indigo', detail=3)
    m.ball((1.15, 0, .99), (.26, .35, .18), 'white')
    for s in (-1, 1):
        m.rod((.97, s*.34, 1.14), (.68, s*.75, 1.03), .21, 'white', .025, 5)
        m.rod((.59, s*.28, 1.), (.06, s*.72, .99), .19, 'gold', .018, 5)
        m.rod((.19, s*.25, 1.23), (-.47, s*.4, 1.29), .1, 'rune', .024, 5)
    m.rod((.04, 0, 1.27), (.04, 0, 1.43), .26, 'gold', .19, 4)
    m.rod((.04, 0, 1.41), (.04, 0, 1.55), .17, 'lamp', .02, 4)
    m.part = 'Eye'
    m.rod((1.2, 0, 1.19), (1.39, 0, 1.19), .33, 'gold', .29, 12)
    m.ball((1.4, 0, 1.19), (.102, .27, .27), 'crystal')
    for a in range(4):
        m.rod((1.493, 0, 1.19), (1.475, .23*cos(a*pi/2), 1.19+.23*sin(a*pi/2)), .071, 'indigo', .007, 5)
    for s in (1, -1):
        m.part = 'Ear' if s == 1 else 'EarFar'
        m.rod((.64, s*.32, 1.43), (.33, s*.73, 2.54), .29, 'indigo', .027, 6)
        m.rod((.83, s*.36, 1.55), (.37, s*.73, 2.5), .19, 'rune', .025, 5)
        m.rod((.56, s*.42, 1.74), (.53, s*.46, 1.83), .258, 'gold', .236, 6)
        for j in range(3):
            m.rod((.53, s*(.45+.07*j), 1.73+.16*j), (-.24+.16*j, s*(.76+.08*j), 1.96+.22*j),
                  .148, 'white' if j != 1 else 'gold', .014, 5)
        for x in (.5, -.54):
            m.part = 'Paw' if s == 1 and x > 0 else f'Leg_{s}_{int(100*x)}'
            m.rod((x, s*.32, .74), (x-.12, s*.4, .36), .19, 'indigo', .145, 7)
            m.rod((x-.12, s*.4, .36), (x, s*.4, .14), .135, 'white', .115, 7)
            m.rod((x-.116, s*.4, .37), (x-.091, s*.4, .31), .162, 'gold', .15, 7)
            m.ball((x+.065, s*.4, .127), (.24, .18, .127), 'indigo')
    m.part = 'Tail'
    points = [(-.76,0,.9), (-1.21,-.12,1.), (-1.69,-.28,1.3), (-2.19,-.29,1.56),
              (-2.56,-.06,1.74), (-2.77,.27,1.87), (-2.84,.6,2.05)]
    widths = [.2, .26, .38, .37, .29, .19, .018]
    for i, mat in enumerate(('gold', 'indigo', 'indigo', 'gold', 'white', 'rune')):
        m.rod(points[i], points[i+1], widths[i], mat, widths[i+1], 9)
        if i:
            m.ball(points[i], (widths[i],)*3, mat)
    m.part = 'Spark'
    for i in range(6):
        a = tau*i/6
        m.rod(PIVOTS['Spark'], (1.51, .34*cos(a), 1.19+.34*sin(a)), .082, 'amber', .008, 4)
    return m


if __name__ == '__main__':
    export_realm.OUT = export_realm.OUT/'Familiar'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Arcane', familiar)
    export_realm.reset()
    model = familiar()
    for name, pivot in PIVOTS.items():
        export_piece(model, name, [name], pivot, 'Familiar', 'ARC_U02_')
    entry.update(Pivots=PIVOTS, Palette=EXTRA)
    (export_realm.OUT/'Familiar.json').write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
