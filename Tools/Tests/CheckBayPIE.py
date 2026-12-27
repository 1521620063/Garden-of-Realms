"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0


def check():
    global phase
    world = editor.get_game_world()
    instance = ue.GameplayStatics.get_game_instance(world)
    if phase == 0:
        gate = next(obj for obj in ue.ObjectIterator(ue.RealmMatchTravel) if obj.get_outer() == instance)
        assert gate.launch_bay_preview(2)
        ue.log("GARDEN PIE BAY launch")
        phase = 1
        return False
    if ue.GameplayStatics.get_current_level_name(world) != 'L_BAY':
        return False
    player = ue.GameplayStatics.get_player_controller(world, 0)
    if frames < 120 or not player or not ue.GameplayStatics.get_player_pawn(world, 0):
        return False
    units = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)
    buildings = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)
    if phase == 1:
        assert len(buildings) == 4 and len(units) == 6
        assert player.toggle_old_road() and not player.toggle_old_road()
        assert abs(ue.GameplayStatics.get_player_pawn(world, 0).get_actor_location().y + 18500) < 50
        point = player.project_world_location_to_screen(ue.Vector(1050,-18500,0), False)
        player.select_screen(point, point, False, False)
        assert player.get_selection_count() == 1
        ue.GameplayStatics.get_player_pawn(world, 0).focus_ground(ue.Vector(0,0,0))
        phase = 2
        return False
    if phase == 2:
        point = player.project_world_location_to_screen(ue.Vector(0,4100,0), False)
        player.command_at(point, False, False)
        ue.GameplayStatics.set_global_time_dilation(world, 4.0)
        ue.log("GARDEN PIE scout crossing")
        phase = 3
    if phase == 3 and any(unit.get_actor_location().z > 760 for unit in units):
        ue.log("GARDEN PIE scout on deck")
        phase = 4
    if phase == 4 and any(abs(unit.get_actor_location().y - 4100) < 10 for unit in units):
        ue.log("GARDEN PIE passed, scout reached east bank")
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
