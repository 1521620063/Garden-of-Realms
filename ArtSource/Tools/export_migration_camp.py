"""Emerald migration camp. Three pitched shelters, a lookout and a crown pennant."""
import json
from math import cos, sin, tau, pi
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

SOCKETS = dict(Sensor=(0,0,4.1), Roof=(0,0,.91), Mast=(0,0,.26), Flag=(0,0,5.96),
               RibbonL=(-1.5,-1.88,2.35), RibbonR=(1.5,-1.88,2.35), Fire=(0,-1.46,.48))
PIVOTS = dict(Base=(0,0,0), Tent=(0,0,0), Watch=SOCKETS['Sensor'],
              **{k:v for k,v in SOCKETS.items() if k != 'Sensor'})


def fabric(m, vertices, color):
    # The common game material is one-sided. Keep the two skins independent.
    face = tuple(range(len(vertices)))
    m.add(vertices,[face],color)
    m.add(vertices,[face[::-1]],color)


def shelter(m, x, y, angle, height, canvas):
    """Stitched gores flare out at the eaves. Leave the front opening clear."""
    def point(i, r, z):
        a = angle+(i-.5)*tau/7
        return x+r*cos(a),y+r*sin(a),z

    m.part = 'Tent'
    m.rod((x,y,.22),(x,y,.35),1.04,'earth',1.,14)
    for i in range(7):
        a,b = point(i,1.065,.28),point(i,.927,.96)
        m.rod(a,b,.06,'wood',.048,7)
        if i:
            fabric(m,[a,point(i+1,1.065,.28),point(i+1,.927,.96),b],'hide')
            m.rod(b,point(i+1,.927,.96),.054,'horn',n=6)
    m.part = 'Roof'
    for i in range(7):
        levels = [(1.156,.91), (1.079,1.016), (1.014,1.102), (.707,1.52),
                  (.317,height-.66),(.184,height-.26),(.078,height-.123)]
        if not i:
            levels = levels[4:]
        for j,((r,z),(r2,z2)) in enumerate(zip(levels,levels[1:])):
            color = ('moss','gold',canvas,canvas,'leaf','gold')[j if i else j+4]
            verts = [point(i,r,z),point(i+1,r,z),point(i+1,r2,z2),point(i,r2,z2)]
            fabric(m,verts,color)
            m.rod(verts[0],verts[3],.023,'horn',n=5)
        if i in (0,1):
            m.rod(point(i,1.065,.91),point(i,.317,height-.66),.055,'bark',.032,7)
        if i:
            # Broad swallow-tail tabs break the lower edge of the canopy.
            a,b,c = point(i+.07,1.13,.97),point(i+.93,1.13,.97),point(i+.5,1.095,.625)
            fabric(m,[a,b,c],'leaf' if i%2 else 'bud')
    for s in (-1,1):
        m.rod((x-.24*s,y,height-.7),(x+.19*s,y,height+.17),.056,'wood',.031,6)
    m.ball((x,y,height-.14),(.166,.166,.115),'gold',detail=1)


def banner(m, start, side, length, width, color):
    """Two-sided cloth with a raised gold hem and a forked fly."""
    x,y,z = start

    def pos(u, v):
        return x+side*u*length, y+.124*sin(u*tau),z+width*(v-.17*u+.07*sin(u*tau+.6))

    for j in range(8):
        u,v = j/8,(j+1)/8
        for lo,hi,mat in ((-.5,-.421,'gold'),(-.421,0,color),(0,.421,color),(.421,.5,'gold')):
            verts = [pos(u,lo),pos(v,lo),pos(v,hi),pos(u,hi)]
            if j > 4 and (hi==0 or lo==0):
                k = 2 if hi==0 else 1
                verts[k] = pos(.625+(v-.625)*.328,0)
                verts[3 if hi==0 else 0] = pos(.625+(u-.625)*.328,0)
            fabric(m,verts,mat)
    for h in (-.42,.42):
        m.ball(pos(0,h),(.093,.093,.093),'gold',detail=1)


def camp():
    m = Model('EMR_B10_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,1.14),(4.06,3.88,2.28))]
    rod, ball = m.rod, m.ball
    m.part = 'Base'
    rod((0,0,0),(0,0,.2),2.936,'slate',2.88,24)
    rod((0,0,.196),(0,0,.287),2.822,'moss',2.77,24)
    for i in range(12):
        a = tau*i/12
        m.arc((0,0,.211),2.865,.065,'lamp' if i%3==0 else 'gold',a+.031,.46,2)
        if i not in (8,9):
            for j in range(2):
                b = a+.107+j*.235
                ball((2.536*cos(b),2.536*sin(b),.386),(.426,.164,.146),
                     'bud' if j else 'leaf',(.12,-.29,b+.91),detail=1)
    for i in range(10):
        a = tau*i/10
        ball((.565*cos(a),-1.46+.565*sin(a),.377),(.201,.256,.137),
             'stone' if i%2 else 'slate',(0,0,a),detail=1)
    for s in (-1,1):
        rod((-.315,-1.46+s*.266,.341),(.315,-1.46-s*.266,.496),.109,'bark',n=8)
    m.part = 'Fire'
    for i in range(5):
        a = tau*i/5
        rod((.214*cos(a),-1.46+.214*sin(a),.48),(.294*cos(a+.43),-1.46+.294*sin(a+.43),.89+.16*sin(2*a)),
            .173,'orange',.009,6)
    rod(SOCKETS['Fire'],(.137,-1.42,1.29),.294,'amber',.012,8)

    shelter(m,-1.552,.014,-1.17,3.06,'white')
    shelter(m,1.552,.014,-1.97,3.06,'white')
    shelter(m,0,1.584,pi/2,3.32,'bud')
    for s,name in ((-1,'RibbonL'),(1,'RibbonR')):
        m.part = 'Tent'
        x,y,z = SOCKETS[name]
        rod((x,y,.272),(x,y,z+.356),.085,'wood',.058,8)
        for h in (.29,1.63,2.56):
            rod((x,y,h),(x,y,h+.096),.103,'gold',n=8)
        rod((x,y,z+.286),(x,y,z+.592),.121,'horn',.01,6)
        rod((x,y,1.68),(x+s*.519,y-.16,.296),.027,'horn',n=5)
        rod((x+s*.519,y-.16,.256),(x+s*.519,y-.16,.543),.051,'bark',n=6)
        m.part = name
        banner(m,SOCKETS[name],s,1.348,.552,'lamp')

    m.part = 'Mast'
    rod(SOCKETS['Mast'],(0,0,4.162),.236,'bark',.156,10)
    for i in range(4):
        a = i*tau/4+pi/4
        rod((.707*cos(a),.707*sin(a),.298),(.042*cos(a),.042*sin(a),2.565),.137,'wood',.092,8)
        rod((0,0,2.518),(.756*cos(a),.756*sin(a),4.035),.113,'wood',.079,8)
    for z in (2.36,2.57,3.925):
        rod((0,0,z),(0,0,z+.119),.279,'gold',n=9)
    rod((0,0,3.94),(0,0,4.102),.709,'bark',.939,14)
    rod((0,0,4.1),(0,0,6.737),.097,'wood',.065,9)
    rod((0,0,6.562),(0,0,6.957),.172,'gold',.01,7)
    for i in range(3):
        a = i*tau/3
        ball((.128*cos(a),.128*sin(a),6.66),(.277,.106,.073),'bud',(0,-1.11,a),detail=1)
    m.part = 'Watch'
    rod((0,0,4.1),(0,0,4.205),.921,'wood',.912,14)
    for i in range(7):
        a = tau*(i+.5)/7
        rod((.839*cos(a),.839*sin(a),4.105),(.981*cos(a),.981*sin(a),4.615),.066,'bark',.048,6)
        rod((.981*cos(a),.981*sin(a),4.585),(.981*cos(a+tau/7),.981*sin(a+tau/7),4.585),.057,'gold',n=7)
        if i != 6:
            ball((.962*cos(a),.962*sin(a),4.371),(.308,.146,.089),'leaf' if i%2 else 'bud',
                 (.13,-.917,a),detail=1)
    rod((.39,0,4.22),(.39,0,4.81),.114,'bark',n=8)
    rod((.13,0,4.73),(1.362,0,4.895),.138,'wood',.298,10)
    for x in (.29,.921,1.319):
        z = 4.73+.134*(x-.13)
        rod((x-.068,0,z-.009),(x+.068,0,z+.009),.156+.132*x,'gold',n=10)
    rod((1.38,0,4.898),(1.435,0,4.905),.239,'mint',.209,10)
    m.part = 'Flag'
    banner(m,SOCKETS['Flag'],1,2.496,1.177,'moss')
    # Seven bright leaves around an off-centre heart, on both sides of the flag.
    for s in (-1,1):
        for i in range(7):
            a = tau*i/7
            ball((.773+.277*cos(a),.105+s*.059,5.943+.276*sin(a)),
                 (.161,.047,.082),'gold' if i%2 else 'bud',(0,-a-.347,0),detail=1)
        ball((.745,.105+s*.059,5.946),(.137,.054,.147),'lamp',detail=1)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'MigrationCamp'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald',camp)
    model = camp()
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'MigrationCamp','EMR_B10_',SOCKETS if name=='Base' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'MigrationCamp.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
