"""Original 8 x 6 m skidded workshop and winch pieces for EMR_U09."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_parts import export_piece, reset
from realm_geometry import Model

reset()
m = Model('EMR_B03')
box, rod = m.box, m.rod
m.part = 'Deck'
for x in (-3., 3.):
    box((x, 0, .13), (.46, 5.9, .26), 'bark', .11)
for i in range(11):
    box((-3.6 + i*.72, 0, .36), (.70, 6., .23), 'wood' if i % 2 else 'bark', .05)
for side in (-1, 1):
    box((0, side*2.82, .57), (8., .32, .32), 'bark')
    for x in (-3.64, 3.64):
        box((x, side*2.67, .68), (.44, .48, .63), 'gold')
    rod((-.45, side*2.72, .62), (0, side*2.72, 1.36), .13, 'gold')
    rod((.45, side*2.72, .62), (0, side*2.72, 1.36), .13, 'gold')
    for x in (-2.6, 2.6):
        box((x, side*1.84, .88), (1.34, 1.16, .84), 'wood', .08)
        box((x, side*1.84, 1.26), (1.42, 1.23, .14), 'gold')
m.part = 'Frame'
for x in (-3.25, 3.25):
    for y in (-2., 2.):
        rod((x, y, 0), (x, y, 2.53), .15, 'bark')
        rod((x, y, 2.48), (x, 0, 3.45), .13, 'wood')
    box((x, 0, 2.55), (.25, 4.45, .26), 'wood')
rod((-3.8, 0, 3.47), (3.8, 0, 3.47), .14, 'gold')
m.part = 'Canvas'
for i in range(7):
    x = (i-3)*1.04
    for sign in (-1, 1):
        box((x, 1.18*sign, 3.05), (1.06, 2.75, .16), 'leaf' if i % 2 else 'bud',
            .06, rot=(-sign*.435, 0, 0))
        box((x, sign*2.42, 2.36), (1.03, .21, .36), 'moss', .06, taper=.8)
for x in (-3.24, 3.24):
    for sign in (-1, 1):
        rod((x, sign*2.55, 2.62), (x, 0, 3.81), .075, 'gold')
m.part = 'Ladder'
for x in (-.76, .76):
    box((x, .56, 0), (.16, 1.18, .16), 'bark')
for i in range(4):
    box((0, .15+.28*i, 0), (1.72, .16, .12), 'wood')
m.part = 'Roll'
rod((-3.48, 0, 0), (3.48, 0, 0), .52, 'bud')
for x in (-2.8, -1.2, 1.2, 2.8):
    rod((x-.11, 0, 0), (x+.11, 0, 0), .56, 'gold')
m.part = 'Rope'
rod((0, 0, 0), (0, 0, 1), .047, 'gold')
# FBX conversion reverses Blender Y in Unreal.
anchors = {'Exit': (0, -5.5, 0), 'Lift_L': (0, 2.72, 1.36), 'Lift_R': (0, -2.72, 1.36)}
for name in m.parts:
    if '--deck-only' in sys.argv and name != 'Deck':
        continue
    export_piece(m, name, [name], (0, 0, 0), 'Workshop', 'EMR_B03_',
                 sockets=anchors if name == 'Deck' else None)
