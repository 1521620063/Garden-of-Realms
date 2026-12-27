"""Deterministic metre-space parts for the Garden of Realms Blender samples."""
import math
from math import cos, sin, tau, pi

import bpy
import bmesh
from mathutils import Euler, Vector, Matrix

PALETTE = {
    'ceramic':'DCE5E8', 'steel':'42596B', 'graphite':'222D39', 'orange':'F48B35',
    'glass':'18536C', 'lamp':'64EBED', 'mint':'52CAAE', 'white':'F5F5E9',
    'bark':'8A5937', 'wood':'B87C41', 'leaf':'477548', 'bud':'84A64D',
    'moss':'305543', 'gold':'E8B451', 'amber':'FFDE8C', 'hide':'795342',
    'earth':'503B32', 'horn':'D8BB89', 'stone':'D7C6A7', 'slate':'526170',
    'track':'73868C', 'signal':'DC5240'
}


def linear(h):
    return [((int(h[i:i+2],16)/255 + .055)/1.055)**2.4 for i in (0,2,4)] + [1.]


def material(name):
    if name not in bpy.data.materials:
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        mat.diffuse_color = linear(PALETTE[name])
        mat.metallic = .45 if name in ('steel','gold','track','graphite') else 0
        mat.roughness = .27 if name in ('glass','lamp','ceramic') else .65
        bsdf = mat.node_tree.nodes.get('Principled BSDF')
        bsdf.inputs['Base Color'].default_value = mat.diffuse_color
        bsdf.inputs['Roughness'].default_value = mat.roughness
        bsdf.inputs['Metallic'].default_value = mat.metallic
        if name in ('lamp','amber'):
            bsdf.inputs['Emission Color'].default_value = mat.diffuse_color
            bsdf.inputs['Emission Strength'].default_value = .5
    return bpy.data.materials[name]


class Model:
    def __init__(self, key):
        self.key = key
        self.parts = {}
        self.sockets = {}
        self.colliders = []
        self.bones = {}
        self.part = 'Body'

    def add(self, verts, faces, mat, center=(0,0,0), rot=(0,0,0)):
        v, f, m = self.parts.setdefault(self.part, ([], [], []))
        start = len(v)
        r = rot if isinstance(rot, Matrix) else Euler(rot).to_matrix()
        v.extend((r @ Vector(p) + Vector(center)) * 100 for p in verts)
        f.extend(tuple(i+start for i in face) for face in faces)
        m.extend([mat]*len(faces))

    def box(self, c, size, mat, bevel=.04, rot=(0,0,0), taper=1.):
        x,y,z = [d*.5 for d in size]
        b = min(bevel,x*.4,y*.4,z*.48)
        points = []
        for h,cut,scale in [(-z,b,1.),(-z+b,0,1.),(z-b,0,taper),(z,b,taper)]:
            a,d = x*scale-cut, y*scale-cut
            r = min(b,a*.5,d*.5)
            points += [(a,d-r,h),(a-r,d,h),(-a+r,d,h),(-a,d-r,h),
                       (-a,-d+r,h),(-a+r,-d,h),(a-r,-d,h),(a,-d+r,h)]
        self.add(points, prism(8,4), mat, c, rot)

    def rod(self, a, b, r, mat, end=None, n=10):
        d = Vector(b)-Vector(a)
        assert d.length > 1e-5
        points = [(cos(tau*i/n)*w,sin(tau*i/n)*w,h)
                  for h,w in ((0,r),(d.length,r if end is None else end)) for i in range(n)]
        self.add(points, prism(n,2), mat, a, d.to_track_quat('Z','Y').to_matrix())

    def ball(self, c, radii, mat, rot=(0,0,0), detail=2):
        mesh = bmesh.new()
        bmesh.ops.create_icosphere(mesh, subdivisions=detail, radius=1.)
        mesh.verts.index_update()
        self.add([tuple(v.co[i]*radii[i] for i in range(3)) for v in mesh.verts],
                 [tuple(v.index for v in f.verts) for f in mesh.faces], mat, c, rot)
        mesh.free()

    def arc(self, c, r, tube, mat, start=0, angle=tau, segments=24):
        x,y,z = c
        points = [(x+r*cos(start+i*angle/segments),y+r*sin(start+i*angle/segments),z)
                  for i in range(segments+1)]
        for a,b in zip(points,points[1:]):
            self.rod(a,b,tube,mat,n=6)

    def make_object(self, name, parts):
        verts, faces, colors, groups = [], [], [], {}
        for group in parts:
            v,f,m = self.parts[group]
            groups[group] = range(len(verts),len(verts)+len(v))
            faces.extend(tuple(i+len(verts) for i in face) for face in f)
            verts.extend(v)
            colors.extend(m)
        data = bpy.data.meshes.new(name)
        data.from_pydata(verts, [], faces)
        mats = list(dict.fromkeys(colors))
        for mat in mats:
            data.materials.append(material(mat))
        for face, color in zip(data.polygons, colors):
            face.material_index = mats.index(color)
        data.update()
        assert not data.validate(), name
        # One planar chart per face. Keeping hard edges split avoids zero-area UV triangles.
        uv = data.uv_layers.new(name='UVMap')
        columns = math.ceil(math.sqrt(len(data.polygons)))
        for face in data.polygons:
            local = face.normal.rotation_difference(Vector((0,0,1)))
            points = [local @ data.vertices[i].co for i in face.vertices]
            low = Vector((min(p.x for p in points),min(p.y for p in points)))
            span = max(max(p.x-low.x,p.y-low.y) for p in points)
            assert span>0 and face.area>1e-6, (name,face.index)
            for loop,p in zip(face.loop_indices,points):
                coord = (p.xy-low)*(.9/span)
                uv.data[loop].uv = ((face.index%columns+.05+coord.x)/columns,
                                    (face.index//columns+.05+coord.y)/columns)
        obj = bpy.data.objects.new(name, data)
        bpy.context.collection.objects.link(obj)
        if self.bones:
            for part, indices in groups.items():
                assert part in self.bones, part
                obj.vertex_groups.new(name=part).add(list(indices),1.,'REPLACE')
        return obj


def prism(n,layers):
    faces = [tuple(reversed(range(n))),tuple(range((layers-1)*n,layers*n))]
    for j in range(layers-1):
        for i in range(n):
            a,b = j*n+i,j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    return faces
