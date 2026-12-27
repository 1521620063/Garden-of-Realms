"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_CombatTest")


phase = 0


def check():
    global phase
    world = editor.get_game_world()
    player = ue.GameplayStatics.get_player_controller(world, 0)
    state = ue.GameplayStatics.get_game_state(world)
    buildings = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)
    if phase == 0:
        assert len(buildings) == 4 and not state.is_finished()
        target = min(buildings, key=lambda b: abs(b.get_actor_location().y - 2000))
        assert target.get_editor_property("hidden")
        scout = player.project_world_location_to_screen(ue.Vector(1050, -3300, 0), False)
        goal = player.project_world_location_to_screen(ue.Vector(1050, 300, 0), False)
        player.select_screen(scout, scout, False, False)
        assert player.get_selection_count() == 1
        player.command_at(goal, False, False)
        ue.GameplayStatics.set_global_time_dilation(world, 4.0)
        ue.log("GARDEN PIE hidden core, moving scout")
        phase = 1
    if phase == 1 and len(buildings) == 4:
        target = min(buildings, key=lambda b: abs(b.get_actor_location().y - 2000))
        if not target.get_editor_property("hidden"):
            ue.log("GARDEN PIE enemy core revealed")
            phase = 2
    if state.is_finished():
        results = [w for w in ue.ObjectIterator(ue.RealmResult) if w.is_in_viewport()]
        assert phase == 2 and state.winner() == 0 and len(results) == 1
        assert len(buildings) == 2
        ue.log("GARDEN PIE passed, FED victory, two friendly buildings remain")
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
