"""Wind tree with a vertical recurved branch bow and a wind-driven leaf vane."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Base=(0,0,0), Trunk=(0,0,.31), Vane=(0,0,7.36), Grip=(0,0,4.4),
              Upper=(0,0,4.4), Lower=(0,0,4.4), Arrow=(-.8,0,4.4), String=(-.8,0,4.4))
SOCKETS = dict(Muzzle=(1.85,0,4.4))


def tree(whole=True):
    m = Model('EMR_B09_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,1.24),(2.49,2.49,2.48))]
    rod, ball = m.rod, m.ball
    m.part = 'Base'
    rod((0,0,0),(0,0,.2),1.956,'slate',1.883,16)
    rod((0,0,.19),(0,0,.34),1.837,'moss',1.78,16)
    for i in range(8):
        a = tau*i/8
        m.arc((0,0,.22),1.85,.087,'lamp' if i%2 else 'gold',a+.036,.702,4)
        rod((.4*cos(a),.4*sin(a),.87),(1.71*cos(a+.24),1.71*sin(a+.24),.301),.27,'bark',.108,8)
        ball((1.36*cos(a-.22),1.36*sin(a-.22),.424),(.464,.246,.19),'leaf' if i%2 else 'bud',
             (0,.22,a-.19),detail=1)
    m.part = 'Trunk'
    rod((0,0,.31),(0,0,2.01),.723,'bark',.416,10)
    for i in range(7):
        a = tau*i/7
        rod((.611*cos(a),.611*sin(a),.37),(.329*cos(a+.48),.329*sin(a+.48),2.01),.129,'wood',.081,7)
    for z in (1.42,1.65):
        m.arc((0,0,z),.522,.078,'gold',segments=12)
    for side in (-1,1):
        knee = (-.23,side*1.06,3.09)
        top = (-.41,side*1.09,5.226)
        rod((0,0,1.81),knee,.398,'bark',.238,9)
        rod(knee,top,.245,'wood',.126,8)
        rod(top,(0,0,6.924),.139,'bark',.097,8)
        rod((-.34,side*1.08,4.11),(0,side*.11,4.4),.146,'bark',.109,8)
        for i in range(4):
            a = i*.53
            ball((-.52+.37*i,side*(1.07+.28*sin(a)),2.63+.22*i),(.64,.272,.169),
                 ('moss','leaf','bud','leaf')[i],(0,-.66,side*(1.18-a)),detail=1)
        for z in (3.26,3.47,4.91):
            rod((-.32,side*1.06,z),(-.32,side*1.06,z+.109),.237,'gold',n=8)
        for i in range(3):
            ball((-.45+.346*i,side*(.69+.29*i),5.66+.34*i),(.664,.232,.171),
                 ('moss','leaf','bud')[i],(0,-.69,side*1.22),detail=1)
    rod((0,0,6.76),(0,0,7.37),.151,'wood',.108,9)
    rod((0,0,6.96),(0,0,7.12),.217,'gold',n=9)
    m.part = 'Vane'
    rod((0,0,7.19),(0,0,7.88),.171,'gold',.019,8)
    ball((0,0,7.36),(.338,.338,.307),'mint')
    for i in range(3):
        a = tau*i/3
        rod((0,0,7.36),(1.39*cos(a),1.39*sin(a),7.36),.073,'gold',.04,7)
        ball((1.124*cos(a+.13),1.124*sin(a+.13),7.38),(.71,.299,.107),
             'white' if i==0 else 'bud',(.67,0,a+.411))
        ball((1.545*cos(a+.247),1.545*sin(a+.247),7.39),(.284,.146,.121),'gold',(.67,0,a+.411),detail=1)
    m.part = 'Grip'
    rod((0,-.34,4.4),(0,.34,4.4),.234,'gold',n=10)
    for s in (-1,1):
        ball((0,s*.341,4.4),(.17,.11,.197),'mint',detail=1)
        m.part = 'Upper' if s>0 else 'Lower'
        path = [(0,0,4.4),(.196,0,4.4+.52*s),(.159,0,4.4+.904*s),
                (-.137,0,4.4+1.28*s),(-.8,0,4.4+s*1.65)]
        for j,(a,b) in enumerate(zip(path,path[1:])):
            rod(a,b,.158-.018*j,'wood',.152-.021*j,8)
            for d in (-1,1):
                rod((a[0],d*.116,a[2]),(b[0],d*.116,b[2]),.047,'gold',n=6)
        rod(path[-1],(-.966,0,4.4+1.893*s),.131,'horn',.014,7)
        ball((-.327,0,4.4+1.54*s),(.469,.154,.113),'leaf',(0,s*.843,0))
        ball(path[-1],(.138,.154,.137),'gold',detail=1)
        m.part = 'Grip'
    m.part = 'Arrow'
    rod((-.8,0,4.4),(1.52,0,4.4),.062,'horn',n=8)
    rod((1.38,0,4.4),(1.85,0,4.4),.189,'mint',.001,6)
    for s in (-1,1):
        ball((-.527,0,4.4+.088*s),(.289,.066,.097),'bud',(0,s*.29,0),detail=1)
    m.part = 'String'
    if whole:
        rod((-.8,0,2.75),(-.8,0,6.05),.025,'white',n=6)
    else:
        rod((-.8,0,4.4),(-.8,0,5.4),.025,'white',n=6)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'WindTree'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', tree)
    model = tree(False)
    keys = dict(Grip=SOCKETS, Upper=dict(Notch=(-.8,0,6.05)), Lower=dict(Notch=(-.8,0,2.75)))
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'WindTree','EMR_B09_',keys.get(name))
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'WindTree.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
