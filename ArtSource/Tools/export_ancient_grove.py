"""Ancient Grove. Paired living arches shelter an avenue with a hinged root causeway."""
import json
from math import cos, sin, tau, atan2
from pathlib import Path
import sys

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, prism

PIVOTS = dict(Base=(0,0,0), Bridge=(0,-1.15,.78), Motes=(0,0,2.41))
for side, suffix in ((-1,'L'),(1,'R')):
    foot = (side*2.968,.4,.27)
    PIVOTS['Root'+suffix] = PIVOTS['Trunk'+suffix] = PIVOTS['Crack'+suffix] = foot
    PIVOTS['Crown'+suffix] = (side*1.66,.4,6.39)
SOCKETS = dict(Exit=(0,-7.5,0), **{k:v for k,v in PIVOTS.items() if k != 'Base'})
LANDING = (0,-4.72,0)


def stalk(m, rings, color, accent, count=12):
    """Continuous fluted bark through the bends, with a pale grain every third face."""
    verts = [(x+r*cos(i*tau/count),y+r*sin(i*tau/count),z)
             for x,y,z,r in rings for i in range(count)]
    faces = prism(count,len(rings))
    m.add(verts,faces,color)
    colors = m.parts[m.part][2]
    for i in range(2,len(faces),3):
        colors[i-len(faces)] = accent


def sacred_tree(m, s, name, damaged):
    rod, ball = m.rod, m.ball
    foot = PIVOTS['Trunk'+name]
    m.part = 'Root'+name
    for i in range(8):
        a = tau*i/8
        # The long roots run alongside the processional path.
        end = (s*(3.129+1.09*cos(a)),.426+3.51*sin(a),.258)
        knee = (s*(3.05+1.146*cos(a+.198)),.4+1.982*sin(a+.198),.704)
        start = (s*(2.976+.611*cos(a)),.4+.611*sin(a),1.33+.17*cos(3*a))
        rod(start,knee,.455,'bark',.31,8)
        rod(knee,end,.321,'wood',.088,8)
        for j in range(3):
            b = a+j*.29
            ball((end[0]+s*.19*cos(b),end[1]+.23*sin(b),.458+.1*j),
                 (.489,.23,.164),('moss','leaf','bud')[j],(0,-.174-.316*j,s*b),detail=1)

    m.part = 'Trunk'+name
    rings = [(foot[0],.4,.27,1.244),(s*2.976,.4,1.42,.988),(s*3.14,.4,2.62,.823),
             (s*2.956,.4,3.84,.704),(s*2.447,.4,4.93,.591),(s*1.639,.4,5.72,.536),
             (s*1.594,.4,6.44,.403)]
    stalk(m,rings,'bark','wood')
    for i in (0,2,4,6,8,10):
        a = tau*i/12
        path = [(x+r*cos(a),y+r*sin(a),z) for x,y,z,r in rings]
        for j,(p,q) in enumerate(zip(path,path[1:])):
            rod(p,q,.091-.007*j,'bark',.088-.007*j,6)
    for z,x,r in ((1.422,2.976,1.044),(1.673,3.012,1.024),(3.841,2.956,.747)):
        rod((s*x,.4,z-.066),(s*x,.4,z+.066),r,'gold',r-.012,12)

    knee = (s*1.451,.38,5.772)
    elbow = (s*.749,.358,6.034)
    rod(knee,elbow,.469,'bark',.394,9)
    rod(elbow,(s*.001,.358,6.137),.403,'wood',.326,9)
    for v in (-1,1):
        p = (s*2.878,.4+v*1.228,5.447)
        rod((s*2.981,.4,3.719),p,.393,'bark',.222,8)
        rod(p,(s*2.262,.4+v*1.811,6.44),.249,'wood',.128,8)
        for i in range(4):
            ball((s*(3.09+.187*i),.4+v*(1.198+.156*i),5.357+.199*i),
                 (.661,.275,.171),'bud' if i%2 else 'leaf',(0,-s*(.177+.269*i),v*.384),detail=1)
        # Amber seed lanterns drape from either side of the arch.
        y = .4+v*.465
        a = (s*1.56,y,5.764)
        b = (s*1.56,y,4.972)
        rod(a,b,.037,'gold',n=6)
        ball(b,(.161,.161,.108),'gold',detail=1)
        ball((b[0],y,4.657),(.23,.23,.388),'amber')
        rod((b[0],y,4.381),(b[0],y,4.087),.154,'gold',.014,6)
        for i in range(3):
            ball((s*(1.371+i*.359),y,5.884-.173*i),(.446,.181,.16),
                 'leaf' if i%2 else 'bud',(0,.491*s,0),detail=1)
    if damaged:
        m.part = 'Crack'+name
        # Trace a fork on the south-facing bark, following the flared grain.
        path = [(s*x,y,z) for x,y,z in ((2.891,-.559,1.752),(3.237,-.493,2.266),
                                         (3.048,-.436,2.61),(3.368,-.339,3.019),
                                         (2.963,-.354,3.63))]
        for i,(p,q) in enumerate(zip(path,path[1:])):
            rod(p,q,.068+.025*(i==1),'earth',.101 if i<3 else .024,6)
        rod(path[2],(s*2.601,-.246,2.908),.075,'earth',.008,6)

    m.part = 'Crown'+name
    # Offset layers make the two crowns distinct even when they touch.
    lift = .38 if s<0 else 0.
    for x,y,z,rx,ry,rz,color in [
        (1.894,.32,6.418,1.746,2.233,.916,'moss'),
        (1.303,1.959,6.753,1.298,1.543,.831,'leaf'),
        (2.656,1.072,6.757,1.114,1.564,.772,'bud'),
        (2.418,-1.197,6.566,1.196,1.253,.704,'leaf'),
        (.946,-.978,6.844,.931,1.264,.633,'bud'),
        (1.641,.421,7.359,1.648,1.817,.942,'leaf'),
        (1.248,.934,7.864,1.141,1.288,.567,'bud')]:
        ball((x*s,y,z+lift),(rx,ry,rz),color,(.071,.077*s,.09*s))
    for i in range(7):
        a = i*tau/7
        ball((s*(1.31+.721*cos(a)),.86+.772*sin(a),8.308+lift),
             (.623,.313,.174),'bud' if i%2 else 'leaf',(0,-.386,a if s>0 else tau*.5-a),detail=1)
    ball((s*1.31,.86,8.467+lift),(.233,.233,.244),'amber',detail=1)


def avenue(m):
    m.part = 'Base'
    m.box((0,1.756,.277),(3.168,5.72,.554),'slate',.084)
    for i in range(10):
        m.box((0,-.85+.566*i,.614),(3.017,.548,.175),'earth' if i%2 else 'bark',.047)
    for s in (-1,1):
        m.box((s*3.108,.029,.116),(3.586,9.782,.232),'slate',.108)
        m.box((s*3.101,.029,.24),(3.411,9.53,.135),'moss',.06)
        for y in (-4.69,4.69):
            m.box((s*3.102,y,.288),(3.302,.163,.183),'lamp',.045)
        m.box((s*1.391,1.781,.713),(.157,5.619,.093),'gold',.043)
        for i in range(6):
            y = -3.972+i*1.524
            m.rod((s*4.747,y,.248),(s*4.747,y+1.16,.248),.081,'lamp' if i%2 else 'gold',n=6)
    m.part = 'Bridge'
    origin = Vector(PIVOTS['Bridge'])
    delta = Vector(LANDING)-origin
    angle = atan2(-delta.z,-delta.y)
    for i in range(10):
        mid = origin+delta*((i+.5)/10)
        mid.z += .088
        m.box(mid,(2.945,delta.length/10-.008,.172),'wood' if i%2 else 'bark',.033,(angle,0,0))
    for s in (-1,1):
        m.rod((s*1.412,-1.15,.898),(s*1.412,-4.671,.155),.137,'bark',.101,9)
        for i in range(5):
            mid = origin+delta*((i+.5)/5)
            m.ball((s*1.191,mid.y,mid.z+.191),(.314,.098,.061),
                   'gold' if i<4 else 'lamp',(0,0,s*.79),detail=1)
    # A taper gives the last board an actual contact edge at the landing socket.
    m.add([(-1.427,-4.603,.032),(1.427,-4.603,.032),(1.427,-4.72,0),(-1.427,-4.72,0),
           (-1.427,-4.603,.196),(1.427,-4.603,.196),(1.427,-4.72,.026),(-1.427,-4.72,.026)],
          [(0,1,2,3),(7,6,5,4),(0,4,5,1),(3,2,6,7),(0,3,7,4),(1,5,6,2)],'horn')
    m.part = 'Motes'
    for i in range(14):
        a = tau*i/14
        m.ball((1.246*cos(a),1.011*sin(3*a),1.375+.221*i),(.078,.087,.129),
               'amber' if i%3 else 'mint',detail=1)


def grove(damaged=False):
    m = Model('EMR_B11_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((s*3.056,0,1.447),(2.962,8.631,2.894)) for s in (-1,1)]
    avenue(m)
    for s,name in ((-1,'L'),(1,'R')):
        sacred_tree(m,s,name,damaged)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'AncientGrove'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald',grove)
    model = grove(True)
    sockets = dict(Base=SOCKETS, Bridge=dict(Landing=LANDING))
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'AncientGrove','EMR_B11_',sockets.get(name))
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'AncientGrove.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
