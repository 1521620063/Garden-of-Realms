"""Create missing P5 greyboxes in an idle UE editor. Dimensions below are in metres."""
from math import atan2, cos, degrees, hypot, radians, sin
import unreal as ue


def polar(radius, angle):
    return radius * cos(radians(angle)), radius * sin(radians(angle))


def layouts(code):
    for count in range(2, 6):
        data = ue.EditorAssetLibrary.load_asset(f"/Game/Data/Maps/DA_{code}_{count}")
        assert data and str(data.get_editor_property("LayoutId")) == f"{code}_{count}"
        yield data


def points(data, name):
    return [(p.x / 100, p.y / 100) for p in data.get_editor_property(name)]


class Scene:
    def __init__(self, code):
        self.code = code
        self.actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
        self.meshes = {shape: ue.load_asset("/Engine/BasicShapes/" + shape)
                       for shape in ("Cube", "Cylinder", "Cone")}
        self.materials = {}
        self.number = 0
        self.sites = [p for data in layouts(code) for group in ("Starts", "NearMines", "Expansions", "RichMines")
                      for p in points(data, group)]

    def clear(self, x, y, radius):
        return all(hypot(x - sx, y - sy) > radius for sx, sy in self.sites)

    def block(self, label, x, y, width, depth, material, top=0, height=1, yaw=0, shape="Cube"):
        # Only the base receives ground clicks. Roads and landmarks are visual guides for the simulation.
        if material not in self.materials:
            self.materials[material] = ue.load_asset("/Game/Practice/MI_" + material)
        assert self.materials[material] and self.meshes[shape]
        location = ue.Vector(100 * x, 100 * y, 100 * (top - height / 2))
        actor = self.actors.spawn_actor_from_class(ue.StaticMeshActor, location, ue.Rotator(yaw=yaw))
        self.number += 1
        actor.set_actor_label(f"{self.code}_{label}_{self.number:03}")
        component = actor.static_mesh_component
        component.set_static_mesh(self.meshes[shape])
        component.set_material(0, self.materials[material])
        actor.set_actor_scale3d(ue.Vector(width, depth, height))
        if label != "Ground":
            actor.set_actor_enable_collision(False)
        return actor

    def disc(self, label, x, y, radius, material, top, height=1):
        self.block(label, x, y, 2 * radius, 2 * radius, material, top, height, shape="Cylinder")

    def road(self, label, a, b, width, material, top=0.08):
        dx, dy = b[0] - a[0], b[1] - a[1]
        self.block(label, a[0] + dx / 2, a[1] + dy / 2, hypot(dx, dy) + 1, width, material,
                   top, yaw=degrees(atan2(dy, dx)))

    def ring(self, label, radius, width, material, top, sides=24):
        for i in range(sides):
            self.road(label, polar(radius, i * 360 / sides), polar(radius, (i + 1) * 360 / sides),
                      width, material, top)

    def setup(self, base):
        self.block("Ground", 0, 0, 960, 960, base, 0, 5)
        sun = self.actors.spawn_actor_from_class(ue.DirectionalLight, ue.Vector(0, 0, 20000),
                                                 ue.Rotator(pitch=-48, yaw=32))
        sun.light_component.set_mobility(ue.ComponentMobility.MOVABLE)
        sun.light_component.set_intensity(6.0)
        sky = self.actors.spawn_actor_from_class(ue.SkyLight, ue.Vector(0, 0, 21000))
        sky.light_component.set_mobility(ue.ComponentMobility.MOVABLE)
        self.actors.spawn_actor_from_class(ue.PlayerStart, ue.Vector(0, 0, 160))


def valley(s):
    s.setup("Grass")
    for sign in (-1, 1):
        s.disc("Pasture", 0, sign * 245, 146, "Moss", 0.02)
        s.road("ForestPath", (0, 380 * sign), (0, 30 * sign), 18, "Road")
    s.ring("MeadowRing", 165, 22, "Road", 0.10)
    s.road("River", (-195, 0), (170, 0), 56, "Pond", 0.12)
    s.disc("Spring", 170, 0, 37, "Aqua", 0.14)
    s.disc("Pool", -195, 0, 45, "Pond", 0.14)
    s.road("Levee", (-165, 0), (165, 0), 14, "Tile", 0.15)
    for x in (-58, 0, 58):
        s.disc("RiverIsland", x, 0, 19, "Grass", 0.16)
    for x in (-165, 165):
        s.block("StoneBridge", x, 0, 26, 94, "Tile", 0.22)
        for edge in (-12, 12):
            for y in (-24, 24):
                s.block("Parapet", x + edge, y, 2, 30, "Rock", 2, 2)
            for y in (-39, 39):
                s.block("Pier", x + edge, y, 5, 5, "Tile", 5, 5)
    for y in (-24, 24):
        s.block("Ford", 0, y, 18, 23, "Aqua", 0.20)
    for x, y in ((94, -120), (-104, 100), (268, 132), (-246, -125), (54, 275), (-92, -308)):
        s.disc("Grove", x, y, 36, "Fern", 0.04)
        for i in range(8):
            dx, dy = polar(12 + 13 * (i % 2), i * 137)
            if abs(hypot(x + dx, y + dy) - 165) > 22 and s.clear(x + dx, y + dy, 22):
                h = 15 + 4 * (i % 3)
                s.block("Pine", x + dx, y + dy, 17, 17, "Pine", h, h, shape="Cone")
    for side in (-1, 1):
        s.block("Stockade", 80 + side * 20, -200, 3, 54, "Clay", 5, 5)
        s.block("Stockade", 80, -200 + side * 26, 38, 3, "Clay", 5, 5)
    for i in range(7):
        s.block("VillageSign", 28, 61 + 6 * i, 3, 4, "Gold", 5, 5)


def sea(s):
    s.setup("Pond")
    # Each island includes the east-offset near mine. Branches run through the expansion to the ring.
    for i, data in enumerate(layouts("SEA")):
        for start, mine in zip(points(data, "Starts"), points(data, "Expansions")):
            x, y = start
            s.disc("Reef", x, y + 19, 52, "Jade", 0.015 + i * 0.01)
            s.disc("Island", x, y + 19, 45, "Road", 0.05 + i * 0.01)
            s.disc("Landing", *mine, 24, "Tile", 0.10 + i * 0.01)
            s.road("Jetty", start, mine, 24, "Rock", 0.15 + i * 0.01)
            scale = 148 / hypot(*mine)
            s.road("Jetty", mine, (scale * mine[0], scale * mine[1]), 24, "Rock", 0.15 + i * 0.01)
    s.ring("Causeway", 148, 31, "Tile", 0.24)
    s.disc("CentralIsland", 0, 0, 80, "Rock", 0.26)
    s.disc("Terrace", 0, 0, 73, "Tile", 0.28)
    for side in (-1, 1):
        s.road("StonePier", (0, side * 71), (0, side * 151), 24, "Tile", 0.31)
        for offset in (-27, -17, 17, 27):
            angle = side * 90 + offset
            x, y = polar(174, angle)
            if s.clear(x, y, 20):
                s.block("SeaWall", x, y, 8, 21, "Rock", 6, 6, angle)
    for angle in (0, 60, 120, 180, 240, 300):
        s.road("Shoal", polar(79, angle), polar(134, angle), 16, "Aqua", 0.21)
        for radius in (89, 122):
            s.disc("Marker", *polar(radius, angle + 6), 2.5, "Tile", 7, 7)
    s.block("Belfry", 37, -25, 21, 21, "Road", 26, 26)
    for x in (29, 45):
        for y in (-33, -17):
            s.block("Arch", x, y, 4, 4, "Tile", 40, 14)
    s.disc("Bell", 37, -25, 6, "Gold", 37, 9)
    s.block("Spire", 37, -25, 38, 38, "Jade", 60, 20, shape="Cone")


def sun_city(s):
    s.setup("Road")
    s.disc("InnerCity", 0, 0, 193, "Tile", 0.03)
    s.ring("OuterRoad", 223, 27, "Rock", 0.08, 32)
    s.ring("Plaza", 69, 32, "Road", 0.12, 32)
    s.ring("CoinBorder", 49, 3, "Gold", 0.15, 32)
    s.disc("Medallion", 0, 0, 26, "Gold", 0.17)
    for i in range(8):
        angle = i * 45
        s.road("Avenue", polar(84, angle), polar(339, angle), 20, "Rock", 0.14)
        s.road("SunRay", polar(25, angle), polar(44, angle), 5, "Gold", 0.16)
        for radius, label in ((119, "InnerWall"), (192, "OuterWall")):
            for offset in (-14, 14):
                x, y = polar(radius, angle + offset)
                length = radius * 0.27
                if s.clear(x, y, length / 2 + 9):
                    s.block(label, x, y, 9, length, "Clay", 12, 12, angle + offset)
                    s.block("Coping", x, y, 11, length, "Road", 14, 2, angle + offset)
            for offset in (-6, 6):
                x, y = polar(radius, angle + offset)
                if s.clear(x, y, 17):
                    s.block("GateTower", x, y, 12, 12, "Clay", 23, 23, angle)
                    s.block("Crown", x, y, 13, 13, "Gold", 26, 3, angle)
        if i % 2 == 0:
            first = i % 4 == 0
            s.block("FirstPair" if first else "SecondPair", *polar(119, angle), 28, 15,
                    "Gold" if first else "Aqua", 0.18, yaw=angle)


def station(s):
    s.setup("Rock")
    for sign in (-1, 1):
        for j in range(8):
            x, y = sign * (310 + j * 13), (j - 3) * 109
            if s.clear(x, y, 73):
                s.block("Peak", x, y, 125, 125, "Iron", 68, 68, shape="Cone")
        s.road("Ridge", (-305, sign * 171), (305, sign * 171), 40, "Moss", 0.05)
        s.road("Ridge", (sign * 248, -171), (sign * 248, 171), 32, "Moss", 0.06)
        turns = [(sign * x, sign * y) for x, y in ((0, 376), (0, 171), (152, 110),
                                                     (12, 68), (48, 0), (0, 0))]
        for a, b in zip(turns, turns[1:]):
            s.road("Switchback", a, b, 19, "Road", 0.10 + sign * 0.01)
            s.disc("Turn", *b, 10, "Road", 0.14)
        s.block("FreightYard", -sign * 72, sign * 135, 75, 55, "Tile", 0.07)
        for j in range(4):
            x, y = -sign * (52 + j * 14), sign * 148
            if s.clear(x, y, 19):
                s.block("Freight", x, y, 9, 20, "Clay", 6, 6)
    s.road("Trail", (0, -171), (0, 171), 13, "Jade", 0.18)
    for j in range(-8, 9):
        if j:
            s.block("TrailLight", 0, j * 18, 5, 6, "Aqua", 0.21, yaw=45)
    s.block("Platform", 84, 0, 50, 107, "Tile", 0.23)
    s.block("Station", 89, 0, 26, 77, "Road", 15, 15)
    s.block("Canopy", 89, 0, 32, 85, "Clay", 19, 4)
    for x in (63, 68):
        s.block("Rail", x, 0, 1, 260, "Iron", 0.27)
    s.block("DistantBridge", 458, 0, 12, 312, "Road", 38, 5)
    for side in (-1, 1):
        for x in (451, 465):
            s.block("Pylon", x, 108 * side, 5, 8, "Iron", 77, 77)
            for j in range(6):
                y = side * (9 + j * 18)
                height = 12 + 0.002 * y * y
                s.block("Suspender", x, y, 2, 2, "Gold", 38 + height, height)
                s.block("Cable", x, y, 2, 19, "Iron", 39 + height, 2)


def build(codes=None):
    builders = {"VAL": valley, "SEA": sea, "SUN": sun_city, "STA": station}
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    saving = ue.EditorLoadingAndSavingUtils
    assert not levels.is_in_play_in_editor()
    assert not saving.get_dirty_map_packages() and not saving.get_dirty_content_packages()
    initial = editor.get_editor_world().get_path_name().split(".")[0]
    assert ue.EditorAssetLibrary.does_asset_exist(initial)
    try:
        for code in codes or builders:
            path = "/Game/Maps/L_" + code
            if ue.EditorAssetLibrary.does_asset_exist(path):
                continue
            world = saving.new_blank_map(False)
            assert world
            scene = Scene(code)
            builders[code](scene)
            scene.actors.set_selected_level_actors([])
            editor.set_level_viewport_camera_info(ue.Vector(-28000, 0, 72500), ue.Rotator(pitch=-69))
            assert saving.save_map(world, path), path
            ue.log(f"GOR created {path} meshes={scene.number}")
    finally:
        if editor.get_editor_world().get_path_name().split(".")[0] != initial:
            assert levels.load_level(initial)


if __name__ == "__main__":
    build()
