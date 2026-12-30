"""Arcane infantry, +X forward. Export common limbs once and keep individual weapon sockets."""
import json
from math import pi, cos, sin, tau
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mathutils import Vector
import export_realm
from export_parts import export_piece
from export_collector import EXTRA
from realm_geometry import Model, prism

ROLES = {3: 'Apprentice', 4: 'FrostMage', 5: 'StarMage'}
COMMON = dict(Body=(0, 0, .98), Hem=(-.1, 0, 1.08), Thigh=(0, -.17, .98), Boot=(.04, -.17, .52),
              Arm=(0, -.32, 1.57), Cuff=(.13, -.48, 1.22), Palm=(.51, -.48, 1.22))
HEAD = (.03, 0, 1.7)
DIRECTIONS = {3: (.77, -.15, .62), 4: (.64, .48, .6), 5: (.20, .44, .875)}
LENGTH = {3: .96, 4: 2.08, 5: 2.28}


def scholar(kind):
    m = Model(f'ARC_U0{kind}_Mesh')
    m.colliders = [((0, 0, 1.03), (.70, .91, 2.06))]
    box, ball, rod = m.box, m.ball, m.rod
    base = Vector((.51, -.48, 1.22) if kind == 3 else (.28, -.38, 1.13))
    axis = Vector(DIRECTIONS[kind]).normalized()

    def at(t):
        return tuple(base + t * axis)

    m.sockets = dict(StaffTip=at(LENGTH[kind]), Grip=at(0))
    if kind != 3:
        m.sockets['Support'] = at(.63)
    pivots = dict(Head=HEAD, Staff=at(0))
    if kind == 3:
        pivots.update(COMMON)
    m.part = 'Body'
    rod((0, 0, .94), (0, 0, 1.57), .207, 'indigo', .315, 10)
    rod((0, 0, 1.50), (0, 0, 1.74), .27, 'earth', .19)
    rod((0, 0, 1.04), (0, 0, 1.14), .268, 'hide', .245)
    box((.25, 0, 1.09), (.06, .17, .135), 'gold', .02)
    for side in (-1, 1):
        ball((-.02, .278*side, 1.55), (.30, .265, .173), 'white', (.32*side, 0, 0))
        rod((.15, .18*side, 1.67), (.28, 0, 1.37), .047, 'gold', .025, 7)
        rod((.20, .38*side, 1.44), (.19, .32*side, 1.62), .067, 'lamp', .084)
    rod((-.17, 0, 1.41), (-.17, 0, 1.64), .322, 'white', .219, 12)
    rod((-.20, 0, 1.42), (-.20, 0, 1.49), .322, 'lamp', .31, 12)
    ball((.29, 0, 1.38), (.073, .084, .12), 'rune', detail=1)
    m.part = 'Hem'
    # Open front panels clear the rising knees, with an ivory lining and brass piping.
    for i in range(10):
        a = (i+1.5)*tau/12
        low = .43 + .27*cos(a)
        def cloth(z, r, t):
            return (r*cos(t)-.11*(1.09-z), r*sin(t), z)
        for h, mat in ((0, 'gold'), (.045, 'indigo')):
            top = low+.045 if h == 0 else 1.09
            outer = .51 if h == 0 else .265
            pts = [cloth(z, r+d, a+o) for z, r in ((low+h, .51), (top, outer))
                   for d, o in ((0, -.267), (.048, -.267), (.048, .267), (0, .267))]
            m.add(pts, prism(4, 2), mat)
    m.part = 'Head'
    ball((.064, 0, 1.85), (.184, .176, .215), 'horn')
    ball((-.004, 0, 1.94), (.219, .218, .197), 'earth')
    for s in (-1, 1):
        ball((.219, s*.075, 1.87), (.022, .029, .026), 'graphite', detail=1)
        rod((.06, s*.162, 1.98), (-.11, s*.21, 1.58), .088, 'earth', .03)
    if kind == 3:
        rod((0, 0, 2.0), (0, 0, 2.055), .56, 'gold', .555, 20)
        rod((0, 0, 2.045), (0, 0, 2.12), .573, 'indigo', .365, 20)
        rod((0, 0, 2.10), (-.03, 0, 2.22), .31, 'indigo', .16, 12)
        m.arc((0, 0, 2.109), .407, .016, 'gold', segments=16)
        rod((0, -.51, 2.06), (0, -.54, 1.83), .018, 'gold')
        rod((0, -.54, 1.84), (0, -.54, 1.71), .038, 'rune', .064)
    elif kind == 4:
        for s in (-1, 1):
            rod((-.06, s*.116, 1.91), (-.28, s*.25, 2.18), .13, 'graphite', .012, 6)
        rod((.14, 0, 2.0), (-.16, 0, 2.19), .114, 'earth', .04, 6)
    else:
        box((-.048, 0, 2.05), (.46, .46, .15), 'indigo', .04, (0, .33, pi/4))
        box((-.048, 0, 2.12), (.48, .48, .045), 'gold', .015, (0, .33, pi/4))
        rod((-.13, 0, 2.08), (-.31, 0, 2.48), .16, 'indigo', .035, 8)
        ball((-.31, 0, 2.48), (.065,)*3, 'amber')
    for s in (-1, 1):
        suffix = '' if s == -1 else 'Other'
        m.part = 'Thigh'+suffix
        rod((0, s*.17, .98), (.04, s*.17, .52), .144, 'graphite', .12)
        m.part = 'Boot'+suffix
        rod((.04, s*.17, .55), (0, s*.17, .1), .138, 'earth', .10)
        rod((.036, s*.17, .49), (.033, s*.17, .43), .143, 'gold', .14)
        box((.079, s*.17, .09), (.384, .245, .18), 'hide', .05, taper=.89)
        m.part = 'Arm'+suffix
        shoulder = (0, s*.32, 1.57)
        elbow = Vector((.13, s*.48, 1.22))
        hand = Vector((.51, s*.48, 1.22)) if kind == 3 else Vector(at(0 if s < 0 else .63))
        rod(shoulder, elbow, .149, 'indigo', .131)
        ball(elbow, (.13,)*3, 'indigo')
        m.part = 'Cuff'+suffix
        rod(elbow, elbow.lerp(hand,.85), .117, 'indigo', .186)
        rod(elbow.lerp(hand,.72), elbow.lerp(hand,.85), .186, 'gold', .193)
        rod(elbow.lerp(hand,.83), elbow.lerp(hand,.9), .18, 'white', .139)
        m.part = 'Palm'+suffix
        ball(hand, (.113, .081, .087), 'hide')
        ball(hand + Vector((.04, -.045*s, .052)), (.079, .053, .049), 'horn')
    m.part = 'Staff'
    bottom = -.21 if kind == 3 else -1.10
    neck = {3: .71, 4: 1.17, 5: 1.57}[kind]
    rod(at(bottom), at(neck), .049, 'earth', .059, 9)
    rod(at(bottom-.066), at(bottom+.08), .024, 'gold', .096, 7)
    for t in (-.12, .13, neck-.23, neck-.10):
        rod(at(t), at(t+.06), .074, 'gold', .08, 8)
    rod(at(neck-.08), at(neck), .084, 'gold', .124, 7)
    if kind == 3:
        rod(at(neck), at(.83), .082, 'rune', .115, 6)
        rod(at(.83), at(.96), .115, 'crystal', .007, 6)
        m.part = 'Drop'
        pivots['Drop'] = (.51, .48, 1.53)
        ball(pivots['Drop'], (.115, .115, .128), 'crystal')
        rod((.51, .48, 1.56), (.51, .48, 1.79), .116, 'crystal', .008, 8)
    elif kind == 4:
        rod(at(1.16), at(1.50), .09, 'rune', .34, 6)
        rod(at(1.50), at(2.08), .34, 'crystal', .006, 6)
        rod(at(1.46), at(1.53), .346, 'white', .344, 6)
        for side in (-1, 1):
            rod(at(1.08), Vector(at(1.54))+Vector((-.29*side, 0, .31*side)), .092, 'gold', .015, 5)
    else:
        for name, side in (('ForkL', 1), ('ForkR', -1)):
            m.part = name
            pivots[name] = at(neck)
            def tine(t, offset):
                return Vector(at(t))+side*offset*Vector((0, axis.z, -axis.y)).normalized()
            for a,b,r in ((tine(neck,0),tine(1.81,.30),.093),
                          (tine(1.81,.30),tine(2.09,.34),.083),
                          (tine(2.09,.34),tine(2.28,.245),.068)):
                rod(a,b,r,'gold',r*.79,8)
            ball(tine(2.28,.245), (.082,)*3, 'rune')
    return m, pivots


if __name__ == '__main__':
    root = export_realm.OUT
    for kind, folder in ROLES.items():
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Arcane', lambda: scholar(kind)[0])
        model, pivots = scholar(kind)
        for name, pivot in pivots.items():
            export_realm.reset()
            export_piece(model, name, [name], pivot, folder, f'ARC_U0{kind}_',
                         model.sockets if name == 'Staff' else None)
        entry.update(Pivots=pivots, Palette=EXTRA)
        (export_realm.OUT/(folder+'.json')).write_text(json.dumps(entry, indent=2)+'\n', encoding='utf-8')
