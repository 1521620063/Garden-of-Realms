"""TAI_U07 and TAI_U10. Sword decks, separate throwing blades and articulated riders."""
import json
from pathlib import Path
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_disciple import disciple
from export_parts import export_piece
from realm_geometry import Model, prism

ROOT = (0, 0, .12)


def blade(m, start, end, radius, depth, color):
    a, b = Vector(start), Vector(end)
    forward = (b-a).normalized()
    lateral = Vector((0, 0, 1)).cross(forward).normalized()
    normal = forward.cross(lateral)
    rings = [(0., .55), (.23, 1.), (.81, .69), (1., .012)]
    points = [a.lerp(b, k) + lateral*x*r*radius + normal*y*r*depth
              for k, r in rings for x, y in [(1, 0), (0, 1), (-1, 0), (0, -1)]]
    m.add(points, prism(4, len(rings)), color)
    m.rod(a.lerp(b, .035)+normal*(depth*.62), a.lerp(b, .24)+normal*depth, .024, 'gold', .017, 6)
    m.rod(a.lerp(b, .24)+normal*depth, a.lerp(b, .78)+normal*(depth*.74), .017, 'glass', .008, 6)


def deck(m, air, pivots):
    m.part = 'Board'
    pivots['Board'] = ROOT
    m.sockets = dict(SwordRoot=ROOT)
    width = .36 if air else .47
    # Flat top contact surface at .22 m. The asset origin is the lowest edge.
    rings = [(-1.42,.72), (-.92,1.), (.93,.86), (1.59,.63), (2.33,.01)]
    section = [(1.,.12), (.69,.207), (-.69,.207), (-1.,.12), (0.,0.)]
    m.add([(x,y*width*r,z if r>.1 else .12+(z-.12)*r) for x,r in rings for y,z in section],
          prism(5,len(rings)), 'mint')
    for s in (-1, 1):
        for (x,r), (xx,rr) in zip(rings, rings[1:]):
            m.rod((x,s*r*width,.12), (xx,s*rr*width,.12), .032, 'white', .022, 6)
    m.rod((-2.13,0,.12), (-1.36,0,.12), .083, 'bark', .092, 8)
    m.rod((-2.19,0,.12), (-2.05,0,.12), .114, 'gold', .099, 8)
    for s in (-1, 1):
        m.rod((-1.42,0,.12), (-1.22,s*.47,.152), .088, 'glass', .065, 6)
    m.box((.02,0,.194), (1.715,.42,.052), 'glass', .014)
    if not air:
        m.part = 'Ribbon'
        pivots['Ribbon'] = (-2.13,0,.12)
        for s in (-1,1):
            m.rod((-2.13,0,.12),(-2.46,s*.132,.39),.052,'signal',.091,5)
            m.rod((-2.46,s*.132,.39),(-3.35,s*.26,.36+s*.16),.091,'signal',.022,5)
        return
    pivots['Wing'] = (.38,-.17,.13)
    pivots['Cloud'] = (-1.21,-1.73,.39)
    for s in (-1,1):
        suffix = '' if s == -1 else 'Far'
        m.part = 'Wing'+suffix
        blade(m,(.38,s*.17,.13),(-1.84,s*3.22,.69),.421,.105,'glass')
        blade(m,(.52,s*.21,.15),(-1.48,s*3.17,.728),.24,.081,'mint')
        m.rod((.31,s*.25,.18),(-.52,s*1.31,.395),.102,'gold',.031,6)
        m.part = 'Cloud'+suffix
        for j in range(2):
            x,y,z = -1.21,s*(1.73+j*.24),.39
            m.rod((x,y,z),(x-.44,y,z-.082),.13,'ceramic',.091,7)
            m.rod((x-.44,y,z-.082),(x-1.25+j*.4,y+s*.25,z+.01),.091,'white',.008,7)


def rider(m, air, pivots):
    src = disciple()
    hip = Vector((0, 0, 1.33 if air else 1.06))
    lean = Matrix.Rotation(.035 if air else .66, 3, 'Y')
    pivots['Rider'] = tuple(hip)

    def torso(pt):
        return hip + lean @ (Vector(pt)-Vector((0, 0, 1.11)))

    for key, name in [('Body','Rider'),('Head','Head')]:
        verts, faces, mats = src.parts[key]
        m.parts[name] = ([torso(v*.01)*100 for v in verts], faces, mats)
    pivots['Head'] = tuple(torso((.03,0,1.86)))
    m.part = 'Rider'
    m.rod(torso((0,0,1.71)),torso((0,0,1.91)),.419,'glass',.205,10)
    for s in (-1,1):
        m.part = 'Rider'
        m.ball(torso((-.07,s*.29,1.856)),(.194,.117,.071),'lamp')
        m.rod(torso((-.15,s*.16,1.29)),(-.89,s*.31,.62),.145,'glass',.099,6)
        m.rod((-.89,s*.31,.62),(-1.23,s*.35,.51),.098,'white',.015,6)
        knee = (.12,s*.16,.82) if air else (.56 if s == -1 else -.19,s*.21,.78)
        x = -.09*s if air else -.55*s
        y = s*.114
        m.rod(hip+Vector((0,s*.149,0)),knee,.161,'graphite',.156)
        m.rod(knee,(x,y,.335),.128,'glass',.089)
        m.ball(knee,(.138,.143,.154),'mint')
        m.box((x+.043,y,.317),(.388,.199,.194),'graphite',.031,taper=.74)
        m.box((x+.169,y,.337),(.161,.184,.122),'white',.024)
        m.part = 'Sleeve' if s == -1 else 'SleeveFar'
        shoulder = torso((0,s*.31,1.75))
        pivots[m.part] = tuple(shoulder)
        elbow = Vector((-.06,s*.659,1.777)) if air else shoulder+Vector((-.34,-.2,-.16) if s == -1 else (.36,.167,-.08))
        hand = Vector((.12,s*.986,1.57)) if air else elbow+Vector((-.334,-.148,-.18) if s == -1 else (.39,.012,.13))
        m.rod(shoulder,elbow,.155,'white',.203,9)
        m.rod(shoulder,shoulder.lerp(elbow,.43),.176,'glass',.205,8)
        m.rod(elbow,elbow.lerp(hand,.52),.206,'white',.274,8)
        m.rod(elbow.lerp(hand,.52),elbow.lerp(hand,.62),.275,'mint',.248,8)
        m.rod(elbow,hand,.138,'graphite',.074,9)
        m.ball(hand,(.103,.08,.075),'horn')
        if not air and s == 1:
            for j in (-1,1):
                m.rod(hand+Vector((0,j*.032,0)),hand+Vector((.207,j*.037,.074)),.022,'horn',.016,6)
    pivots['Dagger'] = (.49,-.681,1.96) if air else (1.527,.44,1.684)
    for s in ([-1,1] if air else [1]):
        m.part = 'DaggerFar' if air and s == 1 else 'Dagger'
        start = Vector(pivots['Dagger'])
        start.y = s*abs(start.y)
        m.rod(start,start+Vector((.225,0,0)),.036,'bark',n=7)
        m.rod(start+Vector((.20,-.116,0)),start+Vector((.20,.116,0)),.044,'gold',n=6)
        blade(m,start+Vector((.218,0,0)),start+Vector((1.12,0,.135)),.116,.051,'mint')


def build(air):
    model = Model('TAI_U10_Mesh' if air else 'TAI_U07_Mesh')
    pivots = {}
    deck(model, air, pivots)
    rider(model, air, pivots)
    model.colliders = [((0,0,1.32),(1.71,1.32,2.64))]
    return model, pivots


if __name__ == '__main__':
    base = export_realm.OUT
    for air, folder in [(False,'SwordRider'), (True,'CloudGuard')]:
        export_realm.OUT = base/folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Taixu', lambda: build(air)[0])
        export_realm.reset()
        model, pivots = build(air)
        for name, pivot in pivots.items():
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'),
                         model.sockets if name == 'Board' else {})
        entry.update(Pivots=pivots)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
