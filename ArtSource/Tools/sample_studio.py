"""Shared studio and view widths for the five silhouettes."""
import sys
from pathlib import Path
from math import radians,cos,sin
import bpy
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from export_realm import ENTRIES, reset, create, cm


def studio():
    reset()
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 8
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1920,1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.view_settings.view_transform = 'Standard'
    scene.world = bpy.data.worlds.new('Overcast')
    scene.world.use_nodes = True
    sky = scene.world.node_tree.nodes.get('Background')
    sky.inputs[0].default_value = (.64,.76,.87,1)
    sky.inputs[1].default_value = .69
    bpy.ops.object.light_add(type='SUN',location=(2000,-3000,4000))
    sun = bpy.context.object
    sun.rotation_euler = (radians(28),radians(24),radians(-24))
    sun.data.energy = 2.26
    sun.data.angle = .22
    bpy.ops.mesh.primitive_plane_add(size=50000,location=(0,0,-.5))
    floor = bpy.context.object
    mat = bpy.data.materials.new('Neutral')
    mat.use_nodes = True
    mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value = (.32,.38,.39,1)
    floor.data.materials.append(mat)
    bpy.ops.object.camera_add()
    scene.camera = bpy.context.object
    scene.camera.data.type = 'ORTHO'
    scene.camera.data.clip_end = 70000
    return scene


def camera(scene,width,point=(.15,0,3.25),pitch=55,yaw=0):
    aim = Vector(point)
    distance = Vector((cos(radians(yaw)),sin(radians(yaw)),0))*cos(radians(pitch))
    distance.z = sin(radians(pitch))
    scene.camera.location = cm(aim+distance*260)
    scene.camera.rotation_euler = (-distance).to_track_quat('-Z','Y').to_euler()
    scene.camera.data.ortho_scale = width*100


def render(scene,out):
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)


def group(scene):
    for (_,build),(x,y,ang) in zip(ENTRIES,[(5.5,-18.5,-33),(5.9,-10.15,0),(-5.,-15.6,-29),(-3.45,-.59,-18),(0.,14.,0)]):
        model = build()
        for obj in create(model):
            if not obj.parent:
                obj.location = cm((x,y,0))
                obj.rotation_euler.z = radians(ang)


if __name__=='__main__':
    out = Path(sys.argv[sys.argv.index('--')+1])
    scene = studio()
    group(scene)
    for width in (45,100,180):
        camera(scene,width)
        render(scene,out/f'M06-{width}.png')
