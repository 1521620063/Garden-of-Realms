"""Original 8 x 6 m skidded workshop and winch pieces for EMR_U09."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import json
from math import cos, sin, tau, radians
import export_realm
from export_parts import export_piece, reset
from realm_geometry import Model

m = Model('EMR_B03')
box, rod = m.box, m.rod
m.part = 'Deck'
for x in (-3., 3.):
    box((x, 0, .13), (.46, 5.9, .26), 'bark', .11)
for i in range(11):
    # Two shortened boards leave a stair well beside the front lifting eye.
    inset = 1.16 if i in (3, 4) else 0.
    box((-3.6 + i*.72, inset/2, .36), (.70, 6.-inset, .23), 'wood' if i % 2 else 'bark', .05)
for side in (-1, 1):
    if side == -1:
        box((-2.90, -2.82, .57), (2.20, .32, .32), 'bark')
        box((1.82, -2.82, .57), (4.36, .32, .32), 'bark')
    else:
        box((0, 2.82, .57), (8., .32, .32), 'bark')
    for x in (-3.64, 3.64):
        box((x, side*2.67, .68), (.44, .48, .63), 'gold')
    rod((-.45, side*2.72, .62), (0, side*2.72, 1.36), .13, 'gold')
    rod((.45, side*2.72, .62), (0, side*2.72, 1.36), .13, 'gold')
    for x in (-2.6, 2.6):
        box((x, side*1.84, .88), (1.34, 1.16, .84), 'wood', .08)
        box((x, side*1.84, 1.26), (1.42, 1.23, .14), 'gold')
# Ironwood runners with curved noses, removable lashings and brass lifting eyes.
for side in (-1, 1):
    y = side*2.72
    for x in (-3., 3.):
        rod((x, side*2.55, .14), (x, side*2.87, .4), .112, 'gold', .081, 7)
    for j in range(12):
        a,b = tau*j/12,tau*(j+1)/12
        rod((.254*cos(a),y,1.36+.254*sin(a)),(.254*cos(b),y,1.36+.254*sin(b)),.076,'gold',n=7)
    for x in (-2.6,2.6):
        for u in (-.39,.39):
            box((x+u,side*1.84,1.322),(.1,1.244,.12),'earth')
            box((x+u,side*2.423,.92),(.1,.052,.78),'earth')
        rod((x-.37,side*2.46,1.02),(x+.37,side*2.46,1.02),.058,'horn',n=7)
m.part = 'Frame'
for x in (-3.25, 3.25):
    for y in (-2., 2.):
        rod((x, y, 0), (x, y, 2.53), .15, 'bark')
        rod((x, y, 2.48), (x, 0, 3.45), .13, 'wood')
    box((x, 0, 2.55), (.25, 4.45, .26), 'wood')
rod((-3.8, 0, 3.47), (3.8, 0, 3.47), .14, 'gold')
# Cross braces, pegged workbench, tool rack and a wooden bowl drying by the ladder.
for side in (-1,1):
    x = side*3.25
    for y in (-2.,2.):
        rod((x,y,1.65),(x-side*.86,y,2.52),.092,'wood',n=7)
        for j in range(3):
            rod((x,y,2.16+j*.091),(x,y,2.24+j*.091),.181,'horn',n=8)
    rod((x,-2.,2.36),(x,2.,2.36),.067,'earth',n=6)
    for i in range(7):
        a=i*tau/7
        m.ball((x+side*.175,.394*cos(a),2.912+.394*sin(a)),(.056,.219,.095),
               'bud' if i%2 else 'leaf',rot=(a+.38,0,0),detail=1)
    rod((x,0,2.91),(x+side*.24,0,2.91),.161,'amber',n=9)
box((.12,1.68,1.05),(3.31,.86,.165),'wood')
for x in (-1.26,1.44):
    box((x,1.68,.56),(.173,.72,1.03),'bark')
for i in range(5):
    x = -1.07 + i*.57
    rod((x,1.83,1.139),(x+.22,1.75,1.84),.047,'wood',n=7)
    box((x+.22,1.75,1.84),(.391,.135,.182),'steel')
rod((1.21,-2.03,2.39),(3.25,-2.03,2.45),.032,'horn',n=6)
rod((1.21,-2.03,2.39),(1.21,-2.03,1.82),.03,'horn',n=6)
rod((1.21,-2.03,1.62),(1.21,-2.03,1.81),.132,'wood',.279,10)
m.arc((1.21,-2.03,1.81),.27,.035,'gold',segments=10)
m.part = 'Canvas'
for i in range(7):
    x = (i-3)*1.04
    for sign in (-1, 1):
        box((x, 1.18*sign, 3.05), (1.06, 2.75, .16), 'leaf' if i in (0, 6) else 'white',
            .06, rot=(-sign*.435, 0, 0))
        if i in (1, 5):
            rod((x, sign*.029, 3.711), (x, sign*2.46, 2.584), .056, 'mint', n=7)
        rod((x-.52,sign*2.47,2.54),(x+.52,sign*2.47,2.54),.069,'gold',n=7)
        box((x, sign*2.42, 2.36), (1.03, .21, .36), 'moss', .06, taper=.8)
for x in (-3.24, 3.24):
    for sign in (-1, 1):
        rod((x, sign*2.55, 2.62), (x, 0, 3.81), .075, 'gold')
m.part = 'Ladder'
for x in (-.58, .58):
    box((x, -.55, 0), (.14, 1.10, .14), 'bark')
for i in range(4):
    box((0, -.15-.28*i, 0), (1.32, .16, .12), 'wood')
# Pleats and stitched edging hang from a fixed lintel. The lowest hem winds onto its own spindle.
m.part = 'Curtain'
for i in range(7):
    x = (i-3)*.24
    y = .046 if i%2 else 0.
    box((x, y, -.99), (.256, .104, 1.98), 'leaf' if i in (0, 6) else 'white', .035)
    box((x, y-.06, -1.82), (.245, .032, .107), 'gold')
for side in (-1, 1):
    rod((0,-.082,-1.39), (side*.49,-.082,-.88), .047, 'mint', n=6)
m.part = 'Hem'
rod((-.91,0,0), (.91,0,0), .124, 'bud', n=10)
for x in (-.82, .82):
    rod((x-.061,0,0), (x+.061,0,0), .154, 'gold', n=10)
m.part = 'Tie'
for sign in (-1, 1):
    rod((0,sign*2.45,2.53), (0,sign*2.83,.25), .047, 'horn', n=7)
m.part = 'Roll'
rod((-3.48, 0, 0), (3.48, 0, 0), .52, 'bud')
for x in (-2.8, -1.2, 1.2, 2.8):
    rod((x-.11, 0, 0), (x+.11, 0, 0), .56, 'gold')
m.part = 'Rope'
rod((0, 0, 0), (0, 0, 1), .047, 'gold')
# FBX conversion reverses Blender Y in Unreal.
anchors = {'Exit': (0, -5.5, 0), 'Lift_L': (0, 2.72, 1.36), 'Lift_R': (0, -2.72, 1.36)}
def deployed():
    # Retain the Fold() local origins and omit the winch lines and packed roll.
    import copy
    from mathutils import Matrix, Vector
    model = copy.deepcopy(m)
    model.key = 'EMR_B03_Mesh'
    model.sockets = anchors
    model.colliders = [((0,0,1.31),(7.9,5.93,2.62))]
    for transient in ('Rope','Roll','Hem'):
        del model.parts[transient]
    for name in ('Frame','Canvas'):
        for vertex in model.parts[name][0]:
            vertex.z += 45
    model.parts['Front'] = copy.deepcopy(model.parts['Curtain'])
    for vertex in model.parts['Front'][0]:
        vertex.xyz = Matrix.Rotation(radians(-90), 3, 'Z') @ vertex + Vector((-335,0,252))
    for vertex in model.parts['Curtain'][0]:
        vertex += Vector((-108,-222,252))
    ties = model.parts.pop('Tie')
    for side in (-1,1):
        model.parts['Tie' + str(side)] = copy.deepcopy(ties)
        for vertex in model.parts['Tie' + str(side)][0]:
            vertex += Vector((side*347,0,45))
    for vertex in model.parts['Ladder'][0]:
        vertex.xyz = Matrix.Rotation(radians(20), 3, 'X') @ vertex + Vector((-108,-185,46))
    return model


def export():
    folder = export_realm.OUT/'Workshop'
    if '--deck-only' not in sys.argv:
        folder.mkdir(exist_ok=True)
        export_realm.OUT = folder
        entry = export_realm.export('Civilizations/Emerald', deployed)
        entry['MovingParts'] = list(m.parts)
        (folder/'Workshop.json').write_text(json.dumps(entry,indent=2)+'\n', encoding='utf-8')
    for name in m.parts:
        if '--deck-only' in sys.argv and name != 'Deck':
            continue
        reset()
        export_piece(m, name, [name], (0, 0, 0), 'Workshop', 'EMR_B03_',
                     sockets=anchors if name == 'Deck' else None)


if __name__ == '__main__':
    export()
