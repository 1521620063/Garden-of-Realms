"""ARC_U07 and ARC_U09. Shared Arcane tailoring, individual weapons in metres."""
from pathlib import Path
import sys
import json
from math import pi

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_scholars import scholar, EXTRA
from export_parts import export_piece
from realm_geometry import Model


def specialist(kind):
    m = Model(f'ARC_U0{kind}_Mesh')
    sample, _ = scholar(3)
    m.colliders = sample.colliders
    for name in ('Body', 'Arm', 'Cuff', 'Palm', 'Thigh', 'Boot'):
        for suffix in ('', 'Other'):
            if name+suffix in sample.parts:
                m.parts[name+suffix] = sample.parts[name+suffix]
    box, rod, ball = m.box, m.rod, m.ball
    pivots = dict(Head=(.03, 0, 1.70), Hem=(-.10, 0, 1.08))
    m.part = 'Head'
    ball((.064, 0, 1.85), (.184, .176, .215), 'horn')
    for side in (-1, 1):
        ball((.219, side*.075, 1.87), (.022, .029, .026), 'graphite', detail=1)
    if kind == 7:
        ball((-.04, 0, 1.96), (.238, .208, .202), 'indigo')
        rod((-.04, 0, 2.05), (-.40, 0, 2.29), .16, 'indigo', .105)
        rod((-.23, 0, 2.18), (-.31, 0, 2.23), .154, 'gold', .142)
        for side in (-1, 0, 1):
            rod((-.35, 0, 2.25), (-.82, side*.19, 2.14-.10*abs(side)), .127, 'rune', .012, 6)
        rod((.20, -.162, 1.93), (.20, .162, 1.93), .037, 'gold', n=7)
        m.part = 'Hem'
        for s in (-1, 1):
            box((-.25, s*.23, .88), (.48, .35, .52), 'indigo', .06, (s*.32,.55,0), .65)
            box((-.377, s*.30, .694), (.44, .29, .048), 'gold', .012, (s*.32,.55,0))
        for sign, suffix in ((-1, 'R'), (1, 'L')):
            m.part = 'Blade'+suffix
            hand = (.51, sign*.48, 1.22)
            pivots[m.part] = hand
            m.sockets['Hand_'+suffix] = hand
            rod((.27, sign*.55, 1.25), (.60, sign*.57, 1.27), .112, 'gold', .078, 8)
            ball((.52, sign*.59, 1.30), (.14,.098,.106), 'rune')
            def edge(t, w, h):
                return (.50+.76*t-.65*w, sign*(.57+.65*t+.76*w), 1.27+.32*t+h)
            for a,b,r in ((0,.34,.115),(.36,.70,.15),(.72,1.11,.09)):
                points = [edge(a,-r,0),edge(a,r,0),edge(a,0,.082),edge(a,0,-.063),
                          edge(b,-.025,0),edge(b,.035,0),edge(b,0,.034),edge(b,0,-.025)]
                m.add(points,[(0,2,1,3),(4,7,5,6),(0,4,6,2),(2,6,5,1),(1,5,7,3),(3,7,4,0)],
                      'crystal' if a else 'white')
                rod(edge(a,0,.06),edge(b,0,.036),.026,'rune',.012,5)
            rod(edge(0,0,-.02),edge(.85,0,-.01),.048,'gold',.02,6)
    else:
        m.parts['Hem'] = sample.parts['Hem']
        ball((-.07, 0, 1.913), (.237,.267,.295), 'white')
        rod((-.13,0,2.01),(-.36,0,2.26),.19,'white',.024,7)
        for s in (-1,1):
            rod((.10,.19*s,1.70),(.071,.17*s,2.08),.081,'white',.061)
            rod((.162,.177*s,1.81),(.13,.148*s,2.047),.022,'gold')
        ball((.134,0,2.067),(.067,.074,.091),'mint',detail=1)
        m.part = 'Spine'
        m.sockets['Book'] = pivots['Spine'] = (.51,0,1.30)
        rod((.12,0,1.30),(.94,0,1.30),.071,'earth',n=8)
        ball((.948,0,1.31),(.083,.079,.081),'mint')
        for i in range(3):
            rod((.24+.26*i,0,1.30),(.28+.26*i,0,1.30),.08,'gold',n=8)
        for s, suffix in ((-1,'R'),(1,'L')):
            m.part = 'Leaf'+suffix
            pivots[m.part] = pivots['Spine']
            box((.51,.343*s,1.292),(.83,.665,.058),'earth',.025)
            box((.51,.344*s,1.338),(.79,.60,.072),'stone',.03)
            box((.51,.344*s,1.39),(.78,.613,.038),'white',.014)
            for x in (.17,.85):
                box((x,.61*s,1.337),(.17,.14,.105),'gold',.025)
            for i in range(4):
                box((.30+i*.11,.323*s,1.414),(.023,.29+.057*(i%2),.012),'indigo',.004)
            box((.82,.28*s,1.414),(.36,.068,.015),'mint',.006)
        # A unit-length beam is only exported as a runtime piece, never baked into the book.
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for kind, folder in ((7,'LightningWalker'),(9,'Healer')):
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: specialist(kind)[0])
        model, pivots = specialist(kind)
        if kind == 9:
            model.part = 'Link'
            model.rod((0,0,0),(1,0,0),.034,'mint',.023,7)
            model.rod((0,0,.016),(1,0,.016),.014,'white',.009,6)
            pivots['Link'] = (0,0,0)
        for name, pivot in pivots.items():
            export_realm.reset()
            export_piece(model,name,[name],pivot,folder,f'ARC_U0{kind}_')
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
