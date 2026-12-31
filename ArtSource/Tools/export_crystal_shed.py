"""Emerald crystal shed. Open weighing court faces Blender -Y. Metres."""
import json
from math import sin, cos, tau, pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0, 0, 0), Frame=(0, 0, .3), Lashings=(0, 0, .3),
              Roof=(0, 1.6, 3.62), Streamers=(0, -.49, 3.63),
              Door=(.85, .2, 1.62), Beam=(-.88, -2.66, 4.82),
              Weight=(-3.14, -2.66, 4.82), Ropes=(1.51, -2.66, 4.82),
              Pan=(1.51, -2.66, 2.28), Sacks=(1.51, -2.66, 1.26))


def awning(m):
    """Sewn panels held by the central ridge and the two outriggers."""
    m.part = 'Roof'
    def at(x, v):
        return (3.73*x, 1.61+2.17*v, 5.77-2.08*abs(v)**.68+.34*x*x-.08*cos(3*pi*x))

    for k in range(-6, 6):
        u, w = k/6, (k+1)/6
        for s in (-1, 1):
            for a, b in ((0, .34), (.34, .75), (.75, 1)):
                q = [at(u, a*s), at(w, a*s), at(w, b*s), at(u, b*s)]
                if s < 0:
                    q.reverse()
                m.add(q+[(x,y,z-.094) for x,y,z in q],
                      [(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],
                      'leaf' if k in (-6, -5, 4, 5) or b == 1 else 'white')
                if k % 2 == 0:
                    m.rod(at(u, s*a), at(u, s*b), .047, 'lamp' if k in (-4,4) else 'horn', n=6)
            m.rod(at(u, s), at(w, s), .069, 'gold', n=7)
        m.rod(at(u, 0), at(w, 0), .094, 'bark', n=8)
    m.part = 'Streamers'
    for k in range(-6, 6):
        x,y,z = at((k+.5)/6, -1)
        m.box((x,y,z-.206), (.611,.091,.42), 'moss', taper=1.03)
        m.rod((x,y,z-.38), (x,y,z-.63), .227, 'bud' if k%2 else 'horn', .016, 6)
        m.ball((x,y-.09,z-.25), (.062,.038,.11), 'amber', detail=1)


def balance(m):
    x,y,z = PIVOTS['Beam']
    rod = m.rod
    m.part = 'Beam'
    rod((-3.58,y,z), (1.95,y,z), .164, 'wood', .133, 9)
    for i in range(17):
        u = -2.97 + i*.27
        rod((u,y,z), (u+.051,y,z), .184, 'horn' if i%4 else 'gold', n=8)
    rod((x,y-.35,z), (x,y+.35,z), .324, 'gold', n=12)
    rod((x,y-.42,z), (x,y-.35,z), .197, 'lamp', n=9)
    for u in (-3.14,1.51):
        rod((u-.091,y,z),(u+.09,y,z),.239,'earth',n=8)
    m.part = 'Weight'
    rod((-3.14,y,z),(-3.14,y,3.45),.088,'horn')
    rod((-3.14,y,3.65),(-3.14,y,2.85),.28,'slate',.57,8)
    rod((-3.14,y,2.85),(-3.14,y,2.71),.598,'gold',.48,8)
    rod((-3.14,y,2.71),(-3.14,y,2.52),.49,'earth',.23,8)
    m.part = 'Ropes'
    rod(PIVOTS['Ropes'], PIVOTS['Pan'], .069, 'horn', n=8)
    for h in (4.61, 2.47):
        rod((1.51,y,h-.1), (1.51,y,h+.1), .103, 'gold')
    m.part = 'Pan'
    for i in range(4):
        a = (i+.5)*tau/4
        rod(PIVOTS['Pan'], (1.51+1.01*cos(a),y+1.01*sin(a),1.37), .045,'horn',n=6)
    for h,r,t,c in ((1.07,.71,.83,'earth'),(1.17,.83,.97,'wood'),(1.27,.97,1.028,'gold')):
        rod((1.51,y,h), (1.51,y,h+.1),r,c,t,16)
    m.arc((1.51,y,1.38),.994,.059,'bark',segments=16)
    m.part = 'Sacks'
    for s in (-1,1):
        u = 1.51+s*.358
        m.ball((u,y,1.632),(.39,.485,.4),'hide')
        rod((u,y,1.7),(u,y,2.02),.29,'horn',.13,8)
        rod((u,y,1.94),(u,y,2.01),.18,'gold',n=8)
        for i in range(3):
            p = (u+.14*(i-1),y+.06*(i%2),2.15-.09*abs(i-1))
            rod((u,y,1.98),p,.09,'mint',.055,5)


def shed():
    m = Model('EMR_B02_Mesh')
    m.sockets = dict(Dock=(0,-5.5,0), Exit=(0,-6.5,0))
    m.colliders = [((0,0,1.45),(7.8,7.8,2.9))]
    box,rod = m.box,m.rod
    m.part = 'Base'
    box((0,0,.11),(7.86,7.86,.22),'earth',.097)
    for n in range(13):
        box((0,(n-6)*.59,.247),(7.65,.577,.108),'wood' if n%3 else 'bark')
    for s in (-1,1):
        box((s*2.71,-3.87,.18),(1.76,.112,.181),'lamp')
        for j in range(3):
            m.ball((s*3.47,1.2+j*1.05,.43),(.393,.545,.4),'moss',detail=1)
    m.part = 'Frame'
    for x,y,h in [(-3.17,.01,4.12),(3.17,.01,4.12),(-3.17,3.39,4.31),(3.17,3.39,4.31),
                  (-3.17,1.61,6.18),(3.17,1.61,6.18),(-.88,-2.42,5.18)]:
        rod((x,y,.3),(x,y,h),.244,'bark',.146,9)
        rod((x,y,.3),(x,y,.82),.431,'earth',.256,8)
        m.part = 'Lashings'
        for z in (.81,h-.54):
            for j in range(3):
                rod((x,y,z+.082*j),(x,y,z+.082*j+.071),.252 if z<1 else .218,'horn',n=8)
        m.part = 'Frame'
    for s in (-1,1):
        rod((-.88,-2.42,3.14),(-.88+s*1.17,-2.5,4.27),.125,'wood',.093)
        rod((3.17*s,.03,4.01),(3.17*s,1.61,5.81),.139,'wood')
        rod((3.17*s,1.61,5.81),(3.17*s,3.4,4.14),.139,'wood')
        for n in range(4):
            box((s*3.15,1.72,.47+n*.342),(.134,3.52,.333),'bark' if n%2 else 'wood')
    rod((-3.22,.03,3.44),(3.22,.03,3.44),.182,'bark')
    rod((-.88,-2.39,4.17),(-.88,.08,3.43),.148,'bark')
    box((0,3.39,1.85),(6.3,.21,3.11),'leaf')
    for i in range(3):
        x,y = -2.25+.9*i,.87
        rod((x,y,.31),(x,y,1.48),.37,'earth',.447,9)
        for z in (.52,1.31):
            rod((x,y,z),(x,y,z+.11),.46,'gold',n=9)
        for j in range(4):
            t = (x+.23*cos(j*1.64),y+.23*sin(j*1.64),1.76+.38*(j%2))
            rod((x,y,1.29),t,.18,'mint',.057,5)
    m.part = 'Door'
    for j in range(8):
        box((.85,.2,.465+.331*j),(2.24,.135,.335),'leaf' if j%3 else 'moss')
    rod((-.4,.2,.46),(2.1,.2,.46),.125,'horn')
    for i in range(7):
        a = i*tau/7
        m.ball((.85+.413*cos(a),.086,1.62+.413*sin(a)),(.253,.057,.125),'bud',rot=(0,-a-.412,0),detail=1)
    rod((.85,.06,1.62),(.85,-.04,1.62),.193,'amber',n=9)
    awning(m)
    balance(m)
    assert set(m.parts)==set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'CrystalShed'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', shed)
    model = shed()
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'CrystalShed','EMR_B02_',model.sockets if name=='Base' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'CrystalShed.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
