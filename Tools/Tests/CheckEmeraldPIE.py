"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0


stamp = 0.0


def check():
    global phase, stamp
    game = ue.GameplayStatics
    world = editor.get_game_world()
    if phase == 0:
        instance = game.get_game_instance(world)
        gate = next(obj for obj in ue.ObjectIterator(ue.RealmMatchTravel) if obj.get_outer() == instance)
        assert gate.launch_bay_preview(2, True)
        phase = 1
        return False
    if game.get_current_level_name(world) != 'L_BAY' or frames < 120:
        return False
    player = game.get_player_controller(world, 0)
    camera = game.get_player_pawn(world, 0)
    if not camera or not player:
        return False
    units = game.get_all_actors_of_class(world, ue.RealmUnit)
    buildings = game.get_all_actors_of_class(world, ue.RealmBuilding)
    now = game.get_time_seconds(world)

    def pixel(x):
        return player.project_world_location_to_screen(ue.Vector(x, -17400, 0), False)

    def select(x):
        point = pixel(x)
        player.select_screen(point, point, False, False)
        assert player.get_selection_count() == 1

    if phase == 1:
        assert len(units) == 7 and len(buildings) == 5
        camera.focus_ground(ue.Vector(2300, -17400, 0))
        phase = 2
        return False
    if phase == 2:
        select(1700)
        assert player.order_production("EMR_U03")
        stamp = now
        phase = 3
    if phase == 3 and now - stamp >= 3.0:
        select(2400)
        player.command_at(pixel(1700), False, False)
        stamp = now
        phase = 4
        ue.log("GARDEN PIE workshop packing with an active job")
    if phase == 4 and now - stamp >= 6.2:
        assert len(units) == 7
        ue.log(f"GARDEN PIE move result {player.command_at(pixel(4800), False, False)}")
        stamp = now
        phase = 5
    if phase == 5 and now - stamp >= 7.2:
        assert any(abs(actor.get_actor_location().x - 4800) < 10 for actor in units)
        assert not player.deploy_workshop(pixel(4800))
        assert player.deploy_workshop(pixel(5600))
        camera.focus_ground(ue.Vector(5100, -17400, 0))
        stamp = now
        phase = 6
        ue.log("GARDEN PIE occupied cell rejected, deployment started")
    if phase == 6 and now - stamp >= 6.2:
        assert len(units) == 7 and len(buildings) == 5
        assert any(abs(actor.get_actor_location().x - 5500) < 1 for actor in buildings)
        phase = 7
    if phase == 7 and len(units) == 8:
        assert abs(now - stamp - 9.0) < 0.4
        assert any((u.get_actor_location() - ue.Vector(5500, -16850, 0)).length() < 2 for u in units)
        ue.log(f"GARDEN PIE passed, one recruit at new camp in {now - stamp:.3f} seconds")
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
