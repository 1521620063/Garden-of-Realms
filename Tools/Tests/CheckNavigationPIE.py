"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_NavTest")


units = []
deck = set()
road = set()


def check():
    world = editor.get_game_world()
    player = ue.GameplayStatics.get_player_controller(world, 0)
    if not units:
        width, height = player.get_viewport_size()
        units.extend(ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit))
        assert len(units) == 20
        player.select_screen(ue.Vector2D(0, 0), ue.Vector2D(width, height), False, False)
        assert player.get_selection_count() == 20
        target = player.project_world_location_to_screen(ue.Vector(0, 6100, 0), False)
        assert player.command_at(target, False, False) == ue.RealmOrderResult.ACCEPTED
        ue.GameplayStatics.set_global_time_dilation(world, 4.0)
        ue.log("GARDEN PIE 20 moving")
    positions = [unit.get_actor_location() for unit in units]
    for index, pos in enumerate(positions):
        if abs(pos.y) < 1100:
            assert abs(pos.z - 800) < 1 or abs(pos.z) < 1
            (deck if pos.z > 400 else road).add(index)
    if min(pos.y for pos in positions) < 5400:
        return False
    if any((p - q).length() < 300 for i, p in enumerate(positions) for q in positions[:i]):
        return False
    ue.log(f"GARDEN PIE deck {len(deck)} lower {len(road)} arrived {len(positions)}")
    assert len(deck) == len(road) == 10 and not deck.intersection(road)
    ue.log("GARDEN PIE passed")
    return True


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
