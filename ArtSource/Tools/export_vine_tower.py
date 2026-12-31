"""Emerald low crossbow tower with a split bowstring and an exposed winding drum."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0,0,0), Platform=(0,0,.17), Vines=(0,0,.17), Stock=(0,0,1.20),
              Limbs=(.87,0,1.54), String=(.24,0,1.59), Spool=(-1.04,0,1.39), Bolt=(-.78,0,1.59))
SOCKETS = dict(Muzzle=(1.85,0,1.59))


def tower():
    m = Model('EMR_B05_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,.52),(3.18,3.18,1.04))]
    rod, box = m.rod, m.box
    m.part = 'Base'
    rod((0,0,0),(0,0,.19),1.89,'slate',1.77,12)
    for i in range(12):
        a = tau*(i+.5)/12
        box((1.71*cos(a),1.71*sin(a),.19),(.22,.76,.18),'moss',rot=(0,0,a))
    for side in (-1,1):
        for x in (-1,1):
            m.part = 'Platform'
            u,v = x*.96,side*.96
            rod((u,v,.17),(u,v,1.1),.238,'bark',.181,9)
            rod((u,v,1.1),(u,v,1.16),.194,'wood',n=9)
            rod((u,v,.212),(x*1.35,side*1.18,.216),.168,'bark',.081,7)
            rod((u,v,.27),(-u,v,.831),.104,'wood',n=7)
            rod((u,v,.27),(u,-v,.831),.104,'wood',n=7)
            m.part = 'Vines'
            for j in range(4):
                z = .42+.089*j
                rod((u,v,z),(u,v,z+.073),.248,'bud' if j%2 else 'leaf',n=9)
            for j in range(3):
                a = tau*j/3
                m.ball((u+x*.21,v+side*.165+.124*cos(a),.56+.141*sin(a)),(.117,.065,.205),
                       'leaf' if j else 'bud',rot=(a,side*.43,0),detail=1)
    m.part = 'Platform'
    for i in range(9):
        x = .315*(i-4)
        box((x,0,.91),(.306,2.93-.24*max(0,abs(i)-2),.165),'wood' if i%3 else 'bark',.028)
    for side in (-1,1):
        box((0,side*1.411,1.016),(1.77,.103,.161),'leaf')
        for j in range(7):
            box((.224*(j-3),side*1.415,1.088),(.153,.132,.087),'lamp',.016)
    for z,r,mat in ((.988,1.08,'bark'),(1.067,.976,'gold'),(1.147,.875,'earth')):
        rod((0,0,z),(0,0,z+.083),r,mat,n=16)
    m.part = 'Stock'
    box((-.13,0,1.312),(2.78,.547,.224),'bark',.056)
    box((.12,0,1.429),(2.71,.268,.086),'earth')
    for side in (-1,1):
        y = side*.204
        box((.17,y,1.464),(2.44,.117,.143),'wood')
        for j in range(4):
            box((.92+.12*j,y,1.477),(.078,.141,.153),'gold')
        rod((-1.09,side*.361,1.25),(-.17,side*.76,1.25),.129,'bark',.078,7)
        for j in range(4):
            m.ball((-.95+.205*j,side*(.38+.097*j),1.344),(.278,.116,.076),
                   'leaf' if j%2 else 'bud',rot=(0,.27,-side*.51),detail=1)
    m.part = 'Spool'
    for a,b,r,c in ((-.762,.762,.079,'steel'),(-.51,.51,.169,'wood')):
        rod((-1.04,a,1.39),(-1.04,b,1.39),r,c,n=10)
    for side in (-1,1):
        for j in range(5):
            y = side*(.137+.075*j)
            rod((-1.04,y,1.39),(-1.04,y+.062*side,1.39),.188,'horn',n=10)
        rod((-1.04,side*.49,1.39),(-1.04,side*.592,1.39),.239,'gold',n=10)
        rod((-1.04,side*.694,1.39),(-1.04+.244*side,side*.694,1.39),.059,'gold',n=7)
        rod((-1.04+.244*side,side*.68,1.39),(-1.04+.244*side,side*.841,1.39),.066,'bark',n=7)
    for side in (-1,1):
        m.part = 'Limbs'
        points = [(.87,.13,.151),(.841,.65,.168),(.706,1.18,.14),(.434,1.588,.102),(.24,1.861,.071)]
        for j,((x,y,w),(u,v,q)) in enumerate(zip(points,points[1:])):
            rod((x,y*side,1.504),(u,v*side,1.504),w,'wood',q,9)
            rod((x+.03,y*side,1.504+w*.82),(u+.03,v*side,1.504+q*.82),.061,'leaf',.042,7)
            for k in range(2):
                a,b = .07+.126*k,.147+.126*k
                rod((x+(u-x)*a,(y+(v-y)*a)*side,1.504),
                    (x+(u-x)*b,(y+(v-y)*b)*side,1.504),w+.024,'gold' if not k else 'horn',n=9)
        rod((.24,1.861*side,1.45),(.24,1.861*side,1.656),.095,'gold',n=8)
        m.part = 'String'
        rod((.24,1.861*side,1.59),(-.78,0,1.59),.028,'horn',n=6)
        m.part = 'Bolt'
        m.ball((-.531,side*.088,1.614),(.206,.081,.052),'bud',rot=(0,0,-side*.38),detail=1)
    rod((-.78,0,1.59),(1.42,0,1.59),.064,'horn',n=8)
    rod((1.304,0,1.59),(1.455,0,1.59),.093,'gold',n=8)
    m.add([(1.85,0,1.59),(1.311,-.211,1.59),(1.424,0,1.685),(1.311,.211,1.59),(1.424,0,1.495)],
          [(0,2,1),(0,3,2),(0,4,3),(0,1,4),(1,2,3,4)],'steel')
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'VineTower'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', tower)
    model = tower()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model, name, [name], pivot, 'VineTower', 'EMR_B05_', SOCKETS if name == 'Stock' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'VineTower.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
