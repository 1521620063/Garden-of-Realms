"""Export the FED_U01 moving parts."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_parts import export_piece, reset
from realm_federation import hauler
from realm_geometry import Model


reset()
m = hauler()
export_piece(m, 'Chassis', ['Body', 'Axle0', 'Axle1', 'Axle2'], (0, 0, 0))
export_piece(m, 'Arm', ['Arm'], (.25, -.78, 1.27))
export_piece(m, 'Wheel', ['Wheel0_1'], (1.48, 1.06, .54))
export_piece(m, 'Hopper', ['Hopper'], (-.96, 0, 1.34))
ore = Model('Crystals')
for i in range(4):
    for j in range(4):
        ore.ball((-.72 + .48*i, -.72 + .48*j, .32),
                 (.35, .34, .32 + .28*(i in (1, 2) and j in (1, 2))), 'mint', detail=1)
export_piece(ore, 'Crystals', list(ore.parts), (0, 0, 0))
