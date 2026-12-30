"""Council archmages in metres. Keep the aperture, staff joint and three stones independent."""
import json
from math import cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mathutils import Vector
import export_realm
from export_parts import export_piece
from export_scholars import scholar, EXTRA, HEAD
from realm_geometry import Model


def archmage(kind):
    m = Model(f'ARC_U{kind}_Mesh')
    sample, _ = scholar(3 if kind == 12 else 5)
    m.colliders = sample.colliders
    for part, geometry in sample.parts.items():
        if part not in ('Head', 'Staff', 'ForkL', 'ForkR', 'Drop'):
            m.parts[part] = geometry
    pivots = dict(Head=HEAD)
    ball, rod = m.ball, m.rod
    m.part = 'Head'
    ball((.064,0,1.85),(.184,.176,.215),'horn')
    for s in (-1,1):
        ball((.223,.074*s,1.874),(.028,.032,.024),'graphite',detail=1)
    if kind == 12:
        ball((-.05,0,1.92),(.249,.273,.282),'white')
        rod((-.09,0,2.02),(-.36,0,2.33),.2,'white',.028,7)
        for s in (-1,1):
            rod((.124,.198*s,1.69),(.13,.203*s,2.01),.094,'white',.06,7)
            rod((.18,.22*s,1.98),(.167,0,2.18),.034,'gold',.029,7)
        rod((.21,-.086,1.88),(.27,-.086,1.88),.092,'gold',.091,10)
        rod((.26,-.086,1.88),(.28,-.086,1.88),.073,'crystal',.069,10)
        focus = (.86,0,1.52)
        m.sockets['Focus'] = focus
        m.part = 'Focus'
        pivots[m.part] = focus
        for s in (-1,1):
            rod(focus,(.86,0,1.52+s*.417),.144,'crystal',.008,6)
        rod((.86,0,1.49),(.86,0,1.55),.15,'white',.15,6)
        for name,radius,offset in [('Orbit',.83,.105),('Meridian',.72,-.105)]:
            m.part = name
            pivots[name] = focus
            center = (.86,offset,1.52)
            m.arc(center,radius,.055,'gold',segments=24)
            for i in range(6):
                a = i*tau/6
                point = (.86+radius*cos(a),offset+radius*sin(a),1.52)
                ball(point,(.09,.09,.085),'indigo',detail=1)
                ball((point[0],point[1],1.59),(.065,.066,.049),'crystal',detail=1)
    else:
        ball((-.052,0,1.93),(.222,.217,.207),'earth')
        rod((0,0,1.98),(-.078,0,2.24),.237,'indigo',.309,9)
        rod((-.078,0,2.24),(-.35,0,2.62),.309,'indigo',.025,9)
        rod((0,0,1.98),(-.02,0,2.053),.25,'gold',.274,9)
        for s in (-1,1):
            rod((.24,0,2.026),(.05,.263*s,2.245),.033,'gold',.049,7)
            rod((.05,.263*s,2.245),(-.35,0,2.62),.049,'gold',.008,7)
        ball((.224,0,2.086),(.068,.076,.108),'crystal',detail=1)
        grip = Vector((.28,-.38,1.13))
        axis = Vector((.20,.44,.875)).normalized()

        def at(t,side=0):
            return tuple(grip+t*axis+side*Vector((0,axis.z,-axis.y)).normalized())

        m.sockets.update(Grip=at(0),Support=at(.63),Break=at(1.08),StaffTip=at(1.97))
        m.part = 'Staff'
        pivots['Staff'] = at(0)
        rod(at(-1.10),at(1.08),.052,'earth',.069,9)
        for t in (-1.12,-.14,.12,.78,1.01):
            rod(at(t),at(t+.07),.08,'gold',.086,8)
        m.part = 'Crown'
        pivots['Crown'] = at(1.08)
        rod(at(1.08),at(1.44),.077,'gold',.137,8)
        for s in (-1,1):
            rod(at(1.36),at(1.66,s*.25),.117,'gold',.081,7)
            rod(at(1.66,s*.25),at(1.97,s*.22),.081,'gold',.009,7)
        ball(at(1.57),(.13,.13,.19),'indigo',detail=1)
        for i,mat in enumerate(('orange','crystal','rune')):
            a = i*tau/3
            center = (-.085+.91*cos(a),.91*sin(a),2.06+.18*sin(a))
            m.part = 'Shard'+str(i)
            pivots[m.part] = center
            for s in (-1,1):
                rod(center,(center[0],center[1],center[2]+s*.36),.197,mat,.012,6)
            rod((center[0],center[1],center[2]-.019),
                (center[0],center[1],center[2]+.019),.203,'gold',.203,6)
    return m,pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for kind,folder in [(12,'SpaceMage'),(13,'Elementalist')]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane',lambda: archmage(kind)[0])
        model,pivots = archmage(kind)
        if kind == 12:
            model.part = 'Gate'
            pivots['Gate'] = (0,0,0)
            for i in range(2):
                model.arc((0,0,.063),.9,.055,'crystal',i*tau/2+.18,tau/2-.36,12)
                model.arc((0,0,.067),.77,.038,'rune',i*tau/2+.39,tau/2-.78,10)
        for name,pivot in pivots.items():
            export_realm.reset()
            export_piece(model,name,[name],pivot,folder,f'ARC_U{kind}_',
                         model.sockets if name == 'Staff' else None)
        entry.update(Pivots=pivots,Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry,indent=2)+'\n',encoding='utf-8')
