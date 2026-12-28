"""Check each persistent greybox from the editor, restoring the initial level on exit."""
import unreal as ue

LANDMARKS = {
    "VAL": ("StoneBridge", "MeadowRing", "Ford", "Stockade"),
    "SEA": ("Causeway", "CentralIsland", "Shoal", "Belfry"),
    "SUN": ("OuterWall", "Plaza", "FirstPair", "SecondPair"),
    "STA": ("Ridge", "Switchback", "Trail", "Station"),
}


def check_sites(world, meshes, code):
    # Editor shapes have a 100 cm diameter or side. Check visible coverage independently of collision.
    surfaces = []
    for actor in meshes:
        mesh = actor.static_mesh_component
        shape = mesh.get_editor_property("static_mesh").get_name()
        assert shape in ("Cube", "Cylinder", "Cone")
        transform = actor.get_actor_transform()
        top = actor.get_actor_location().z + 50 * actor.get_actor_scale3d().z
        surfaces.append((top, actor.get_actor_label(), shape, transform, mesh.get_material(0).get_name()))
    surfaces.sort(reverse=True)
    bad = []
    tested = 0
    for count in range(2, 6):
        data = ue.EditorAssetLibrary.load_asset(f"/Game/Data/Maps/DA_{code}_{count}")
        for field in ("Starts", "NearMines", "Expansions", "RichMines"):
            positions = data.get_editor_property(field)
            assert len(positions) == (count if field != "RichMines" else (1 if count < 4 else 2))
            for point in positions:
                hit = ue.SystemLibrary.line_trace_single(
                    world, point + ue.Vector(0, 0, 11000), point - ue.Vector(0, 0, 1000),
                    ue.TraceTypeQuery.ECC_VISIBILITY, False, [], ue.DrawDebugTrace.NONE)
                assert hit and abs(hit.to_tuple()[5].z - point.z) < 1, (code, field, point)
                for top, label, shape, transform, material in surfaces:
                    p = transform.inverse_transform_location(point)
                    inside = max(abs(p.x), abs(p.y)) <= 50 if shape == "Cube" else p.x**2 + p.y**2 <= 2500
                    if inside:
                        if top > 50 or material == "MI_Pond" or label.startswith(("VAL_Spring_", "VAL_Ford_", "SEA_Shoal_")):
                            bad.append((count, field, point.x, point.y, label))
                        break
                else:
                    raise AssertionError((code, field, point))
                tested += 1
    assert not bad, (code, bad)
    return tested


def verify():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    assert not ue.EditorLoadingAndSavingUtils.get_dirty_content_packages()
    assert not levels.is_in_play_in_editor()
    initial = editor.get_editor_world().get_path_name().split(".")[0]
    assert ue.EditorAssetLibrary.does_asset_exist(initial)
    missing = [code for code in LANDMARKS if not ue.EditorAssetLibrary.does_asset_exist("/Game/Maps/L_" + code)]
    assert not missing, f"Missing battlefields {missing}"
    try:
        for code, expected in LANDMARKS.items():
            path = "/Game/Maps/L_" + code
            assert levels.load_level(path), path
            assert editor.get_editor_world().get_path_name().split(".")[0] == path
            scene = actors.get_all_level_actors()
            meshes = [a for a in scene if isinstance(a, ue.StaticMeshActor)]
            assert all(a.static_mesh_component.get_editor_property("static_mesh") for a in meshes)
            for label in expected:
                assert any(a.get_actor_label().startswith(code + "_" + label) for a in meshes), (code, label)
            assert any(isinstance(a, ue.DirectionalLight) for a in scene), code
            assert any(isinstance(a, ue.PlayerStart) for a in scene), code
            assert not any(isinstance(a, ue.StaticMeshActor) and a.get_actor_label().startswith("BAY_") for a in scene)
            for actor in meshes:
                label = actor.get_actor_label()
                p = actor.get_actor_location()
                if label.startswith("VAL_Pine_"):
                    assert abs((p.x**2 + p.y**2)**0.5 - 16500) > 2000, label
                if label.startswith("STA_TrailLight_"):
                    assert abs(p.y) > 1000, label
                if label.startswith("STA_DistantBridge_"):
                    assert not actor.get_actor_enable_collision(), label
            tested = check_sites(editor.get_editor_world(), meshes, code)
            ue.log(f"GOR greybox {code} meshes={len(meshes)} layouts=4 sites={tested}")
    finally:
        if editor.get_editor_world().get_path_name().split(".")[0] != initial:
            assert levels.load_level(initial)
    ue.log("GOR greyboxes verified")


if __name__ == "__main__":
    verify()
