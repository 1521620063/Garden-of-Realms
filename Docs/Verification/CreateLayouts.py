"""Build the four non-Bay layout sets in the Unreal editor. Existing packages are never overwritten."""
from math import cos, radians, sin
import unreal as ue


# Axes are north (+X) and east (+Y). The vertex order is the documented SpawnIndex order.
ANGLES = {2: (-90, 90), 3: (0, 120, 240), 4: (-45, 45, 135, 225), 5: (0, 72, 144, 216, 288)}
# Spawn radii in metres by seat count, then inward distance, tangential offset and rich mine axis.
SITES = {
    "VAL": ((183, 240, 304, 346), 108, 42, (58, 0)),
    "SEA": ((188, 247, 316, 354), 117, -32, (0, 62)),
    "SUN": ((190, 250, 320, 360), 110, 0, (48, 48)),
    "STA": ((186, 244, 310, 350), 102, -50, (52, -52)),
}


def coordinates(code, count):
    radii, inward, offset, axis = SITES[code]
    radius = radii[count - 2]
    starts, near, expansions = [], [], []
    for angle in ANGLES[count]:
        x, y = cos(radians(angle)), sin(radians(angle))
        start = ue.Vector(round(100 * radius * x), round(100 * radius * y), 0)
        starts.append(start)
        near.append(start + ue.Vector(0, 3800, 0))
        expansions.append(start + ue.Vector(round(-100 * (inward * x + offset * y)),
                                            round(100 * (offset * x - inward * y)), 0))
    rich = [ue.Vector(0, 0, 0)] if count < 4 else [
        ue.Vector(sign * axis[0] * 100, sign * axis[1] * 100, 0) for sign in (-1, 1)]
    return dict(LayoutId=f"{code}_{count}", HalfExtent=26000 + (count - 2) * 6000,
                Starts=starts, NearMines=near, Expansions=expansions, RichMines=rich)


def build():
    lib = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    directory = "/Game/Data/Maps"
    cls = lib.load_asset(directory + "/DA_BAY_2").get_class()
    factory = ue.DataAssetFactory()
    factory.set_editor_property("DataAssetClass", cls)
    for code in SITES:
        for count in ANGLES:
            values = coordinates(code, count)
            name = "DA_" + values["LayoutId"]
            path = directory + "/" + name
            if lib.does_asset_exist(path):
                assert lib.load_asset(path).get_class() == cls, path
                continue
            asset = tools.create_asset(name, directory, cls, factory)
            assert asset, path
            for key, value in values.items():
                asset.set_editor_property(key, value)
            assert lib.save_loaded_asset(asset, False), path
            ue.log(f"GOR layout created {name}")


if __name__ == "__main__":
    build()
