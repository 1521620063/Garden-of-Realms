"""Split the original Emerald council around the trunk and the council ring."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_parts import export_piece, reset
from realm_emerald import council

reset()
model = council()


def piece(key, groups, pivot=(0, 0, 0)):
    export_piece(model, key, groups, pivot, 'Council', 'EMR_B01_')


piece('Base', ['Body', 'Lodge1', 'Lodge-1'])
for i in range(5):
    name = f'Crown{i}'
    piece(name, [name], (-2.02, 0, 2.59))
for i in range(7):
    name = f'Seat{i}'
    piece(name, [name], (1.34, 0, 1.71))
piece('Beacon', ['Beacon'], (1.34, 0, 1.71))
