"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


def check():
    pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
           if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
    if len(pcs) != 2:
        if frames % 200 == 0:
            ue.log("GARDEN controllers " + str([p.get_path_name() for p in pcs]))
        return False
    assert len(set(p.get_world().get_path_name() for p in pcs)) == 2
    for pc in pcs:
        state = ue.GameplayStatics.get_game_state(pc.get_world())
        if not state or len(state.get_editor_property('player_array')) != 2:
            return False
    assert sum(pc.has_authority() for pc in pcs) == 1
    for pc in pcs:
        ue.log("GARDEN PIE local " + pc.get_path_name() + " authority=" + str(pc.has_authority()))
    ue.log("GARDEN PIE passed, listen and client each see two players")
    return True

def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 45:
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
