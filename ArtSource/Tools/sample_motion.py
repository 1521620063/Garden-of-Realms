"""M06 staged mechanical checks. Run in a new Blender background process after -- <output>."""
import sys
from pathlib import Path
from math import sin,cos,pi,radians
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
from sample_studio import studio, camera, create, cm, ENTRIES
from realm_geometry import Model


def ease(t,a,b):
    x = max(0,min(1,(t-a)/(b-a)))
    return x*x*(3-2*x)


def pivot(p,angle,axis):
    return Matrix.Translation(cm(p)) @ Matrix.Rotation(angle,4,axis) @ Matrix.Translation(-cm(p))


def add(obj):
    return obj.make_object(obj.key,obj.parts)


def prepare(scene):
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.render.resolution_x,scene.render.resolution_y = 1280,720
    scene.view_settings.exposure = .85
    scene.display.render_aa = '8'
    style = scene.display.shading
    style.light = 'STUDIO'
    style.color_type = 'MATERIAL'
    style.show_cavity = True
    style.cavity_type = 'BOTH'
    style.show_shadows = True
    style.show_specular_highlight = True
    style.show_object_outline = False
    for obj in scene.objects:
        if obj.type=='MESH':
            obj.data.materials[0].diffuse_color = (.36,.43,.43,1)


def truck(scene,parts):
    camera(scene,13.,(-.34,0,1.12),38,-65)
    ore = Model('Ore')
    for i in range(4):
        for j in range(4):
            x,y = -1.69+.48*i,-.72+.48*j
            ore.ball((x,y,2.21),(.36,.35,.32+.28*(i in (1,2) and j in (1,2))),'mint',detail=1)
    cargo = add(ore)
    ramp = Model('Ramp')
    ramp.box((-3,0,.23),(3.95,3.,.22),'slate',.04,(0,.137,0))
    ramp.box((1,3.28,.46),(4,2.7,.92),'steel')
    for s in (-1,1):
        ramp.box((1+s*1.92,3.28,.78),(.11,2.65,1.41),'orange')
    add(ramp)

    def tick(t):
        x = -3.75+2.72*ease(t,0,.32)+3.08*ease(t,.38,.62)
        load = ease(t,.29,.39)-ease(t,.81,.86)
        brake = sin(pi*ease(t,.54,.67))
        roll = -1.12*ease(t,.67,.84)+1.12*ease(t,.87,1)
        def road(pos):
            return min(.58,max(0.,(-1-pos)*.138))
        h1,h2 = road(x-1.56),road(x+1.48)
        root = Matrix.Translation(cm((x,0,(h1+h2)*.5-.095*load))) @ Matrix.Rotation((h1-h2)/3.04+.073*brake,4,'Y')
        tilt = pivot((-.96,1.,1.34),roll,'X')
        for k,o in parts.items():
            if k.startswith(('Axle','Wheel')):
                axle = (1.48,-.4,-1.56)[int(k[4] if k.startswith('Axle') else k[5])]
                o.matrix_world = Matrix.Translation(cm((x,0,road(x+axle))))
                if k.startswith('Wheel'):
                    o.matrix_world @= pivot((axle,0,.54), (x+3.75)/.54,'Y')
            else:
                o.matrix_world = root @ (tilt if k=='Hopper' else Matrix.Identity(4))
        cargo.hide_render = t<.33
        if t < .78:
            cargo.matrix_world = root @ tilt
        else:
            u = ease(t,.78,.86)
            target = Matrix.Translation(cm((1.,3.25,1.41)))
            start = root @ pivot((-.96,1.,1.34),-1.12*ease(.78,.67,.84),'X') @ Matrix.Translation(cm((-.96,0,2.21)))
            cargo.matrix_world = start.lerp(target,u) @ Matrix.Translation(cm((.96,0,-2.21)))
    return tick


def works(scene,parts):
    camera(scene,21.,(.1,0,3.1),37,-39)
    d = Model('Drone')
    d.box((0,0,0),(1.66,1.21,.72),'ceramic',.17)
    for s in (-1,1):
        d.rod((0,.88*s,-.13),(0,.88*s,.13),.56,'steel')
        d.arc((0,.88*s,.15),.41,.061,'lamp')
    drone = add(d)
    gate = Model('Stopped')
    for i in range(8):
        gate.box((5.18,-1.76+i*.5,1.05),(.24,.48,.47),'orange' if i%2 else 'graphite')
    barrier = add(gate)
    def tick(t):
        move = ease(t,.14,.56)
        lift = ease(t,0,.14)-ease(t,.56,.7)
        crane = parts['Gantry']
        crane.location = cm((-2.21*move,0,.71*lift))
        crane.scale.y = .84+.28*move
        open_amt = ease(t,.09,.24)-ease(t,.44,.55)
        for s in (-1,1):
            parts[f'Hatch_{s}'].location.y = 151*open_amt*s
        drone.hide_render = t<.23
        drone.location = cm((-3.03+5.25*ease(t,.44,.67),4.31*ease(t,.46,.7),4.1+3.3*ease(t,.23,.5)))
        bpy.data.materials['lamp'].diffuse_color = (.01,.04,.06,1) if t>.73 else (.16,.78,.94,1)
        barrier.hide_render = t<.86
    return tick


def tent():
    w = Model('Workshop')
    w.box((0,0,.16),(8.,6.,.32),'wood',.1)
    for x in (-3.33,0,3.33):
        for s in (-1,1):
            w.rod((x,s*2.49,.17),(x,s*2.49,2.04),.14,'bark')
            w.rod((x,s*2.49,2.04),(x,0,3.62),.15,'gold')
            w.rod((x,s*2.49,1.83),(x,s*2.49,2.25),.24,'gold')
    for s in (-1,1):
        w.box((0,s*1.42,2.87),(7.92,3.43,.16),'leaf',.055,(-s*.55,0,0))
        w.box((0,s*2.88,1.79),(7.92,.12,.47),'gold')
    w.rod((-4.,0,3.7),(4.,0,3.7),.13,'bark')
    return add(w)


def convoy(scene,parts):
    camera(scene,26.,(0,0,3.91),27,-25)
    arm = parts['Armature']
    arm.location.y = -400
    # Attach the load to the same socket used by the rig.
    line = Model('Tackle')
    line.rod((0,0,0),(0,0,1),.037,'gold',n=6)
    cables = [add(line),add(line)]
    shop = tent()
    stamp = Model('Plot')
    for s in (-1,1):
        stamp.box((s*3.95,4.52,.077),(.1,6.1,.14),'signal')
        stamp.box((0,4.52+s*2.99,.077),(8.,.1,.14),'signal')
    plot = add(stamp)
    def tick(t):
        fold = ease(t,.06,.16)-ease(t,.89,.99)
        raise_up = ease(t,.16,.28)-ease(t,.77,.89)
        cross = ease(t,.28,.42)-ease(t,.64,.77)
        seat = ease(t,.42,.48)-ease(t,.6,.64)
        knee = ease(t,.29,.42)-ease(t,.5,.57)+ease(t,.57,.63)-ease(t,.72,.78)
        shop.scale = (1-.46*fold,1-.52*fold,1-.57*fold)
        shop.location = cm((-.56*cross,4.52-8.52*cross,6.17*raise_up-1.30*seat-.46*knee*seat))
        arm.pose.bones['Body'].location.z = -46*knee
        bpy.context.view_layer.update()
        for s,cable in zip((-1,1),cables):
            p = arm.matrix_world @ arm.pose.bones['Winch_L' if s>0 else 'Winch_R'].head
            q = shop.location + cm((0,2.49*s*shop.scale.y,2.25*shop.scale.z))
            cable.hide_render = t<.14 or t>.90
            cable.location = p
            cable.rotation_euler = (q-p).to_track_quat('Z','Y').to_euler()
            cable.scale.z = (q-p).length/100
        for leg in ('Fore_L','Fore_R','Hind_L','Hind_R'):
            bone = arm.pose.bones[leg]
            bone.rotation_mode='XYZ'
            bone.rotation_euler.x = .24*knee
            shin = arm.pose.bones[leg+'Shin']
            shin.rotation_mode='XYZ'
            shin.rotation_euler.x = -.48*knee
        plot.hide_render = not .49<t<.74
        bpy.data.materials['signal'].diffuse_color = (.78,.04,.015,1) if t<.60 else (.15,.72,.34,1)
    return tick


def hall(scene,parts):
    camera(scene,29.,(0,0,3.65),40,-18)
    base = Matrix.Translation(cm((0,-4,0)))
    shop = tent()
    shop.location = cm((0,6,0))
    for slot in shop.material_slots:
        slot.material = slot.material.copy()
    for o in parts.values():
        o.matrix_world = base
    def tick(t):
        hit = ease(t,.19,.23)-ease(t,.23,.29)
        loss = ease(t,.43,.91)
        for k,o in parts.items():
            if k.startswith('Crown'):
                i = int(k[-1])
                o.matrix_world = base @ pivot((-2,0,2.6),(-1)**i*(hit*.07+loss*.16),'X')
                o.location.z -= 85*loss
            if k.startswith('Seat'):
                o.location.z = -65*ease(t,.5+.04*int(k[-1]),.65+.04*int(k[-1]))
        parts['Beacon'].hide_render = t>.82
        for mat in ['bud','leaf','amber']:
            if mat in bpy.data.materials:
                bpy.data.materials[mat].diffuse_color = tuple(c*(1-.83*loss) for c in originals[mat][:3])+(1.,)
    originals = {mat.name:tuple(mat.diffuse_color) for mat in bpy.data.materials}
    return tick


def crossing(scene,parts):
    camera(scene,30.,(0,0,4.85),24,-17)
    units = []
    for level in (0,1):
        for i in range(10):
            piece = Model(f'Pawn_{level}_{i}')
            piece.rod((0,0,0),(0,0,.19),.53,'steel' if level else 'bark')
            piece.rod((0,0,.19),(0,0,1.12),.34,'lamp' if level else 'orange',.43)
            piece.ball((0,0,1.36),(.32,.31,.33),'ceramic')
            units.append(add(piece))
    mark = Model('Pick')
    mark.arc((0,0,.08),1.3,.095,'gold')
    mark.rod((0,0,.1),(0,0,3.1),.043,'gold')
    ray = add(mark)
    fire = Model('Impact')
    for i in range(9):
        a = i*pi*2/9
        fire.rod((0,0,0),(1.1*cos(a),1.1*sin(a),1.85),.18,'signal',.03)
    flash = add(fire)
    def tick(t):
        march = ease(t,.03,.48)
        for i,u in enumerate(units):
            along = -5.+2.15*((i%10)//2)+1.4*march
            side = 1.38*((i%2)*2-1)
            u.location = cm((along,side,.15) if i<10 else (side,along,8.21))
        below = .43<t<.66
        ray.location = units[5 if below else 15].location
        flash.hide_render = not .72<t<.87
        flash.location = units[15].location
        flash.scale = (1.,1.,.7+sin(pi*ease(t,.72,.87)))
        for key in ('Arch','Deck'):
            parts[key].hide_render = below
        for u in units[10:]:
            u.hide_render = below
    return tick


if __name__=='__main__':
    args = sys.argv[sys.argv.index('--')+1:]
    out = Path(args[0])/'M06-motion'
    out.mkdir(exist_ok=True)
    sample = 'proof' in args
    for i,((_,build),setup) in enumerate(zip(ENTRIES,(truck,works,convoy,hall,crossing))):
        scene = studio()
        prepare(scene)
        parts = {o.name:o for o in create(build(),True)}
        tick = setup(scene,parts)
        for frame in ([10,32,45,55] if sample else range(60)):
            tick(frame/59.)
            bpy.context.view_layer.update()
            scene.render.filepath = str(out/f'{i}_{frame:03d}.png')
            bpy.ops.render.render(write_still=True)
