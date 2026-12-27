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
        game = ue.GameplayStatics
        game.set_global_time_dilation(world, 10.0)
        ue.log("GARDEN PIE observing opposing base")
        phase = 2
    state = ue.GameplayStatics.get_game_state(world)
    elapsed = ue.GameplayStatics.get_time_seconds(world)
    if phase == 2 and elapsed >= 115:
        sites = [b for b in buildings if b.get_actor_location().y > 0]
        assert len(sites) >= 5 and len(units) >= 10
        ue.log(f"GARDEN PIE mobilizing at {elapsed:.1f}s, {len(sites)} eastern sites, {len(units)} units")
        phase = 3
    if phase == 3 and len([u for u in units if u.get_actor_location().y < -12500]) >= 6:
        ue.log(f"GARDEN PIE western front reached at {elapsed:.1f}s")
        phase = 4
    if state.is_finished():
        results = [w for w in ue.ObjectIterator(ue.RealmResult) if w.is_in_viewport()]
        assert phase == 4 and state.winner() == 1 and len(results) == 1
        assert all(b.get_actor_location().y > 0 for b in buildings)
        ue.log(f"GARDEN PIE passed, EMR victory at {elapsed:.1f}s, one result panel")
        return True
    assert elapsed < 600
    return False


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 150:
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
