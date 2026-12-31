"""Emerald beast pen with a leaf canopy, suspended bells and two sliding stock gates."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0,0,0), FenceL=(-4.42,0,.28), FenceR=(4.42,0,.28),
              Posts=(2.8,.98,.28), Roof=(2.8,.98,4.3), Bar=(1.37,.96,3.87),
              Bells=(1.37,.96,3.87), Saddle=(-1.01,1.49,.28), Brace=(-1.01,1.49,2.21),
              Inner=(0,-1.2,.28), Outer=(0,-3.5,.28))
SOCKETS = dict(Exit=(0,-6.5,0))


def pen():
    m = Model('EMR_B07_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,.77),(9.12,7.36,1.54))]
    box, rod = m.box, m.rod
    m.part = 'Base'
    box((0,0,.119),(9.86,7.86,.238),'slate',.11)
    box((0,0,.245),(9.59,7.64,.088),'earth',.04)
    for i in range(12):
        box((0,-3.63+i*.626,.285),(2.94,.606,.093),'wood' if i%2 else 'bark',.025)
    for s in (-1,1):
        box((s*1.52,-1.96,.304),(.1,3.78,.089),'lamp',.02)
        box((s*3.02,-3.826,.196),(2.64,.157,.18),'lamp',.026)
        m.part = 'FenceL' if s < 0 else 'FenceR'
        posts = [(s*4.42,3.49-i*1.398) for i in range(6)]
        for y in (-3.5,-1.2,3.49):
            posts.extend([(s*1.62,y),(s*3.01,y)])
        for i,(x,y) in enumerate(posts):
            top = 2.09 if i >= 6 and i%2 == 0 else 1.73
            rod((x,y,.28),(x,y,top),.191,'bark',.156,8)
            rod((x,y,top),(x,y,top+.34),.157,'horn',.014,8)
            for h in (.56,top-.19):
                rod((x,y,h),(x,y,h+.116),.208,'gold' if h > 1 else 'hide',n=8)
        for h in (.74,1.32):
            rod((s*4.42,-3.52,h),(s*4.42,3.52,h),.133,'wood',n=8)
            for y in (-3.5,-1.2,3.49):
                rod((s*4.42,y,h),(s*1.61 if y < 0 else 0,y,h),.121,'wood',n=8)
        for i in range(5):
            x = s*(1.9+.54*i)
            box((x,-3.581,1.08),(.46,.142,.7),'moss' if i%2 else 'leaf',.04)
            m.ball((x,-3.678,1.08),(.101,.07,.103),'gold',detail=1)
        m.part = 'Base'
    for name,y in [('Inner',-1.2),('Outer',-3.5)]:
        m.part = name
        for i in range(-3,4):
            x = i*.428
            h = 1.61+.074*abs(i)
            box((x,y,h/2+.21),(.31,.168,h-.36),'wood',.054)
            rod((x,y,h-.015),(x,y,h+.29),.156,'horn',.022,6)
        for h in (.72,1.38):
            box((0,y-.118,h),(3.02,.14,.182),'moss',.03)
        for s in (-1,1):
            rod((0,y-.201,.74),(s*1.36,y-.201,1.38),.071,'gold',n=7)
        m.ball((0,y-.24,1.04),(.231,.071,.29),'lamp',detail=1)
    for s in (-1,1):
        m.part = 'Posts'
        y = .98+2.04*s
        for x in (1.37,4.11):
            rod((x,y,.28),(x,y,4.44),.224,'bark',.142,9)
            rod((x,y,2.84),(2.76,y,4.93),.134,'wood',n=8)
            for h in (.46,3.63,4.01):
                rod((x,y,h),(x,y,h+.17),.232,'gold',n=9)
        rod((1.16,y,4.23),(4.38,y,4.23),.14,'wood',n=8)
        m.part = 'Roof'
        for i in range(10):
            y = -1.417+.535*i
            box((2.8+.94*s,y,4.845),(2.32,.584,.19),('moss','leaf','bud','leaf')[i%4],.072,
                (0,s*.547,0))
            rod((2.8,y,5.46),(2.8+s*1.946,y,4.264),.049,'gold' if i in (0,9) else 'leaf',n=6)
            m.ball((2.8+1.94*s,y,4.193),(.236,.251,.109),'bud',rot=(0,s*.63,0),detail=1)
        rod((2.8,.98+2.42*s,5.46),(2.8,.98+2.82*s,5.98),.203,'horn',.016,8)
    rod((2.8,-1.61,5.46),(2.8,3.57,5.46),.161,'gold',n=9)
    m.part = 'Bar'
    rod((1.37,-1.31,3.87),(1.37,3.23,3.87),.137,'wood',n=9)
    m.part = 'Bells'
    for i in range(5):
        y = -.67+.81*i
        z = 3.16-.29*(i%2)
        rod((1.37,y,3.89),(1.37,y,z),.044,'hide',n=6)
        rod((1.37,y,z),(1.37,y,z-.363),.106,'gold',.222,9)
        m.ball((1.37,y,z-.403),(.08,.08,.12),'horn',detail=1)
    m.part = 'Saddle'
    for s in (-1,1):
        for d in (-1,1):
            rod((-1.01+s*.978,1.49+d*.91,.28),(-1.01-s*.348,1.49+d*.91,2.11),.124,'wood',n=8)
        box((-1.01+s*.597,1.49,1.839),(1.39,2.19,.239),'hide',.101,(0,s*.594,0))
        for d in (-1,1):
            rod((-1.01,1.49+d*1.041,2.35),(-1.01+s*1.21,1.49+d*1.041,1.59),.124,'gold',n=8)
    box((-1.01,1.49,2.208),(.94,1.94,.188),'moss',.083)
    m.part = 'Brace'
    for d in (-1,1):
        y = 1.49+d*.52
        for s in (-1,1):
            rod((-1.01,y,2.527),(-1.01+s*1.21,y,1.76),.116,'horn',n=8)
        m.ball((-1.01,y,2.59),(.217,.159,.146),'gold',detail=1)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'BeastPen'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', pen)
    model = pen()
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'BeastPen','EMR_B07_',SOCKETS if name=='Base' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'BeastPen.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
