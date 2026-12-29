"""Export moving pieces from the same M06 geometry in a background Blender."""
from pathlib import Path
import sys
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_realm import OUT, cm, reset, hauler
from realm_geometry import Model


def export_piece(model, name, pieces, pivot):
    key = 'FED_U01_' + name
    obj = model.make_object(key, pieces)
    for v in obj.data.vertices:
        v.co -= cm(pivot)
    obj.data.update()
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = OUT / 'Hauler'
    path.mkdir(exist_ok=True)
    result = bpy.ops.export_scene.fbx(filepath=str(path / (key + '.fbx')), use_selection=True,
        global_scale=1, apply_unit_scale=True, axis_forward='Y', axis_up='Z',
        use_mesh_modifiers=True, mesh_smooth_type='FACE', add_leaf_bones=False,
        use_triangles=True, bake_anim=False, path_mode='STRIP')
    assert result == {'FINISHED'}
    print('GARDEN', key, 'pivot m', pivot, 'triangles', len(obj.data.loop_triangles))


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
