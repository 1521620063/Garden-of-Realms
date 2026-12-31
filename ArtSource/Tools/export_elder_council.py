"""Emerald Elder Council, arc of carved chairs, a split reading table and bark chart."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0,0,0), SeatsL=(1.38,1.87,.51), SeatsR=(1.38,-1.87,.51),
              TableL=(0,0,.32), TableR=(0,0,.32), Posts=(0,0,.32),
              Banners=(0,0,3.21), Map=(0,0,1.48), RollL=(0,1.78,1.59), RollR=(0,-1.78,1.59))
SOCKETS = dict(Lab=(0,0,1.48))


def radial(a, r, z):
    return (r*cos(a),r*sin(a),z)


def plank(m, a, b, r, s, z, h, mat):
    verts = [radial(t,d,k) for k in (z,z+h) for t,d in ((a,r),(a,s),(b,s),(b,r))]
    m.add(verts,[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mat)


def chair(m, a, high):
    rod, box = m.rod, m.box
    for j in (-1,1):
        u = a + j*.128
        rod(radial(u,2.78,.47),radial(u,2.78,.99),.075,'wood',.101,7)
        rod(radial(u,3.23,.48),radial(u,3.42,high),.088,'bark',.061,7)
        rod(radial(u,2.64,1.22),radial(u,3.32,1.32),.061,'gold',n=7)
    box(radial(a,2.99,.952),(.791,.897,.181),'wood',.063,(0,0,a))
    box(radial(a,2.977,1.073),(.644,.766,.124),'moss',.054,(0,0,a))
    box(radial(a,3.35,(high+1.02)/2),(.134,.794,high-1.02),'bark',.044,(0,.155,a),.79)
    for sign in (-1,1):
        m.ball(radial(a+.051*sign,3.27,high-.239),(.079,.128,.269),'leaf' if sign==1 else 'bud',
               rot=(sign*.49,.157,a),detail=1)
    m.ball(radial(a,3.38,high),(.125,.147,.147),'gold',detail=1)


def council():
    m = Model('EMR_B06_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,.69),(6.28,6.95,1.38))]
    m.part = 'Base'
    box,rod = m.box,m.rod
    rod((0,0,0),(0,0,.158),3.92,'slate',3.84,24)
    rod((0,0,.158),(0,0,.304),3.78,'wood',3.72,24)
    for i in range(32):
        a = tau*i/32
        b = a+tau/32
        plank(m,a+.006,b-.006,2.36,3.74,.29,.209 if i<=9 or i>=22 else .051,'bark' if i%2 else 'wood')
        plank(m,a+.012,b-.012,3.63,3.83,.18,.126,'leaf' if i%2 else 'moss')
    for i in range(7):
        a = tau*i/7
        m.ball((-2.97+.389*cos(a),.389*sin(a),.353),(.253,.117,.031),
               'bud' if i%2 else 'leaf',rot=(0,0,a+.41),detail=1)
    rod((-2.97,0,.339),(-2.97,0,.37),.124,'gold',n=9)
    for sign,suffix in ((1,'L'),(-1,'R')):
        m.part = 'Seats'+suffix
        for i in range(5):
            chair(m,sign*(.185+i*.346),2.31-i*.143)
        m.part = 'Table'+suffix
        for x in (-.512,.512):
            for j in (.419,1.732):
                rod((x,sign*j,.32),(x*.84,sign*j,1.292),.163,'bark',.101,8)
                rod((x,sign*j,.38),(x,sign*j,.49),.18,'gold',n=8)
        for i in range(6):
            y = sign*(.193+.376*i)
            box((.032*i,y,1.338),(1.68,.369,.223),'wood' if i%2 else 'bark',.028)
        for x in (-.798,.798):
            rod((x,0,1.377),(x+.168,sign*2.248,1.377),.081,'gold',n=7)
        rod((.12,sign*1.985,1.455),(.12,sign*1.985,1.607),.128,'bark',.19,9)
        rod((.12,sign*1.985,1.607),(.12,sign*1.985,1.623),.14,'glass',n=9)
        rod((.12,sign*1.985,1.54),(.39,sign*2.09,1.92),.027,'horn',n=6)
        m.part = 'Posts'
        x,y = -1.982,sign*2.731
        rod((x,y,.311),(x,y,3.47),.143,'bark',.074,9)
        for h in (.44,.59,2.88,3.21):
            rod((x,y,h),(x,y,h+.081),.169,'gold',n=9)
        rod((x-.86,y,3.213),(x+.86,y,3.213),.073,'wood',n=8)
        rod((x,y,3.452),(x,y,3.939),.163,'gold',.011,7)
        for u in (-1,1):
            rod((x,y,.975),(x+.41*u,y,.33),.09,'wood',.151,7)
            m.ball((x+.284*u,y,3.451),(.321,.093,.145),'bud',rot=(0,-u*.43,0),detail=1)
        m.part = 'Banners'
        for j in range(5):
            u = (j-2)*.274
            h = 1.374-.142*abs(j-2)
            w = y-sign*(.112+.061*cos(j*2.4))
            box((x+u,w,3.19-h*.5),(.281,.092,h),'leaf' if j in (0,4) else 'white',.024)
            box((x+u,w,3.21-h),(.276,.118,.154),'lamp',.024)
            rod((x+u,w,3.16-h),(x+u,w,2.897-h),.084,'gold',.011,6)
        m.part = 'Roll'+suffix
        y = sign*1.78
        rod((-.799,y,1.59),(.799,y,1.59),.104,'bark',n=10)
        rod((-.622,y,1.59),(.622,y,1.59),.133,'horn',n=12)
        for j in (-1,1):
            rod((.663*j,y,1.59),(.756*j,y,1.59),.165,'gold',n=9)
    m.part = 'Map'
    box((0,0,1.481),(1.218,3.56,.048),'white',.01)
    for side in (-1,1):
        box((side*.561,0,1.517),(.043,3.47,.019),'gold',.004)
    path = [(.25*sin(i*1.57),-1.53+i*.38,1.517) for i in range(9)]
    for i,(a,b) in enumerate(zip(path,path[1:])):
        rod(a,b,.029,'moss',n=6)
        if i%2:
            rod(a,(a[0],a[1],1.553),.098,'mint',n=7)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'ElderCouncil'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', council)
    model = council()
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'ElderCouncil','EMR_B06_',SOCKETS if name=='Base' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'ElderCouncil.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
