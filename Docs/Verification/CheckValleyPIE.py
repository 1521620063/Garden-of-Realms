"""Verify the VAL tide notice through one cycle in standalone PIE, using the simulation clock."""
import time
import traceback
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert levels.load_level("/Game/Maps/L_Boot")
started = time.monotonic()
phase = 0
done = False


def check():
    global phase
    if phase == 0:
        for travel in ue.ObjectIterator(ue.RealmMatchTravel):
            world = travel.get_world()
            if world and "UEDPIE" in world.get_path_name() and world.get_name().endswith("L_Boot"):
                assert travel.launch_skirmish("VAL", 2, "FED", 0)
                phase = 1
                break
        return False
    for panel in ue.ObjectIterator(ue.RealmTideWarning):
        if not panel.is_in_viewport():
            continue
        world = panel.get_world()
        if not world or not world.get_name().endswith("L_VAL"):
            continue
        stamp = ue.GameplayStatics.get_time_seconds(world)
        caption = panel.tide_caption()
        if not caption:
            continue
        assert "浅河渡口" in caption and "旧路" not in caption, caption
        if phase == 1 and "关闭" in caption and stamp > 1.0:
            ue.GameplayStatics.set_global_time_dilation(world, 8.0)
        elif phase == 2 and "预警" in caption:
            ue.SystemLibrary.execute_console_command(world, "shot showui", panel.get_owning_player())
        elif phase == 3 and "通行" in caption:
            pass
        elif phase == 4 and "渡口关闭" in caption:
            ue.log(f"GARDEN PIE passed, VAL ford closed at {stamp:.2f} {caption}")
            return True
        else:
            return False
        ue.log(f"GARDEN ford stage={phase} time={stamp:.2f} {caption}")
        phase += 1
    return False


def tick(_dt):
    global done
    if done:
        if not levels.is_in_play_in_editor():
            ue.unregister_slate_post_tick_callback(handle)
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    try:
        if time.monotonic() - started > 120:
            raise RuntimeError(f"Valley PIE timeout at {phase}")
        if levels.is_in_play_in_editor() and check():
            done = True
            levels.editor_request_end_play()
    except Exception:
        ue.log_error(traceback.format_exc())
        done = True
        if levels.is_in_play_in_editor():
            levels.editor_request_end_play()


ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
