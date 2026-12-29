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
        guest.set_computer_level(2, 2)
        assert "无法" in guest.notice()
        guest.ready(True)
    elif phase == 5:
        assert host.is_seat_ready(1) and guest.is_seat_ready(1)
        assert host.computer_level(2) == guest.computer_level(2) == 1
        host.ready(True)
    elif phase == 6:
        assert all(pc.is_seat_ready(i) for pc in pcs for i in (0, 1))
        host.set_computer_level(2, 2)
        host.set_computer_level(3, 0)
    elif phase == 7:
        for pc in pcs:
            assert [pc.computer_level(i) for i in range(5)] == [-1, -1, 2, 0, 1]
            assert not pc.is_seat_ready(0) and not pc.is_seat_ready(1)
            assert all(pc.is_seat_ready(i) for i in (2, 3, 4))
        ue.log("GARDEN PIE both views hard/easy/normal, both humans unready")
        host.configure_ai(4, False)
    elif phase == 8:
        assert choices(guest)[4] == "None"
        guest.choose(1, "NGT")
    elif phase == 9:
        assert choices(host) == choices(guest) and choices(guest)[1] == "NGT"
        ue.log("GARDEN PIE passed, release and reclaim " + str(choices(host)))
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
