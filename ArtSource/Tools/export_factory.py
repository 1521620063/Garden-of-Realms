"""BAY modular factory. Reuse the M06 shell and moving groups."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_parts import export_piece, reset
from realm_federation import factory
from realm_geometry import Model


def piece(model, name, group, pivot=(0, 0, 0)):
    export_piece(model, name, [group], pivot, 'Factory', 'FED_B07_')


reset()
m = factory()
piece(m, 'Shell', 'Body')
piece(m, 'Crane', 'Gantry', m.sockets['Crane'])
piece(m, 'Relay', 'Relay')
piece(m, 'HatchL', 'Hatch_1', (-3.03, .869, 4.09))
piece(m, 'HatchR', 'Hatch_-1', (-3.03, -.869, 4.09))

tool = Model('Tool')
for name, width, color in [('Light', .52, 'lamp'), ('Heavy', 1.45, 'amber')]:
    tool.part = name
    tool.box((0, 0, .45), (.55, 2*width+.36, .26), 'graphite')
    for side in (-1, 1):
        y = side*width
        tool.box((0, y, .61), (.47, .33, .15), color)
        tool.rod((0, y, .4), (0, y, -1.98), .10, 'steel')
        tool.box((0, y, -2.13), (.45, .26, .49), color)
        tool.box((0, y-side*.18, -2.38), (.44, .56, .16), 'orange')
    piece(tool, name, name)

gate = Model('Gate')
gate.box((0, 0, 0), (.25, 3.96, .53), 'signal')
for i in (-1.6, -.8, 0, .8, 1.6):
    gate.box((0, i, 0), (.29, .32, .56), 'white', rot=(.32, 0, 0))
piece(gate, 'Gate', 'Body')

drone = Model('Drone')
drone.box((0, 0, .15), (1.64, .98, .55), 'ceramic', .16, taper=.75)
drone.box((.51, 0, .38), (.55, .75, .29), 'glass', .08)
drone.box((.82, 0, .12), (.1, .46, .12), 'lamp')
for x in (-.73, .73):
    for y in (-.89, .89):
        drone.rod((0, 0, .08), (x, y, .17), .11, 'steel')
        drone.arc((x, y, .22), .42, .075, 'orange', segments=12)
        drone.rod((x-.34, y, .22), (x+.34, y, .22), .055, 'track')
        drone.rod((x, y, .1), (x, y, .31), .095, 'graphite')
piece(drone, 'Drone', 'Body')
