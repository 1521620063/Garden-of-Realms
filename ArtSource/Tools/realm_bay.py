"""An 8 m elevated crossing with a separate lower travel surface."""
from math import pi, sin, cos
from realm_geometry import Model


def bridge():
    m = Model('BAY_BridgeSpan')
    box,rod = m.box,m.rod
    m.sockets = {'Deck':(0,0,8.),'Underpass':(0,0,0)}
    m.colliders = [((0,0,7.67),(9.6,16,.66)),((0,0,.065),(10.4,6.6,.13))]
    m.part = 'OldRoad'
    box((0,0,.065),(10.4,6.6,.13),'slate')
    for s in (-1,1):
        box((0,2.77*s,.142),(10.4,.15,.02),'gold')
        for x in range(-4,5,2):
            box((x,0,.145),(.83,.12,.02),'stone')
    m.part = 'Arch'
    for s in (-1,1):
        m.colliders.append(((0,6.5*s,3.8),(9.6,3.,7.4)))
        for j in range(7):
            box((0,6.56*s,.55+j*1.04),(9.6,2.88,1.04),'slate' if j%2 else 'track')
        for x in (-4.2,4.2):
            box((x,s*6.4,3.68),(1.6,2.49,7.36),'stone',.13,taper=.73)
            box((x,s*6.4,.43),(1.88,2.78,.86),'track')
            box((x,s*6.4,6.68),(1.74,2.66,.47),'gold')
    for i in range(15):
        a,b = pi*(i+.01)/15,pi*(i+.99)/15
        profile = [(5.3*cos(a),1.1+5.33*sin(a)),(5.3*cos(b),1.1+5.33*sin(b)),
                   (5.3*cos(b),7.51),(5.3*cos(a),7.51)]
        verts = [(x,y,z) for x in (-4.76,4.76) for y,z in profile]
        m.add(verts,[(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],'track' if i%2 else 'slate')
        for s in (-1,1):
            box((4.8*s,5.66*cos((a+b)/2),1.1+5.71*sin((a+b)/2)),
                (.26,1.19,.82),'gold' if i==7 else 'stone',.038,((a+b)/2-pi/2,0,0))
    m.part = 'Deck'
    box((0,0,7.67),(9.6,16,.66),'stone')
    box((0,0,7.97),(8.44,15.98,.09),'slate')
    for i in range(20):
        box((0,-7.6+i*.8,8.04),(3.36,.28,.08),'earth')
    for s in (-1,1):
        box((s*1.18,0,8.11),(.16,16,.17),'track')
        box((s*4.5,0,8.41),(.56,16,.98),'stone')
        box((s*4.5,0,8.93),(.62,16,.14),'track')
        for y in (-6.45,0,6.45):
            box((s*4.5,y,8.74),(.89,.94,1.54),'stone',.09)
            box((s*4.5,y,9.54),(.99,1.03,.22),'slate')
            rod((s*4.5,y,9.62),(s*4.5,y,9.85),.32,'gold',.21,n=6)
            rod((s*4.5,y,9.85),(s*4.5,y,10.36),.21,'amber',.28,n=6)
            rod((s*4.5,y,10.36),(s*4.5,y,10.67),.39,'gold',.03,n=6)
    return m
