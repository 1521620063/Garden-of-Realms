"""Run with blender --background --factory-startup --python-exit-code 1 --python ArtSource/Tools/export_realm.py"""
from pathlib import Path
import json
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from realm_federation import hauler, factory
from realm_emerald import carrier, council
from realm_bay import bridge
from realm_geometry import PALETTE

OUT = HERE.parent/'Samples'
ENTRIES = [('Civilizations/Federation',hauler),('Civilizations/Federation',factory),
           ('Civilizations/Emerald',carrier),('Civilizations/Emerald',council),('Environment/Bay',bridge)]


def cm(pos):
    return Vector(pos)*100


def rig_model(m, obj):
    data = bpy.data.armatures.new(m.key+'_Rig')
    rig = bpy.data.objects.new('Armature',data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    for key,(a,b,parent) in m.bones.items():
        bone = data.edit_bones.new(key)
        bone.head,bone.tail = cm(a),cm(b)
        if parent:
            bone.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    obj.parent = rig
    obj.modifiers.new('Skin','ARMATURE').object = rig
    return rig


def create(m, split=False):
    if m.bones:
        obj = m.make_object(m.key,m.parts)
        return [obj,rig_model(m,obj)]
    if split:
        return [m.make_object(part,[part]) for part in m.parts]
    return [m.make_object(m.key,m.parts)]


def helper_objects(m):
    if m.bones:
        return []
    objs = []
    for i,(center,extents) in enumerate(m.colliders):
        bpy.ops.mesh.primitive_cube_add(size=1,location=cm(center))
        proxy = bpy.context.object
        proxy.name = f'UCX_{m.key}_{i:02d}'
        proxy.scale = cm(extents)
        bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
        proxy.display_type = 'WIRE'
        objs.append(proxy)
    for name,p in m.sockets.items():
        anchor = bpy.data.objects.new(f'SOCKET_{name}',None)
        bpy.context.collection.objects.link(anchor)
        anchor.location = cm(p)
        anchor.empty_display_size = 30
        objs.append(anchor)
    return objs


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = .01
    bpy.context.preferences.filepaths.save_version = 0


def export(folder,build):
    reset()
    model = build()
    key = model.key
    sources = create(model,True)
    helpers = helper_objects(model)
    bpy.context.view_layer.update()
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/(key+'.blend')),compress=True)
    if not model.bones:
        sources = create(model)
    obj = sources[0]
    bpy.context.view_layer.update()
    size = list(obj.dimensions)
    bottom = min(v.co.z for v in obj.data.vertices)
    assert abs(bottom)<5 and all(v>100 for v in size), (key,bottom,size)
    assert not model.bones or all(len(v.groups)==1 for v in obj.data.vertices)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = obj
    for part in sources+helpers:
        part.select_set(True)
    result = bpy.ops.export_scene.fbx(filepath=str(OUT/(key+'.fbx')),use_selection=True,
        global_scale=1,apply_unit_scale=True,axis_forward='Y',axis_up='Z',
        use_mesh_modifiers=True,mesh_smooth_type='FACE',add_leaf_bones=False,
        use_triangles=True,bake_anim=False,path_mode='STRIP')
    assert result == {'FINISHED'}
    print('GARDEN',key,'cm',size,'triangles',len(obj.data.loop_triangles))
    return dict(MeshKey=key,Source=key+'.blend',Folder=folder,Scale=100,Forward='+X',Up='+Z',
                Pivot='ground center',Socket=model.sockets,Collision=model.colliders,
                Bones=list(model.bones),SizeCm=[round(v,2) for v in size],
                Triangles=len(obj.data.loop_triangles),LOD=[1.,.52,.23],
                License='Original Garden of Realms project geometry')


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    entries = [export(folder,build) for folder,build in ENTRIES]
    (OUT/'Samples.json').write_text(json.dumps(dict(Palette=PALETTE,Meshes=entries),
        ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
