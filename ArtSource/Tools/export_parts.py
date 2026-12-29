"""Export moving pieces from the same M06 geometry in a background Blender."""
from pathlib import Path
import sys
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_realm import OUT, cm, reset


def export_piece(model, name, pieces, pivot, folder='Hauler', prefix='FED_U01_'):
    key = prefix + name
    obj = model.make_object(key, pieces)
    for v in obj.data.vertices:
        v.co -= cm(pivot)
    obj.data.update()
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = OUT / folder
    path.mkdir(exist_ok=True)
    result = bpy.ops.export_scene.fbx(filepath=str(path / (key + '.fbx')), use_selection=True,
        global_scale=1, apply_unit_scale=True, axis_forward='Y', axis_up='Z',
        use_mesh_modifiers=True, mesh_smooth_type='FACE', add_leaf_bones=False,
        use_triangles=True, bake_anim=False, path_mode='STRIP')
    assert result == {'FINISHED'}
    print('GARDEN', key, 'pivot m', pivot, 'triangles', len(obj.data.loop_triangles))
