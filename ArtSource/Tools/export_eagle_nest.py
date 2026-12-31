"""Emerald aerie. Forked trunk, woven bowl, paired wing fans and hinged perches."""
import json
from math import cos, sin, tau, pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0,0,0), Trunk=(0,.52,.25), ForkL=(0,.52,2.3), ForkR=(0,.52,2.3),
              Bowl=(0,.52,5.45), PlumeL=(-2.83,.52,6.14), PlumeR=(2.83,.52,6.14),
              PerchL=(-1.72,-2.04,6.3), PerchR=(1.72,-2.04,6.3))
SOCKETS = dict(AirExit=(0,-7.5,12))


def radial(a, r, z):
    return r*cos(a),.52+r*sin(a),z


def feather(m, x, y, a, length, color):
    def point(u, w):
        return x + u*cos(a)-w*sin(a), y + u*sin(a)+w*cos(a), 6.14+u*length
    base = point(0,0)
    tip = point(1.386,0)
    for s in (-1,1):
        outline = [base,point(.44,.229*s),point(.84,.213*s),point(.97,.104*s),
                   point(.953,.179*s),tip]
        m.add(outline+[point(.68,0)],[(6,j,j+1) for j in range(5)],color)
        m.add(outline+[point(.68,0)],[(6,j+1,j) for j in range(5)],color)
    m.rod(base,tip,.056,'gold',.016,6)


def nest():
    m = Model('EMR_B08_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,.52,1.14),(3.44,3.44,2.28))]
    rod, ball = m.rod, m.ball
    m.part = 'Base'
    rod((0,0,0),(0,0,.23),4.57,'slate',4.43,20)
    rod((0,0,.23),(0,0,.32),4.36,'moss',4.27,20)
    for i in range(12):
        a = tau*i/12
        rod(radial(a,.92,1.04),radial(a+.18,3.91,.32),.54,'bark',.146,8)
        ball(radial(a-.13,3.34,.44),(.71,.471,.393),'leaf' if i%2 else 'bud',(0,.16,a),detail=1)
        m.arc((0,0,.264),4.41,.102,'lamp' if i%3==0 else 'gold',a+.029,.466,3)
    m.part = 'Trunk'
    rod((0,.52,.25),(.18,.56,1.71),1.33,'bark',.763,10)
    rod((.18,.56,1.71),(0,.52,2.68),.763,'bark',.852,10)
    for i in range(10):
        a = tau*i/10
        rod(radial(a,1.18,.31),radial(a+.39,.72,2.47),.177,'wood',.119,7)
    for z in (1.87,2.14):
        m.arc((.09,.54,z),.922,.09,'gold',segments=14)
    for s,side in ((-1,'L'),(1,'R')):
        m.part = 'Fork'+side
        knee = (1.66*s,.52,3.36)
        rod((0,.52,2.3),knee,.711,'bark',.485,9)
        for d in (-1,1):
            top = (s*2.26,.52+d*1.48,5.61)
            rod(knee,top,.448,'wood',.244,8)
            rod((s*1.93,.52+.69*d,4.31),(s*3.22,.52+1.24*d,4.82),.202,'bark',.067,7)
            for i in range(3):
                ball((s*(3.18+.25*i),.52+(1.15+.39*i)*d,4.78+.12*i),(.756,.391,.229),
                     ('moss','leaf','bud')[i],(0,-s*.42,s*d*(.22+i*.38)),detail=1)
        m.part = 'Plume'+side
        for j in range(-2,3):
            feather(m,s*2.83,.52+j*.291,(0 if s>0 else pi)+s*j*.396,1.47-.261*abs(j),
                    'white' if not j else 'horn' if abs(j)==1 else 'mint')
        m.part = 'Perch'+side
        rod((s*1.72,-2.04,6.3),(s*.036,-2.04,6.3),.163,'wood',.123,9)
        for x in (.17,.44,1.49):
            rod((s*x,-2.04,6.3),(s*(x+.109),-2.04,6.3),.186,'gold',n=9)
        ball((s*.211,-2.04,6.511),(.109,.184,.199),'mint',detail=1)
    m.part = 'Bowl'
    rod((0,.52,5.24),(0,.52,5.52),2.52,'bark',2.84,24)
    rod((0,.52,5.52),(0,.52,5.606),2.47,'horn',2.41,24)
    for i in range(24):
        a = tau*i/24
        z = 6.29 + .102*sin(a*5)
        if sin(a) < -.84:
            z = 5.82
        rod(radial(a,2.397,5.31),radial(a+.15,3.19,z),.128,'bark',.096,7)
        for k in range(3):
            h = 5.43+k*.281
            if k and z < 6:
                continue
            r = 2.59+.218*k
            rod(radial(a-.031,r,h),radial(a+.326,r+.069,h+.098*(-1)**i),.169,
                ('wood','hide','gold')[k],.133,7)
        ball(radial(a,2.03,5.616),(.464,.134,.087),'wood' if i%2 else 'gold',(0,0,a+1.06),detail=1)
    for s in (-1,1):
        rod((s*1.72,-2.04,5.51),(s*1.72,-2.04,6.53),.19,'bark',.138,9)
        ball((s*1.72,-2.04,6.59),(.205,.205,.188),'gold',detail=1)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'EagleNest'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', nest)
    model = nest()
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'EagleNest','EMR_B08_',SOCKETS if name=='Base' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'EagleNest.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
