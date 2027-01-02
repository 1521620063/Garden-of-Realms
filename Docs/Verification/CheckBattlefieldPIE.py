"""Check standalone map travel and seat setup in a clean Development Editor with -ExecutePythonScript."""
import time
import traceback
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert levels.load_level("/Game/Maps/L_Boot")
cases = [("OPEN", 2, "ARC"), ("OPEN", 3, "TAI"), ("OPEN", 4, "NGT"), ("OPEN", 5, "EMR"), ("OPEN", 2, "FED")]
spawns = []
for map_id, seats, _ in cases:
    layout = ue.EditorAssetLibrary.load_asset(f"/Game/Data/Maps/DA_{map_id}_{seats}")
    assert layout
    spawns.append(layout.get_editor_property("Starts")[seats - 1])
index = 0
started = time.monotonic()
phase = "boot"


def check():
    global index, phase
    code, count, faction = cases[index]
    if phase == "boot":
        for travel in ue.ObjectIterator(ue.RealmMatchTravel):
            world = travel.get_world()
            if world and "UEDPIE" in world.get_path_name() and world.get_name().endswith("L_Boot"):
                assert travel.launch_skirmish(code, count, faction, count - 1)
                phase = "battle"
                break
        return
    for pc in ue.ObjectIterator(ue.RealmPlayerController):
        world = pc.get_world()
        if not world or not pc.is_local_controller() or not world.get_name().endswith("L_" + code):
            continue
        if ue.GameplayStatics.get_time_seconds(world) < 1.0:
            continue
        assert ue.GameplayStatics.get_game_state(world).alive_count() == count
        markers = [a.get_actor_label() for a in ue.GameplayStatics.get_all_actors_of_class(world, ue.StaticMeshActor)
                   if a.get_actor_label().startswith("BayFront_")]
        assert not markers
        assert len(ue.GameplayStatics.get_all_actors_with_tag(world, 'OpenFieldRocks')) == 1
        deposits = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmDeposit)
        assert len(deposits) == 3 * count
        layout = ue.load_asset(f'/Game/Data/Maps/DA_OPEN_{count}')
        for name in ('NearMines', 'Expansions', 'RichMines'):
            for point in layout.get_editor_property(name):
                assert any((d.get_actor_location() - point).length() < 1 for d in deposits), (name, point)
        camera = ue.GameplayStatics.get_player_pawn(world, 0)
        assert camera
        spawn = spawns[index]
        point = camera.get_actor_location()
        assert abs(point.x - spawn.x) < 3000 and abs(point.y - spawn.y) < 3000, (point, spawn)
        ue.log(f"GARDEN battle {code}_{count} {faction} spawn={count - 1} camera={point}")
        index += 1
        if index == len(cases):
            ue.log("GARDEN PIE passed, four OPEN layouts and five civilizations")
            phase = "done"
            levels.editor_request_end_play()
        else:
            phase = "boot"
            ue.GameplayStatics.open_level(world, "/Game/Maps/L_Boot")
        break


def tick(_dt):
    global phase
    if phase == "done":
        if not levels.is_in_play_in_editor():
            ue.unregister_slate_post_tick_callback(handle)
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    try:
        if time.monotonic() - started > 100:
            raise RuntimeError(f"Battlefield PIE timeout at {index} {phase}")
        if levels.is_in_play_in_editor():
            check()
    except Exception:
        ue.log_error(traceback.format_exc())
        phase = "done"
        if levels.is_in_play_in_editor():
            levels.editor_request_end_play()


ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
