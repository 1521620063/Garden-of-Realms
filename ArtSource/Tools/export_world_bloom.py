"""EMR_B12. A single eight-petalled crown carried by a carved living stump."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from realm_geometry import Model, prism


def radial(a, r, z, lateral=0.):
    return (r*cos(a)-lateral*sin(a), r*sin(a)+lateral*cos(a), z)


EMITTER = (0, 0, 8.3)
PIVOTS = dict(Base=(0, 0, 0), Stump=(0, 0, .32), Bowl=(0, 0, 3.58),
              Heart=(0, 0, 4.9), Seeds=EMITTER)
for i in range(8):
    # The project FBX importer reflects Y. Bake the yaw into the petal itself.
    PIVOTS[f'Petal{i}'] = radial(-i*tau/8, 1.1, 4.92)
SOCKETS = dict(Emitter=EMITTER, **{k:v for k,v in PIVOTS.items() if k != 'Base'})


def turned(m, profile, n, lobes=0):
    """Revolve the bark and bowl profiles, including their inner return surfaces."""
    points = []
    for r, z, depth, color in profile:
        for i in range(n):
            a = tau*i/n
            points.append(radial(a, r+depth*cos(lobes*a), z))
    m.add(points, prism(n,len(profile)), profile[0][3])
    colors = m.parts[m.part][2]
    colors[-1-n*(len(profile)-1)] = profile[-1][3]
    for j, (_,_,_,color) in enumerate(profile[1:]):
        k = len(colors)-n*(len(profile)-1-j)
        colors[k:k+n] = [color]*n


def leaf(m, a, origin, length, rise, width, color):
    """Folded spear leaves with a high central ridge."""
    r,z = origin
    tip = radial(a,r+length,z+rise)
    left,right = [radial(a,r+.46*length,z+.47*rise,s*width) for s in (-1,1)]
    keel = radial(a,r+.48*length,z+.48*rise-.12*width)
    ridge = radial(a,r+.4*length,z+.57*rise+.42*width)
    m.add([radial(a,r,z),left,tip,right,keel,ridge],
          [(i,(i+1)%4,5) for i in range(4)]+[((i+1)%4,i,4) for i in range(4)],color)


def footing(m):
    m.part = 'Base'
    turned(m, [(4.86,0.,0,'slate'),(4.83,.16,0,'slate'),(4.74,.24,0,'earth'),
               (4.6,.32,.06,'moss')], 48, 8)
    for i in range(8):
        a = i*tau/8
        m.arc((0,0,.215),4.785,.078,'lamp',a-.211,.422,3)
        m.arc((0,0,.217),4.783,.046,'gold',a+.226,.334,2)
        b = a+tau/16
        for j in (-1,0,1):
            m.ball(radial(b+.119*j,4.179,.404),(.516,.374,.23-.041*abs(j)),
                   'leaf' if j else 'moss',(.03,-.046,b+.31*j),detail=1)
            leaf(m,b+.097*j,(3.449,.413),1.046-.183*abs(j),.777-.396*abs(j),
                 .33,'leaf' if j else 'bud')
        m.ball(radial(b,4.492,.571),(.211,.189,.244),'lamp',detail=1)

    m.part = 'Stump'
    turned(m, [(1.82,.32,.18,'earth'),(1.441,1.35,.19,'bark'),(1.127,2.62,.12,'bark'),
               (1.31,3.32,.12,'wood'),(1.605,3.712,.07,'bark')],32,8)
    for i in range(8):
        a = i*tau/8
        # A fluted buttress flows down from the chalice and forks over the moss.
        path = [(1.74,3.904,.272,0.),(1.305,3.163,.341,.032),(1.331,2.327,.396,.095),
                (1.619,1.507,.539,.084),(2.449,.906,.467,.011),
                (3.389,.568,.302,-.104),(4.34-.306*(i%2),.347,.094,-.171)]
        points = []
        for r,z,w,twist in path:
            for k in range(8):
                t = k*tau/8
                points.append(radial(a+twist,r+w*cos(t),z+.71*w*cos(t),w*sin(t)))
        m.add(points,[face[::-1] for face in prism(8,len(path))],'bark')
        colors = m.parts[m.part][2]
        for j in range(len(path)-1):
            colors[-(len(path)-1-j)*8] = 'wood'
            colors[-(len(path)-1-j)*8+6] = 'hide'
        m.rod(radial(a-.03,2.697,.817),radial(a+.185,3.885,.346),.253,'wood',.065,7)
        leaf(m,a+.214,(2.806,.414),.773,.633,.271,'bud')
        leaf(m,a-.191,(1.29,2.728),1.053,.812,.4,'leaf')
    for z,r in ((2.464,1.49),(2.665,1.476)):
        m.arc((0,0,z),r,.072,'gold',segments=24)


def chalice(m):
    m.part = 'Bowl'
    turned(m, [(1.39,3.58,0,'earth'),(1.55,3.699,0,'gold'),(1.89,3.89,.03,'earth'),
               (2.312,4.201,.085,'bark'),(2.468,4.565,.129,'moss'),
               (2.534,4.792,.142,'leaf'),(2.62,4.893,.13,'gold'),
               (2.599,5.022,.114,'gold'),(2.407,5.069,.093,'horn'),
               (2.225,4.928,.073,'wood'),(1.857,4.861,0,'earth'),
               (1.364,4.991,0,'moss')],48,8)
    for i in range(8):
        a = i*tau/8
        # Two gold vines meet below each inset amber lozenge.
        for side in (-1,1):
            low = radial(a,2.08,3.977)
            mid = radial(a+side*.215,2.337,4.302)
            high = radial(a+side*.343,2.406,4.819)
            m.rod(low,mid,.076,'gold',.052,6)
            m.rod(mid,high,.052,'gold',.067,6)
        m.ball(radial(a,2.535,4.485),(.137,.308,.376),'gold',(0,-.336,a),detail=1)
        m.ball(radial(a,2.65,4.514),(.113,.176,.241),'amber',(0,-.336,a),detail=1)
        b = a+tau/16
        m.rod(radial(b,2.379,4.576),radial(b,2.379,3.611),.034,'gold',n=6)
        m.ball(radial(b,2.379,3.594),(.129,.129,.101),'gold',detail=1)
        m.ball(radial(b,2.379,3.362),(.165,.154,.254),'amber',detail=1)
        leaf(m,b,(1.573,4.889),1.314,1.066,.52,'leaf')
        leaf(m,a,(1.56,4.929),1.494,.704,.622,'bud')
        m.rod(radial(a,1.699,5.067),radial(a,2.874,5.594),.048,'gold',.014,5)


def petal(m, index):
    """A cupped blade. Paired skins meet in a narrow gold edge at the curled lip."""
    m.part = f'Petal{index}'
    a = -index*tau/8
    # Radius of the keel, height above the hinge, half-width and edge curl.
    rings = [(1.1,0.,.274,.046),(1.585,.413,.515,.117),(1.968,1.247,.726,.176),
             (2.101,2.101,.789,.174),(2.008,2.887,.741,.165),
             (1.724,3.609,.59,.126),(1.502,4.105,.317,.073),(1.67,4.46,.038,.014)]
    if index%2:
        rings = [(r,h*.951,w,c) for r,h,w,c in rings]
    def at(j,u,side=1,extra=0.):
        r,h,w,c = rings[j]
        return radial(a,r-c*u*u+side*(.054+extra),4.92+h,u*w)
    blade = 'white' if index%2 else 'stone'
    points = []
    for j in range(len(rings)):
        points.extend(at(j,u,side) for side in (1,-1) for u in
                      ((-1,-.84,0,.84,1) if side==1 else (1,.84,0,-.84,-1)))
    m.add(points,prism(10,len(rings)),'gold')
    colors = m.parts[m.part][2]
    for j in range(len(rings)-1):
        k = len(colors)-10*(len(rings)-1-j)
        body = ('leaf','bud',blade,blade,blade,blade,'amber')[j]
        edge = ('moss','leaf','bud','horn','gold','gold','amber')[j]
        lining = ('gold','amber','horn','white','white','white','amber')[j]
        colors[k:k+10] = [edge,body,body,edge,'gold',edge,lining,lining,edge,'gold']
    # Raised veins on both surfaces remain legible after the 45 degree turn.
    for side in (-1,1):
        for j in range(1,len(rings)-1):
            m.rod(at(j,0,side),at(j+1,0,side),.056-j*.005,'gold',.051-j*.005,5)
        for j in (2,3,4):
            for s in (-1,1):
                m.rod(at(j,0,side),at(j+1,s*.851,side),.036,
                      'gold' if j==2 else 'amber',.011,5)
    m.ball(at(5,0,1,.019),(.081,.119,.193),'amber',(0,-.31,a),detail=1)


def heart(m,seeds):
    m.part = 'Heart'
    turned(m, [(.989,4.9,0,'moss'),(.734,5.986,.068,'leaf'),(.533,6.638,.048,'bud'),
               (.895,7.044,.054,'gold')],24,8)
    m.ball((0,0,7.29),(.935,.935,.863),'amber')
    for i in range(8):
        a = tau*i/8
        m.rod(radial(a,.55,6.334),radial(a,1.16,7.433),.098,'gold',.047,6)
        m.ball(radial(a,1.16,7.463),(.14,.144,.23),'amber',(0,.291,a),detail=1)
        leaf(m,a+tau/16,(.492,6.089),.967,.788,.327,'bud')
    # Seven village leaves cradle an off-centre seed.
    for i in range(7):
        a = tau*i/7
        m.ball(radial(a,.524,7.946),(.342,.143,.103),'gold',(0,.463,a+.31),detail=1)
    m.ball((.051,.038,8.073),(.242,.239,.146),'white',detail=1)
    if seeds:
        m.part = 'Seeds'
        for i in range(13):
            a = i*2.4
            r = .089+.091*i
            z = EMITTER[2]+.114*i
            m.ball(radial(a,r,z),(.116,.121,.224),'amber' if i%3 else 'white',(0,.141+.051*i,a),detail=1)
            m.rod(radial(a,r,z),radial(a,r-.17,z-.242),.074,'gold',.009,5)


def bloom(seeds=False):
    m = Model('EMR_B12_Mesh')
    m.sockets = SOCKETS
    m.colliders = [((0,0,1.948),(3.853,3.853,3.896))]
    footing(m)
    chalice(m)
    for i in range(8):
        petal(m,i)
    heart(m,seeds)
    return m


if __name__ == '__main__':
    export_realm.OUT /= 'WorldBloom'
    export_realm.OUT.mkdir(exist_ok=True)
    entry = export_realm.export('Civilizations/Emerald',bloom)
    model = bloom(True)
    sockets = dict(Base=SOCKETS, Heart=dict(Emitter=EMITTER))
    for name,pivot in PIVOTS.items():
        export_realm.reset()
        export_piece(model,name,[name],pivot,'WorldBloom','EMR_B12_',sockets.get(name))
    entry.update(Pivots=PIVOTS)
    (export_realm.OUT/'WorldBloom.json').write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
