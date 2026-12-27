"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0

def check():
    global phase, last
    if frames - last < 20:
        return False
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
    host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
    def choices(pc):
        return [str(pc.choice(i)) for i in range(5)]
    if phase == 0:
        widgets = [w for w in ue.ObjectIterator(ue.RealmLobby) if w.is_in_viewport()]
        assert len(widgets) == 2, len(widgets)
        guest.choose(1, "ARC")
    elif phase == 1:
        assert choices(host)[1] == choices(guest)[1] == "ARC", (choices(host), choices(guest))
        host.choose(0, "FED")
        guest.choose(1, "FED")
    elif phase == 2:
        assert choices(host) == choices(guest) and choices(host)[:2] == ["FED", "ARC"]
        assert "归属" in guest.notice(), guest.notice()
        ue.log("GARDEN PIE conflict " + str(choices(guest)) + " " + guest.notice())
        guest.configure_ai(2, True)
    elif phase == 3:
        assert "无法" in guest.notice(), guest.notice()
        for index, name in enumerate(["TAI", "EMR", "None"], 2):
            host.configure_ai(index, True)
            host.choose(index, name)
    elif phase == 4:
        assert choices(host) == choices(guest) == ["FED", "ARC", "TAI", "EMR", "NGT"], (choices(host), choices(guest))
        ue.log("GARDEN PIE full " + str(choices(guest)))
        guest.ask_swap(1, 0)
    elif phase == 5:
        assert guest.pending_swap() == host.pending_swap() > 0
        assert choices(guest)[:2] == ["FED", "ARC"]
        host.answer_swap(host.pending_swap(), False)
    elif phase == 6:
        assert not guest.pending_swap() and choices(guest)[:2] == ["FED", "ARC"]
        host.ask_swap(0, 1)
    elif phase == 7:
        assert guest.pending_swap() == host.pending_swap() > 0
        guest.answer_swap(guest.pending_swap(), True)
    elif phase == 8:
        assert choices(host) == choices(guest) == ["ARC", "FED", "TAI", "EMR", "NGT"]
        ue.log("GARDEN PIE agreed " + str(choices(host)))
        guest.ask_swap(1, 4)
    elif phase == 9:
        assert guest.pending_swap() == host.pending_swap() > 0
        host.answer_swap(host.pending_swap(), True)
    elif phase == 10:
        assert choices(host) == choices(guest) == ["ARC", "NGT", "TAI", "EMR", "FED"]
        ue.log("GARDEN PIE AI " + str(choices(guest)))
        guest.ask_swap(1, 0)
    elif phase == 11:
        global requested_at
        assert guest.pending_swap() == host.pending_swap() > 0
        requested_at = time.monotonic()
    elif phase == 12:
        if guest.pending_swap() or host.pending_swap():
            return False
        elapsed = time.monotonic() - requested_at
        assert 18 <= elapsed < 22 and choices(host) == choices(guest) == ["ARC", "NGT", "TAI", "EMR", "FED"], elapsed
        ue.log(f"GARDEN PIE passed, expired after {elapsed:.2f}s from observation, intact " + str(choices(guest)))
        return True
    phase += 1
    last = frames
    return False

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
