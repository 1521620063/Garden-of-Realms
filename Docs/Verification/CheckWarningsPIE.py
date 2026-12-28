"""Capture simultaneous warnings in the four- or five-seat BAY preview with standalone PIE."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")
five = "-RealmFiveUltimatesPIE" in ue.SystemLibrary.get_command_line()
finish = five and "-RealmSiegeFinishPIE" in ue.SystemLibrary.get_command_line()
siege = finish or (five and "-RealmSiegeInterceptPIE" in ue.SystemLibrary.get_command_line())
third_party = siege or (five and "-RealmThirdPartyPIE" in ue.SystemLibrary.get_command_line())
phase = 0
started = time.monotonic()
mark = 0.0
done = False
origin = None
measure = five and "-RealmMeasureWarnings" in ue.SystemLibrary.get_command_line()
samples = []


def check():
    global phase, mark, origin
    if phase == 0:
        for gate in ue.ObjectIterator(ue.RealmMatchTravel):
            world = gate.get_world()
            if world and world.get_name().endswith("L_Boot") and "UEDPIE" in world.get_path_name():
                assert gate.launch_bay_preview(5 if five else 4, five)
                phase = 1
                return False
        return False
    pc = next((p for p in ue.ObjectIterator(ue.RealmPlayerController)
               if p.is_local_controller() and p.get_world() and p.get_world().get_name().endswith("L_BAY")), None)
    if not pc:
        return False
    world = pc.get_world()
    camera = ue.GameplayStatics.get_player_pawn(world, 0)
    if not camera:
        return False
    now = ue.GameplayStatics.get_time_seconds(world)
    elapsed = now - mark

    def run(cmd):
        ue.SystemLibrary.execute_console_command(world, cmd, pc)

    if measure and 3 <= phase <= 10:
        samples.append((time.perf_counter_ns(), round(elapsed * 1_000_000), pc.observed_areas()))

    if phase == 1 and now > 1.0:
        origin = camera.get_actor_location()
        run("Realm.TestWarnings Setup")
        ue.GameplayStatics.set_global_time_dilation(world, 5.0)
        mark = now
    elif phase == 2 and elapsed > 182.0:
        ue.GameplayStatics.set_global_time_dilation(world, 1.0)
        assert pc.observed_areas() == 0
        camera.focus_ground(origin)
        run("Realm.TestWarnings Cast")
        if measure:
            samples.append((time.perf_counter_ns(), 0, pc.observed_areas()))
        mark = now
    elif phase == 3 and elapsed > 1.0:
        assert pc.observed_areas() == (4 if five else 3), pc.observed_areas()
        if not measure:
            run("shot showui")
    elif phase == 4 and elapsed > 2.0:
        camera.focus_ground(ue.Vector(0, 0, 0))
    elif phase == 5 and elapsed > 3.0:
        assert pc.observed_areas() == (4 if five else 3)
        if not measure:
            run("shot showui")
    elif phase == 6 and elapsed > 5.0:
        camera.focus_ground(origin)
    elif phase == 7 and elapsed > (8.8 if siege else 8.4):
        assert pc.observed_areas() == (3 if five and not third_party else 2), pc.observed_areas()
        if not measure:
            run("shot showui")
    elif phase == 8 and elapsed > 11.4:
        assert pc.observed_areas() == (2 if five and not third_party else 1), pc.observed_areas()
    elif phase == 9 and elapsed > 12.4:
        assert not pc.observed_areas()
        if not five:
            ue.log("GARDEN PIE passed, standalone overlapping warnings 3/2/1/0")
            return True
    elif phase == 10 and elapsed > 14.0:
        assert not pc.observed_areas()
        run("Realm.TestWarnings Observe")
        if measure:
            # Keep logging and screenshot readback outside the measured interval.
            for offset in range(1, len(samples), 40):
                rows = []
                for i in range(offset, min(offset + 40, len(samples))):
                    stamp, elapsed_us, areas = samples[i]
                    rows.append(f"{stamp - samples[i - 1][0]},{elapsed_us},{areas}")
                ue.log(f"GARDEN warning frames {offset} " + " ".join(rows))
            ue.log(f"GARDEN warning samples {len(samples) - 1}")
        if not finish:
            counts = "4/2/1/0" if third_party else "4/3/2/0"
            ue.log(f"GARDEN PIE passed, five seats local areas {counts}")
            return True
        run("Realm.TestWarnings Finish")
        mark = now
    elif phase == 11 and elapsed > 5.0:
        assert not pc.has_result()
        run("Realm.TestWarnings Observer")
        if not measure:
            run("shot showui")
    elif phase == 12 and pc.has_result():
        state = ue.GameplayStatics.get_game_state(world)
        assert state.is_finished() and state.winner() == 4 and state.alive_count() == 1
        run("Realm.TestWarnings Result")
        mark = now
    elif phase == 13 and elapsed > 0.6:
        panels = [w for w in ue.ObjectIterator(ue.RealmResult) if w.get_world() == world and w.is_in_viewport()]
        assert pc.has_result() and len(panels) == 1
        run("Realm.TestWarnings Frozen")
        if not measure:
            run("shot showui")
        mark = now
    elif phase == 14 and elapsed > 0.5:
        ue.log("GARDEN PIE passed, five-seat siege result")
        return True
    else:
        return False
    if five and 2 <= phase < 10:
        run("Realm.TestWarnings Observe")
    ue.log(f"GARDEN warning phase {phase} time {now:.1f} areas {pc.observed_areas()}")
    phase += 1
    return False


def tick(_dt):
    global done
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > (20 if phase == 0 else 120):
            raise RuntimeError(f"Warning PIE timeout at {phase}")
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
