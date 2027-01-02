"""Build the three original rock outcrops for OPEN in an isolated Blender process.

Run blender --background --factory-startup --python-exit-code 1 --python
ArtSource/Tools/export_open_tors.py -- <output folder>. Geometry is in metres.
"""
import bpy
import math
import random
import sys
from pathlib import Path
from math import cos, sin, pi, hypot
from mathutils import Vector

assert bpy.app.background, "Use a fresh background process"
output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
output.mkdir(exist_ok=True, parents=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1
bpy.ops.object.select_all(action='DESELECT')

# Palette authored in sRGB. UE reads linear RGB at each face corner.
SLATE = [(107, 102, 92), (122, 117, 105), (127, 124, 115), (139, 133, 118)]
LIGHT = [(157, 151, 132), (167, 159, 138), (151, 147, 137), (161, 153, 131)]
SHADE = [(75, 74, 67), (82, 82, 73), (92, 89, 79)]
MOSS = [(89, 103, 57), (104, 114, 65), (119, 124, 70)]
DIRT = [(105, 96, 69), (116, 104, 79), (127, 113, 83)]
GRASS = [(75, 90, 48), (93, 103, 52), (118, 122, 69), (127, 126, 67)]
TAU = 2 * pi


def tint(colour, k):
    return tuple(max(8, min(232, int(c * k))) for c in colour)


class Tor:
    def __init__(self, seed):
        self.rng = random.Random(seed)
        self.vertices, self.faces, self.colours = [], [], []
        self.strike = self.rng.uniform(-.7, .7)

    def vert(self, x, y, z):
        # Borders stay inside the navigation disk under every instance rotation.
        factor = min(1, 21.95 / max(.001, hypot(x, y)))
        self.vertices.append((x * factor, y * factor, z))
        return len(self.vertices) - 1

    def face(self, indices, colour):
        self.faces.append(indices)
        self.colours.append(colour)

    def strip(self, low, high, palette, noise=.06):
        r = self.rng
        for i, v in enumerate(low):
            j = (i + 1) % len(low)
            c = tint(r.choice(palette), r.uniform(1 - noise, 1 + noise))
            self.face((v, low[j], high[j]), c)
            self.face((v, high[j], high[i]), tint(c, r.uniform(.94, 1.05)))

    def apron(self):
        # Broken sloping bands of soil and scree, with an irregular buried edge.
        r = self.rng
        n = 66
        phases = [r.random() * TAU for _ in range(3)]
        previous = []
        for k, (radius, z, palette) in enumerate([(2.3, 1.55, SHADE), (11.8, 1.08, SHADE),
                (15.6, .65, DIRT), (18.1, .31, DIRT + MOSS), (20.6, .03, GRASS + MOSS), (21.98, -.1, GRASS)]):
            ring = []
            for i in range(n):
                angle = TAU * i / n
                wave = sum(sin(angle * freq + ph) for freq, ph in zip((3, 7, 13), phases)) / 3
                d = min(21.97, radius + (1.6 * wave + r.uniform(-.65, .65)) * (1 if k != 5 else .12))
                h = z + r.uniform(-1, 1) * (.18 if k < 4 else .145 if k == 4 else .075)
                ring.append(self.vert(d * cos(angle), d * sin(angle), h))
            if not previous:
                self.face(tuple(ring), SHADE[0])
            else:
                self.strip(ring, previous, palette, .046)
            previous = ring

    def stone(self, x, y, a, b, z, height, heading, major=False, moss=False):
        r = self.rng
        n = r.randint(8, 12) if major else r.randint(5, 8)
        shape = []
        for i in range(n):
            t = TAU * (i + r.uniform(-.21, .21)) / n
            # Broad slab faces interrupted by clipped corners.
            shape.append((math.copysign(abs(cos(t)) ** .68, cos(t)) * r.uniform(.85, 1.07),
                          math.copysign(abs(sin(t)) ** .68, sin(t)) * r.uniform(.83, 1.05)))
        tilt = r.uniform(-.13, .14)
        shear = r.uniform(-.26, .26)
        stretch = r.uniform(-.18, .18)
        face = r.choice(SLATE)
        light = r.choice(MOSS if moss else LIGHT)
        layers = [(0., 1., SHADE), (.25, .98, SHADE + [face]), (.74, .87, [face, face, *SLATE]),
                  (.88, .84, [tint(face, .88), face]), (1., .65, [light, tint(face, 1.12)])]
        if not major:
            layers = [(0., .95, SHADE), (.62, 1., [face, *SLATE]), (1., .58, [light, face])]
        previous = []
        for h, size, palette in layers:
            ring = []
            for u, v in shape:
                dx = a * (u * size * r.uniform(.94, 1.06) + shear * h)
                dy = b * (v * size * r.uniform(.93, 1.07) + stretch * h)
                dz = height * (h + h * (u * tilt + v * .045 + r.uniform(-.046, .046)))
                ring.append(self.vert(x + dx * cos(heading) - dy * sin(heading),
                                      y + dx * sin(heading) + dy * cos(heading), z + dz))
            if previous:
                self.strip(previous, ring, palette)
            previous = ring
        mid = sum((Vector(self.vertices[i]) for i in previous), Vector()) / n
        centre = self.vert(mid.x, mid.y, mid.z + height * .04)
        for i, v in enumerate(previous):
            self.face((v, previous[(i + 1) % n], centre), tint(light, r.uniform(.94, 1.05)))

    def populate(self, variant):
        r = self.rng
        self.apron()
        # These spines differ in height profile as well as plan view.
        spines = [
            [(-10, -3, 6, 4, 6), (-5, 0, 5.8, 5, 9.5), (.8, 1.6, 5.6, 5.2, 13.6),
             (6.5, 4, 5, 4, 10), (11.5, 7, 4.2, 3.4, 6), (5, -5, 6, 3, 6.5), (-4, -7, 4, 3, 4.2)],
            [(-8, 6, 5.2, 4.4, 10.2), (-4, 1, 5.8, 4.1, 12), (-7, -6, 4.6, 4.4, 7),
             (5, 1, 4.3, 5.4, 7.2), (8, -5, 4.2, 6, 10.7), (12, -8, 3.5, 3.1, 5.3), (1, -9, 4, 3.5, 5)],
            [(-10, 2, 4.6, 4, 5.6), (-4, 6, 5, 4.2, 7), (4, 7, 6, 4, 8.9),
             (9, 2, 4.5, 5, 11.8), (9, -5, 4.5, 4, 8), (4, -10, 5.2, 3, 5.7), (-5, -7, 4.6, 4.2, 4.8)],
        ]
        for x, y, a, b, h in spines[variant]:
            self.stone(x, y, a, b, -.26, h, self.strike + r.uniform(-.25, .25), True, r.random() < .2)
        for i in range(34):
            angle = i * 2.39996 + r.uniform(-.18, .18)
            d = r.uniform(9.5, 15.5)
            a = r.uniform(1.3, 3.6)
            self.stone(d * cos(angle), d * sin(angle), a, a * r.uniform(.45, .92), .08,
                       r.uniform(1.8, 4.9), self.strike + r.uniform(-.55, .55), i % 3 == 0, i % 4 == 0)
        for i in range(156):
            angle = r.random() * TAU
            d = r.uniform(14.2, 21.3)
            a = min(r.uniform(.22, 1.56), (21.96 - d) / 1.6)
            self.stone(d * cos(angle), d * sin(angle), a, a * r.uniform(.5, .9),
                       max(-.09, (19 - d) * .10), a * r.uniform(.74, 1.53), r.random() * TAU,
                       moss=(i % 5 == 0))
        for i in range(190):
            angle = r.random() * TAU
            d = r.uniform(16.4, 21.4)
            x, y = d * cos(angle), d * sin(angle)
            z = max(.01, (19.5 - d) * .105)
            for j in range(4):
                t = TAU * j / 4 + angle
                w = r.uniform(.09, .26)
                tip = self.vert(x + cos(t) * .45, y + sin(t) * .45, z + r.uniform(.36, 1.1))
                l = self.vert(x - sin(t) * w, y + cos(t) * w, z)
                m = self.vert(x + sin(t) * w, y - cos(t) * w, z)
                self.face((l, m, tip), r.choice(GRASS))

    def export(self, name):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.vertices, [], self.faces)
        assert not mesh.validate()
        mesh.update()
        # Give UE a non-degenerate tangent basis even on the vertical rock faces.
        uv = mesh.uv_layers.new(name="UVMap")
        for poly in mesh.polygons:
            n = poly.normal
            axis = max(range(3), key=lambda a: abs(n[a]))
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for j in poly.loop_indices:
                point = mesh.vertices[mesh.loops[j].vertex_index].co
                uv.data[j].uv = (point[u] / 8., point[v] / 8.)
        layer = mesh.color_attributes.new(name="Colour", type="BYTE_COLOR", domain="CORNER")
        for poly, colour in zip(mesh.polygons, self.colours):
            rgb = tuple(c / 255 for c in colour) + (1.,)
            for j in poly.loop_indices:
                layer.data[j].color_srgb = rgb
        obj = bpy.data.objects.new(name, mesh)
        scene.collection.objects.link(obj)
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        bpy.context.view_layer.update()
        mesh.calc_loop_triangles()
        dims = tuple(round(q, 3) for q in obj.dimensions)
        max_radius = max(hypot(p.co.x, p.co.y) for p in mesh.vertices)
        print("OPEN_MESH", name, dims, "triangles", len(mesh.loop_triangles), "radius", round(max_radius, 3))
        assert max_radius <= 22.0 and min(dims[:2]) > 39 and 6 < dims[2] < 18
        assert len(mesh.loop_triangles) < 14000
        result = bpy.ops.export_scene.fbx(filepath=str(output / (name + ".fbx")), use_selection=True,
            object_types={'MESH'}, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
            axis_forward='-Y', axis_up='Z', use_mesh_modifiers=False, mesh_smooth_type='FACE',
            colors_type='LINEAR', bake_anim=False, add_leaf_bones=False)
        assert 'FINISHED' in result
        obj.select_set(False)


for variant, label in enumerate(("Spine", "Saddle", "Crescent")):
    tor = Tor(7127 + variant * 339)
    tor.populate(variant)
    tor.export("SM_OpenTor_" + label)
