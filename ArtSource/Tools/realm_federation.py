"""Federation prototypes, dimensions in metres."""
from math import cos, sin, tau, pi
from realm_geometry import Model


def hauler():
    m = Model('FED_U01_Mesh')
    box,rod = m.box,m.rod
    m.sockets = {'Cargo':(-.78,0,1.44)}
    m.colliders = [((0,0,1.05),(4.34,2.4,2.1))]
    box((0,0,.81),(4.26,1.72,.46),'graphite',.11)
    box((.04,0,1.05),(4.2,2.2,.23),'steel',.06)
    box((1.33,0,1.42),(1.54,2.02,.66),'ceramic',.15,taper=.93)
    box((1.22,0,1.91),(1.42,1.89,.71),'glass',.14,taper=.76)
    box((1.16,0,2.29),(1.25,1.82,.19),'ceramic',.065)
    box((1.12,0,2.39),(.8,1.26,.06),'steel')
    box((2.12,0,1.05),(.24,2.16,.33),'graphite')
    box((2.255,0,1.05),(.03,.76,.14),'orange')
    for s in (-1,1):
        rod((1.92,s*.83,1.6),(1.74,s*.75,2.25),.049,'ceramic')
        box((2.08,s*.65,1.39),(.13,.41,.13),'lamp')
        box((1.14,s*1.03,1.5),(.68,.05,.1),'orange')
        box((.24,s*1.07,1.21),(.49,.26,.1),'orange')
        for x in (.06,.44):
            rod((x,s*1.16,1.24),(x,s*1.16,1.81),.036,'orange')
        rod((.06,s*1.16,1.81),(.44,s*1.16,1.81),.04,'orange')
        for i,x in enumerate((1.48,-.4,-1.56)):
            m.part = f'Axle{i}'
            rod((x,0,.54),(x,s*1.09,.54),.15,'steel')
            m.part = f'Wheel{i}_{s}'
            rod((x,s*.83,.54),(x,s*1.29,.54),.51,'graphite',n=20)
            for k in range(14):
                a = tau*k/14
                box((x+.514*sin(a),s*1.06,.54+.514*cos(a)),(.137,.47,.049),'graphite',.012,(0,a,0))
            for y,r,mat in ((1.3,.34,'steel'),(1.335,.24,'ceramic'),(1.37,.13,'orange')):
                rod((x,s*(y-.045),.54),(x,s*y,.54),r,mat,n=12)
        m.part = 'Body'
    m.part = 'Hopper'
    box((-.96,0,1.34),(2.15,1.91,.28),'steel')
    for s in (-1,1):
        box((-.96,s*1.01,1.81),(2.24,.14,.95),'ceramic',.04,(-s*.23,0,0))
        box((-.96,s*1.13,2.3),(2.38,.16,.13),'orange')
        for x in (-1.84,-1.19,-.54,-.09):
            box((x,s*1.117,1.84),(.099,.1,.79),'steel',.02,(-s*.23,0,0))
        box((-.96+1.09*s,0,1.83),(.14,2.14,.94),'ceramic',.04,(0,s*.14,0))
        box((-.96+1.16*s,0,2.3),(.125,2.34,.14),'orange')
    m.part = 'Arm'
    for a,b in [((.25,-.78,1.27),(-.34,-1.12,2.85)), ((-.34,-1.12,2.85),(-1.48,-1.12,2.67))]:
        rod(a,b,.12,'orange',n=6)
        rod((b[0],b[1]-.14,b[2]),(b[0],b[1]+.14,b[2]),.16,'steel')
    for s in (-1,1):
        rod((-1.48,-1.12,2.64),(-1.48+s*.24,-1.12,2.46),.055,'graphite')
        rod((-1.48+s*.24,-1.12,2.46),(-1.48+s*.13,-1.12,2.22),.06,'steel',.018)
    return m


def factory():
    m = Model('FED_B07_Mesh')
    box,rod = m.box,m.rod
    m.sockets = {'Exit':(5.2,0,.2),'AirExit':(-2.87,0,4.52),'Crane':(1.55,0,5.51),'Relay':(-3.,3.1,4.7)}
    m.colliders = [((0,0,.12),(10,8,.24)), ((-3.,0,1.98),(3.8,4,3.8))]
    box((0,0,.12),(10,8,.24),'graphite',.08)
    for i in range(16):
        box((4.68-i*.6,0,.26),(.45,3.78,.09),'steel')
    for s in (-1,1):
        m.colliders.append(((0,3*s,2.1),(9.8,2,4.2)))
        box((0,1.18*s,.36),(9.96,.21,.19),'track')
        box((0,3*s,1.76),(9.8,2,3.35),'steel',.27)
        box((0,3.89*s,.87),(9.35,.2,.17),'orange')
        for i,x in enumerate((-3.64,-1.22,1.2,3.62)):
            box((x,3*s,2.66),(2.35,2.04,3.03),'ceramic',.17,taper=.88)
            box((x,4*s,2.28),(1.64,.12,1.47),'graphite')
            for j in range(6):
                box((x,4.07*s,1.77+j*.2),(1.53,.1,.1),'track')
            if i in (0,2):
                box((x,3*s,4.18),(1.73,.92,.07),'glass')
                for j in range(6):
                    box((x-.72+j*.28,3*s,4.24),(.08,.88,.06),'steel')
        box((.1,2.28*s,4.16),(9.58,.22,.26),'steel')
        box((4.83,3*s,2.65),(.11,1.1,1.49),'steel')
        box((4.91,3*s,2.69),(.1,.76,.18),'lamp')
        m.part = 'Gantry'
        box((1.55,2.3*s,4.85),(.91,.6,1.42),'orange',.1)
        box((1.55,2.3*s,4.4),(1.69,.55,.31),'graphite')
        m.part = 'Body'
    box((-3.03,0,1.98),(3.71,4,3.44),'steel',.21)
    box((-3.03,0,3.67),(3.44,3.91,.6),'graphite',.1)
    for s in (-1,1):
        m.part = f'Hatch_{s}'
        box((-3.03,s*.869,4.09),(3.09,1.68,.35),'ceramic',.11)
        box((-3.03,s*.18,4.27),(2.72,.18,.06),'orange')
    m.part = 'Gantry'
    for x in (1.25,1.85):
        box((x,0,5.53),(.29,5.34,.55),'orange',.06)
    box((1.55,0,5.58),(1.11,1.37,.74),'steel',.1)
    for s in (-1,1):
        rod((1.55,s*.39,5.45),(1.55,s*.39,3.95),.046,'graphite')
        rod((1.55,s*.39,3.95),(1.55,s*.9,3.46),.11,'ceramic')
        rod((1.55,s*.9,3.46),(1.55,s*.52,3.04),.13,'ceramic',.065)
    m.part = 'Relay'
    rod((-3,3,4.1),(-3,3,5.48),.17,'steel',.09)
    rod((-3,3,5.43),(-3,3,5.93),.13,'lamp')
    for i in range(7):
        box((-.85+.52*i,-3.18,4.24),(.31,.28,.12),'lamp')
    return m
