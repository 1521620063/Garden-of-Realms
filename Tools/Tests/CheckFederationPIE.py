"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_BuildTest")


phase = 0
balance = 0


def check():
    global phase, balance
    world = editor.get_game_world()
    player = ue.GameplayStatics.get_player_controller(world, 0)
    harvest = ue.GameplayStatics.get_game_mode(world).get_component_by_class(ue.RealmHarvestComponent)
    wallet = harvest.get_economy(0)
    buildings = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)
    if phase == 0:
        panels = [w for w in ue.ObjectIterator(ue.RealmBuildPreview) if w.is_in_viewport()]
        assert len(panels) == 1 and len(buildings) == 2
        player.choose_building("FED_B03")
        road = player.project_world_location_to_screen(ue.Vector(0, -800, 0), False)
        assert not player.confirm_building(road)
        land = player.project_world_location_to_screen(ue.Vector(-1200, -1600, 0), False)
        assert player.confirm_building(land)
        balance = wallet.get_balance()
        ue.GameplayStatics.set_global_time_dilation(world, 4.0)
        ue.log(f"GARDEN PIE road rejected and site accepted at {balance}")
        phase = 1
    if phase == 1 and len(buildings) == 3:
        player.choose_building("FED_B04")
        location = player.project_world_location_to_screen(ue.Vector(1200, -1800, 0), False)
        assert player.confirm_building(location)
        phase = 2
    if phase == 2 and len(buildings) == 4:
        station = max(buildings, key=lambda b: b.get_actor_location().x)
        barracks = min(buildings, key=lambda b: b.get_actor_location().x)
        pixel = player.project_world_location_to_screen(station.get_actor_location(), False)
        player.select_screen(pixel, pixel, False, False)
        target = player.project_world_location_to_screen(barracks.get_actor_location(), False)
        player.command_at(target, False, False)
        player.select_screen(target, target, False, False)
        assert player.order_production("FED_U03")
        balance = ue.GameplayStatics.get_time_seconds(world)
        ue.log("GARDEN PIE power assigned, production started")
        phase = 3
    if phase == 3 and len(ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)) == 4:
        elapsed = ue.GameplayStatics.get_time_seconds(world) - balance
        ue.log(f"GARDEN PIE powered rifle time {elapsed}")
        assert abs(elapsed - 4.8) < 0.25
        ue.log("GARDEN PIE passed")
        return True
    return False


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 90:
            raise RuntimeError("PIE startup timeout")
        if levels.is_in_play_in_editor():
            frames += 1
            if frames >= 90 and check():
                done = True
                levels.editor_request_end_play()
    except Exception:
        ue.log_error(traceback.format_exc())
        done = True
        if levels.is_in_play_in_editor():
            levels.editor_request_end_play()


started = time.monotonic()
frames = 0
done = False
ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
