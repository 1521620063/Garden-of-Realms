"""Seven-village council and its four-legged mobile workshop carrier."""
from math import sin, cos, pi, tau
import random

from realm_geometry import Model


def carrier():
    m = Model('EMR_U09_Mesh')
    box,rod,ball = m.box,m.rod,m.ball
    m.sockets = {'Workshop':(-.56,0,4.87),'Winch_L':(-.48,1.98,5.1),'Winch_R':(-.48,-1.98,5.1)}
    m.bones = {
        'Root': ((0,0,0),(0,0,1),None),
        'Body': ((-1.6,0,2.77),(1.4,0,3.04),'Root'),
        'Neck': ((1.4,0,3.04),(2.43,0,3.04),'Body'),
        'Head': ((2.43,0,3.04),(3.75,0,2.44),'Neck'),
        'Tail': ((-2.52,0,2.95),(-3.85,0,1.05),'Body'),
        'Saddle': ((-.56,0,3.8),(-.56,0,4.87),'Body')
    }
    for name,p in m.sockets.items():
        m.bones[name] = (p,(p[0],p[1],p[2]+.35),'Saddle')
    ball((-.45,0,2.92),(2.89,1.56,1.51),'hide',detail=3)
    ball((1.24,0,3.05),(1.52,1.66,1.69),'earth',detail=3)
    for x in (-1.88,1.48):
        for s in (-1,1):
            front = x>0
            leg = ('Fore' if front else 'Hind')+('_L' if s>0 else '_R')
            hip = (x,1.01*s,2.87)
            knee = (x+(-.37 if front else .47),1.33*s,1.63)
            ankle = (x+(.17 if front else -.26),1.35*s,.43)
            toe = (ankle[0]+.72,ankle[1],.21)
            m.part = leg
            m.bones[leg] = (hip,knee,'Body')
            rod(hip,knee,.82,'hide',.57)
            ball(hip,(.93,.78,1.03),'hide')
            for i in range(3):
                ball((x+.08*i,s*(1.59+.03*i),3.29-.39*i),
                     (.73-i*.08,.31,.53),'horn' if i==0 else 'bark',(0,-.45,0))
            m.part = leg+'Shin'
            m.bones[m.part] = (knee,ankle,leg)
            ball(knee,(.59,.55,.61),'bark')
            rod(knee,ankle,.53,'hide',.42)
            rod((ankle[0],ankle[1],.57),(ankle[0],ankle[1],.74),.48,'gold',.5)
            m.part = leg+'Foot'
            m.bones[m.part] = (ankle,toe,leg+'Shin')
            box((ankle[0]+.15,ankle[1],.284),(1.24,1.1,.568),'earth',.15,taper=.77)
            for i in range(-1,2):
                ball((toe[0],toe[1]+i*.31,.18),(.24,.156,.176),'horn')
    m.part = 'Neck'
    ball((2,0,3.14),(1.15,1.38,1.42),'moss')
    for i in range(13):
        a = i*tau/13
        ball((2.26,1.21*sin(a),3.12+1.23*cos(a)),(.66,.36,.41),'leaf' if i%2 else 'bud',(0,.43,0))
    m.part = 'Head'
    ball((2.99,0,2.94),(1.23,1.02,1.11),'hide',(0,.37,0),3)
    ball((3.75,0,2.38),(.91,.82,.59),'bark',(0,.42,0))
    ball((4.25,0,2.16),(.44,.67,.4),'earth')
    ball((3.34,0,3.54),(1.24,.98,.44),'horn',(0,.56,0))
    for s in (-1,1):
        rod((2.93,s*.54,3.54),(2.14,s*1.1,4.45),.33,'horn',.027)
        ball((3.52,s*.817,2.94),(.25,.136,.21),'earth')
        ball((3.56,s*.91,2.97),(.13,.08,.105),'amber')
        ball((4.54,s*.36,2.29),(.1,.14,.087),'graphite')
        rod((3.48,s*.65,2.15),(4.08,s*.97,2.3),.15,'horn',.079)
        rod((4.08,s*.97,2.3),(4.35,s*.99,2.66),.079,'horn',.017)
        rod((3.04,s*.89,3.42),(3.87,s*.6,2.99),.19,'horn',.085)
    m.part = 'Tail'
    rod((-2.64,0,2.95),(-3.58,0,1.31),.39,'hide',.14)
    ball((-3.75,0,1.07),(.32,.33,.62),'leaf',(0,.65,0))
    m.part = 'Saddle'
    box((-.56,0,4.34),(4.55,3.77,.54),'leaf',.14)
    for i in range(10):
        box((-2.72+i*.48,0,4.743),(.47,4.15,.25),'wood' if i%2 else 'bark')
    for s in (-1,1):
        for x in (-2.46,.01,1.24):
            rod((x,s*1.26,3.04),(x,s*1.86,4.71),.14,'bark')
            box((x,s*1.92,4.63),(.25,.24,.31),'gold')
        box((-.56,s*1.88,4.54),(4.89,.27,.39),'bark')
        rod((-1.62,s*1.98,5.12),(.59,s*1.98,5.12),.23,'earth')
        for x in (-1.6,-1.45,-1.3,-.08,.07,.22,.52):
            rod((x,s*1.98,5.12),(x+.09,s*1.98,5.12),.29,'gold')
    for s in (-1,1):
        rod((-1.4+s*.31,-2.02,4.65),(-1.4,-2.11,3.44),.034,'gold')
    rod((-1.4,-2.11,3.02),(-1.4,-2.11,3.44),.19,'wood',.39)
    rod((-1.4,-2.11,3.4),(-1.4,-2.11,3.48),.4,'gold')
    return m


def council():
    m = Model('EMR_B01_Mesh')
    box,rod,ball = m.box,m.rod,m.ball
    rng = random.Random(2177)
    m.sockets = {'Exit':(6.2,0,0),'Beacon':(1.34,0,1.98)}
    m.colliders = [((0,0,1.1),(8.64,8.64,2.2)),((-2.,0,4.),(3.21,6.,4.))]
    rod((0,0,0),(0,0,.62),5.87,'moss',5.49,24)
    rod((.77,0,.37),(.77,0,1.52),4.09,'earth',3.92,24)
    rod((1.1,0,1.43),(1.1,0,1.71),3.7,'stone',n=24)
    m.arc((1.34,0,1.726),2.13,.052,'gold')
    for i in range(8):
        box((5.78-i*.29,0,.105*(i+1)),(.38,2.05,.21*(i+1)),'stone')
    for i in range(9):
        a = tau*(i+1)/10
        x,y = cos(a),sin(a)
        p = (-2.28+.86*x,1.01*y,2.94)
        q = (x*4.68,y*4.57,.96)
        if abs(a-pi)>1.3:
            p = (3.36*x,3.55*y,1.38)
        rod(p,q,1.04,'bark',.69,n=8)
        rod(q,(x*6.01,y*6.01,.22),.71,'bark',.17,n=8)
        ball((x*4.86,y*4.88,1.05),(.91,.53,.42),'leaf',(0,.34,a))
    rod((-2.4,0,1.),(-2.01,0,5.68),2.09,'earth',1.17,n=11)
    for i in range(9):
        a = i*tau/9
        rod((-2.41+1.77*cos(a),1.8*sin(a),.58),(-2.1+cos(a+.55),sin(a+.55),5.72),
            .59,'bark',.42,n=7)
    for i,(x,y,z,r) in enumerate([(-2.5,-1.3,8.48,2.86),(-3.3,2.39,7.23,2.23),
                                   (-.48,3.92,6.65,1.92),(.42,-4.13,5.44,1.66),(-3.05,-3.46,5.61,1.88)]):
        m.part = f'Crown{i}'
        joint = (-1.9+(x+1.9)*.54,y*.61,z-2.25)
        rod((-2.02,0,2.59),joint,1.05,'bark',.65)
        rod(joint,(x,y,z),.67,'wood',.29)
        for j in range(8):
            a = tau*j/8
            px,py = x+.55*r*cos(a),y+.55*r*sin(a)
            h = z+rng.uniform(-.31,.32)
            ball((px,py,h),(.64*r,.59*r,.41*r),'leaf' if j%3 else 'moss')
            ball((px,py,h+.29*r),(.47*r,.5*r,.28*r),'bud' if j%3 else 'leaf')
        ball((x,y,z+.38*r),(.74*r,.74*r,.4*r),'bud')
    for s in (-1,1):
        m.part = f'Lodge{s}'
        x,y,z = (-.6,s*2.7,4.62 if s>0 else 4.19)
        rod((-2,0,2.81),(x,y,z),.54,'bark',.31)
        box((x,y,z),(2.32,2.21,.27),'wood')
        box((x,y,z+.71),(1.56,1.48,1.24),'bark')
        for d in (-1,1):
            box((x,y+d*.55,z+1.58),(2.18,1.43,.17),'moss',.04,(-d*.67,0,0))
            box((x+.86,y+d*.45,z+.79),(.1,.37,.53),'amber')
            rod((x+1.09,y,z+2.04),(x+1.09,y+d*1.1,z+1.13),.089,'gold')
    for i in range(7):
        a = .85+i*(tau-1.7)/6
        x,y = cos(a),sin(a)
        m.part = f'Seat{i}'
        box((1.34+x*2.42,y*2.42,2.01),(.69,.75,.6),'wood',.07,(0,0,a))
        box((1.34+x*2.77,y*2.77,2.43),(.21,.76,1.43),'bark',.063,(0,.13,a))
        ball((1.34+x*2.858,y*2.858,3.17),(.17,.17,.25),'amber')
    m.part = 'Beacon'
    rod((1.34,0,1.71),(1.34,0,1.96),.87,'gold',.63,n=7)
    for i in range(7):
        a = tau*i/7
        ball((1.34+.39*cos(a),.39*sin(a),2.01),(.25,.095,.1),'amber',(0,-.23,a))
    return m
