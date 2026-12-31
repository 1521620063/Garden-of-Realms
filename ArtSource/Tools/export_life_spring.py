"""Emerald life spring. All pivots are in metres in the Blender frame."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model

PIVOTS = dict(Basin=(0,0,0), Coping=(0,0,.16), Roots=(0,0,0), Water=(0,0,.79),
              Spouts=(0,0,1.69), Leaves=(0,0,.87), Corolla=(0,0,.78), Ripple=(0,0,.82))


def polar(a, r, z):
    return (r*cos(a), r*sin(a), z)


def block(m, a, b, inner, outer, bottom, top, color):
    # A trapezoidal voussoir with a recessed seam and a chamfered upper edge.
    points = []
    for z, inset in ((bottom,0), (top-.055,0), (top,.04)):
        points.extend(polar(t, r, z) for t, r in
                      [(a+inset*.29,inner+inset),(a+inset*.29,outer-inset),
                       (b-inset*.29,outer-inset),(b-inset*.29,inner+inset)])
    faces = [(3,2,1,0), (8,9,10,11)]
    for p in (0,4):
        for i in range(4):
            j = (i+1)%4
            faces.append((p+i,p+j,p+j+4,p+i+4))
    m.add(points,faces,color)


def leaf(m, a, r, z, length, width, rise, color):
    # Fold the two halves around a raised vein.
    verts = [(0,0,0),(.33*length,-width,.26*rise),(.76*length,-.68*width,.61*rise),
             (length,0,rise),(.76*length,.68*width,.61*rise),(.33*length,width,.26*rise),
             (.48*length,0,.54*rise+.085),(.48*length,0,.54*rise-.08)]
    faces = [(i,(i+1)%6,6) for i in range(6)]+[((i+1)%6,i,7) for i in range(6)]
    m.add(verts,faces,color,polar(a,r,z),(0,0,a))
    m.rod(polar(a,r,z+.022),polar(a,r+.48*length,z+.54*rise+.093),.027,'horn',.017,5)


def spring():
    m = Model('EMR_B04_Mesh')
    m.sockets = dict(Spring=(0,0,.79))
    m.colliders = [((0,0,.48),(4.81,4.81,.96))]
    m.part = 'Basin'
    m.rod((0,0,0),(0,0,.17),2.85,'slate',2.76,32)
    m.rod((0,0,.17),(0,0,.51),2.35,'glass',2.18,32)
    for i in range(24):
        a = tau*i/24
        block(m,a+.005,a+tau/24-.005,1.98,2.55,.16,.49,'earth' if i%3 else 'slate')
    m.part = 'Coping'
    for i in range(24):
        a = tau*(i+.5)/24
        block(m,a+.006,a+tau/24-.006,1.94,2.65,.48,.96 if i%6 else .84,'stone' if i%3 else 'horn')
        b = a+tau/48
        m.ball(polar(b,2.63,.718),(.061,.143,.126),'moss',rot=(0,0,b),detail=1)
        if i%6:
            m.rod(polar(b,2.068,.968),polar(b,2.49,.968),.028,'gold',.018,6)
    m.part = 'Water'
    m.rod((0,0,.48),(0,0,.79),1.998,'mint',n=48)
    m.arc((0,0,.794),1.884,.043,'lamp',segments=36)
    for i in range(4):
        a = tau*(i+.14)/4
        m.part = 'Roots'
        way = [(2.781,.151,.173),(2.62,.814,.267),(2.33,1.48,.212),
               (1.965,1.816,.226),(1.59,1.823,.167),(1.45,1.69,.151)]
        for k,((r,h,w),(s,j,v)) in enumerate(zip(way,way[1:])):
            m.rod(polar(a,r,h),polar(a,s,j),w,'bark' if k%2 else 'wood',v,9)
            m.ball(polar(a,s,j),(v,v,v),'bark',detail=1)
        for side in (-1,1):
            m.rod(polar(a,2.65,.68),polar(a+side*.22,2.72,.21),.134,'bark',.077,7)
            m.rod(polar(a,2.35,1.41),polar(a+side*.17,2.39,1.74),.079,'wood',.031,6)
        m.rod(polar(a,1.55,1.81),polar(a,1.433,1.673),.193,'gold',.205,10)
        m.rod(polar(a,1.433,1.673),polar(a,1.403,1.646),.154,'glass',n=9)
        m.part = 'Spouts'
        points = [polar(a,1.438-.44*k/6,1.69-.94*(k/6)**2) for k in range(7)]
        for k,(p,q) in enumerate(zip(points,points[1:])):
            m.rod(p,q,.094,'lamp' if k in (1,5) else 'mint',.103,8)
        for k in range(5):
            m.ball(polar(a+(k-2)*.093,1.013+.064*(k%2),.845+.066*(k%2)),
                   (.054,.048,.061),'white',detail=1)
        m.part = 'Leaves'
        for side in (-1,1):
            leaf(m,a+side*.139,2.17,1.536,.53,.195,.467,'bud')
        for k in range(5):
            t = a+.36+.215*k
            leaf(m,t,2.13,.92,.77 if k%2 else .642,.219,.43 if k%2 else .24,
                 'leaf' if k%2 else 'bud')
    m.part = 'Corolla'
    for i in range(7):
        a = tau*i/7
        leaf(m,a,.052,.805,.683,.216,.286,'white')
        leaf(m,a+.421,.043,.856,.437,.139,.468,'amber')
    m.ball((0,0,1.097),(.235,.235,.223),'gold')
    for i in range(7):
        m.ball(polar(tau*i/7,.141,1.28),(.044,.044,.068),'amber',detail=1)
    m.part = 'Ripple'
    for i in range(4):
        a = tau*i/4
        m.arc((0,0,.817),1.29,.026,'white',a+.33,.902,8)
        m.arc((0,0,.817),1.56,.035,'lamp',a+.64,.722,7)
    assert set(m.parts) == set(PIVOTS)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'LifeSpring'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald', spring)
    model = spring()
    for name, pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'LifeSpring','EMR_B04_',model.sockets if name=='Basin' else None)
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'LifeSpring.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
