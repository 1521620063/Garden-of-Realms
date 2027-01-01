"""Ink the two sets of wooden village tags in their own local face coordinates."""
from mathutils import Vector
from realm_geometry import prism
from bay_village_letters import strokes


def lettering(model, name, center, rotation, material, vertical=False):
    # Both faces use local +Y up on the sign or +Z on the sapling. Looking
    # toward Blender +X on the suitcase, the right of a word is Blender -Y.
    size = (.124 if len(name) == 3 else .174) if vertical else (.032 if len(name) == 3 else .050)
    half_width = .028 * size

    def on_face(point, depth):
        u, v = point
        if vertical:
            assert abs(u) < .11 and -.253 < v-.049 < .155
            return (u, v-.049, .044-depth)
        assert -.074 < u+.021 < .074 and abs(v) < .037
        return (-.014+depth, -u-.021, v)

    vertices, faces = [], []
    for stroke in strokes(name, vertical):
        path = [Vector(p)*size for p in stroke]
        for a, b in zip(path, path[1:]):
            tangent = (b-a).normalized()*half_width
            normal = Vector((-tangent.y, tangent.x))
            start = len(vertices)
            corners = (a-tangent-normal, b+tangent-normal, b+tangent+normal, a-tangent+normal)
            # Sink the back into the timber so each stroke stays a closed solid.
            for depth in (.004 if vertical else .002, 0.):
                vertices.extend(on_face(p, depth) for p in corners)
            faces.extend(tuple(start+i for i in face) for face in prism(4, 2))
    model.add(vertices, faces, material, center, rotation)
