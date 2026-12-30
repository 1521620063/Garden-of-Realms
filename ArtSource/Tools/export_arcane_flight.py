"""Arcane flight rigs, in metres. +X is forward, UE reflects Blender's Y."""
import json
from math import cos, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, PALETTE, prism

EXTRA = {'aerie_ink': '373259', 'aerie_wine': '93364A', 'aerie_gem': '915ADB'}
PALETTE.update(EXTRA)
INK, WINE = 'aerie_ink', 'aerie_wine'


def vane(m, start, end, width, mat):
    """A shallow folded feather with a tapered leading edge."""
    x, y, z = start
    dx, dy, dz = (b-a for a,b in zip(start,end))
    k = width/(dx*dx+dy*dy)**.5
    points = [(x+t*dx-u*dy*k, y+t*dy+u*dx*k, z+t*dz+h)
              for t,u,h in ((0,0,0),(.46,-1,0),(1,0,0),(.46,1,0),(.45,0,.068),(.45,0,-.05))]
    m.add(points, [(i,(i+1)%4,4) for i in range(4)] + [((i+1)%4,i,5) for i in range(4)], mat)


def membrane(m, points):
    a,b,c = points
    if (b[0]-a[0])*(c[1]-a[1]) < (b[1]-a[1])*(c[0]-a[0]):
        points = [a,c,b]
    m.add([(x,y,z+h) for h in (-.027,.027) for x,y,z in points], prism(3,2), WINE)


def wing(m, s, side, dragon):
    shoulder = (.32,s*.35,1.02)
    wrist = (.69,1.52*s,1.33)
    m.part = 'Wing'+side
    m.pivots[m.part] = shoulder
    m.anchors[m.part] = {'Wrist': wrist}
    m.rod(shoulder,wrist,.19,INK,.128,8)
    m.ball(wrist,(.18,.17,.16),'gold',detail=1)
    m.rod((.44,.72*s,1.12),(.49,.88*s,1.16),.191,'gold',.178,8)
    if dragon:
        root = (-.93,.25*s,.87)
        heel = (-1.14,1.52*s,1.)
        membrane(m,[shoulder,root,wrist])
        membrane(m,[root,heel,wrist])
        m.rod(wrist,heel,.078,INK,.028,6)
        m.part = 'Tip'+side
        m.pivots[m.part] = wrist
        m.rod(wrist,(1.12,1.72*s,1.54),.12,'horn',.016,7)
        for x,y,z in [(-1.46,2.36,.92),(-1.11,3.19,.93),(-.36,3.53,1.15)]:
            tip = (x,y*s,z)
            fold = ((heel[0]+x)*.38,(abs(heel[1])+y)*s*.48,(heel[2]+z)*.5+.08)
            membrane(m,[wrist,heel,fold])
            membrane(m,[wrist,fold,tip])
            m.rod(wrist,tip,.08,INK,.024,7)
            heel = tip
    else:
        for i in range(6):
            y = .29+.22*i
            vane(m,(.49,y*s,1.06+y*.16),(-1.21,y*s,.92+y*.15),.32,'slate')
            vane(m,(.52,y*s,1.14+y*.16),(-.56,y*s,1.02+y*.15),.29,'white')
        m.part = 'Tip'+side
        m.pivots[m.part] = wrist
        m.rod(wrist,(.33,s*2.41,1.24),.145,INK,.065,8)
        for i in range(8):
            a = .19+i*.19
            tip = (.5-2.07*cos(a),s*(1.42+1.87*sin(a)),1.06+.12*sin(a))
            vane(m,(.56,1.41*s,1.31),tip,.30,INK if i%2 else 'slate')
            vane(m,(.61,1.43*s,1.39),(.55-1.27*cos(a),s*(1.46+1.21*sin(a)),1.23),.23,'white')


def creature(dragon):
    m = Model('ARC_U11_Mesh' if dragon else 'ARC_U10_Mesh')
    m.pivots = {'Body': (0,0,0), 'Tail': (-.83,0,.83)}
    m.anchors = {}
    m.colliders = [((0,0,.81),(2.13,.88,.86))]
    skin = INK if dragon else 'hide'
    ball, rod = m.ball, m.rod
    ball((-.19,0,.82),(1.09,.49,.48),skin)
    ball((.39,0,.91),(.69,.57,.56),WINE if dragon else 'white')
    rod((-.31,0,.87),(-.12,0,.88),.51,'gold',.53,12)
    ball((-.15,0,1.33),(.43,.39,.12),'gold')
    ball((-.15,0,1.39),(.36,.31,.11),'lamp')
    ball((-.15,0,1.48),(.16,.17,.18),'aerie_gem',detail=1)
    for s,side in ((1,'L'),(-1,'R')):
        m.part = 'Body'
        ball((-.6,.36*s,.61),(.42,.23,.35),skin)
        rod((-.48,.4*s,.52),(-.93,.44*s,.18),.17,skin,.112,8)
        ball((-1.,.44*s,.13),(.22,.126,.13),'horn')
        for d in (-1,1):
            rod((-1.08,.44*s+.05*d,.11),(-1.32,.44*s+.062*d,.06),.057,'earth',.012,5)
        wing(m,s,side,dragon)
    m.part = 'Tail'
    if dragon:
        a = m.pivots['Tail']
        r = .32
        for x,y,z,w in [(-1.55,.16,.85,.21),(-2.39,.19,.71,.13),(-3.18,-.22,.89,.052)]:
            rod(a,(x,y,z),r,skin,w,9)
            a,r = (x,y,z),w
        vane(m,(-2.81,-.02,.79),(-3.61,-.39,1.05),.19,WINE)
        m.part = 'Neck'
        m.pivots['Neck'] = (.57,0,1.02)
        rod((.57,0,1.02),(1.34,0,1.68),.38,INK,.26)
        rod((1.34,0,1.68),(1.97,0,1.54),.26,INK,.21)
        ball((1.47,0,1.44),(.46,.21,.245),'orange')
        for i in range(4):
            x = .55+i*.24
            z = 1.36+.14*i
            rod((x,0,z),(x-.21,0,z+.37),.127,'horn',.012,6)
        m.part = 'Head'
        m.pivots['Head'] = (1.9,0,1.56)
        ball((2.04,0,1.51),(.44,.31,.34),INK)
        rod((2.1,0,1.49),(2.58,0,1.19),.25,WINE,.135,8)
        rod((2.06,0,1.35),(2.5,0,1.02),.16,'orange',.072,7)
        for s in (-1,1):
            rod((1.99,s*.19,1.69),(1.46,s*.45,2.09),.124,'horn',.018,7)
            ball((2.24,s*.245,1.6),(.12,.065,.069),'amber',detail=1)
        m.sockets['Mouth'] = (2.61,0,1.08)
    else:
        for i in range(-4,5):
            a = i*.174
            vane(m,(-.83,0,.82),(-.83-1.71*cos(a),1.75*sin(a),1.05),.27,INK if i%2 else 'slate')
            ball((-.83-1.32*cos(a),1.34*sin(a),1.062),(.12,.089,.036),'gold',detail=1)
        m.part = 'Body'
        ball((.97,0,1.29),(.49,.393,.465),'white')
        for s in (-1,1):
            rod((.89,.19*s,1.49),(.48,.26*s,1.91),.14,'white',.016,7)
            ball((1.245,.26*s,1.4),(.094,.062,.085),INK)
            ball((1.302,.28*s,1.41),(.042,.04,.042),'amber',detail=1)
        rod((1.24,0,1.29),(1.68,0,1.2),.235,'gold',.125,8)
        rod((1.68,0,1.2),(1.62,0,.93),.126,'gold',.02,8)
        m.part = 'Talons'
        m.pivots['Talons'] = (.55,0,.7)
        for s in (-1,1):
            rod((.55,s*.31,.7),(.35,s*.36,.34),.17,'white',.117,8)
            rod((.35,s*.36,.34),(.84,s*.36,.21),.115,'gold',.09,7)
            for i in range(-1,2):
                rod((.76,s*.36,.23),(1.,s*.36+i*.116,.14),.06,'gold',.043,6)
                rod((1.,s*.36+i*.116,.14),(.98,s*.36+i*.116,.01),.045,INK,.008,5)
        m.sockets['Claw'] = (1.,0,.14)
    m.anchors[m.part] = m.sockets
    return m


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, dragon in [('Griffin',False),('Wyvern',True)]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane',lambda: creature(dragon))
        m = creature(dragon)
        assert set(m.parts) == set(m.pivots)
        for name,pivot in m.pivots.items():
            export_realm.reset()
            export_piece(m,name,[name],pivot,folder,m.key.removesuffix('Mesh'),m.anchors.get(name))
        entry.update(Pivots=m.pivots,Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
