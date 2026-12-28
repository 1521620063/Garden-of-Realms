"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0

origins = []


def check():
    global phase, last, origins
    if frames - last < 20:
        return False
    if phase < 5:
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 0:
            host.choose(0, 'FED')
            for i, civ in enumerate(['EMR', 'TAI', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'ARC')
        elif phase == 2:
            assert str(host.choice(1)) == 'ARC'
            guest.ready(True)
        elif phase == 3:
            assert host.is_seat_ready(1)
            host.ready(True)
        else:
            assert guest.is_seat_ready(0)
            host.launch()
        phase += 1
        last = frames
        return False

    pcs = [p for p in ue.ObjectIterator(ue.RealmPlayerController)
           if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_BAY')]
    if len(pcs) != 2:
        return False
    host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
    if guest.battle_seat() != 1 or guest.countdown() or guest.observed_balance() <= 0:
        return False
    if phase == 5:
        origins = [ue.GameplayStatics.get_player_pawn(p.get_world(), 0).get_actor_location() for p in (host, guest)]
        assert origins[0] != origins[1]
        ue.log(f"GARDEN origins host={origins[0]} guest={origins[1]}")
        for player, building in ((host, "FED_B03"), (guest, "ARC_B03")):
            player.choose_building(building)

    def retry_offset(origin):
        # Build inland. At the salt flats the old -Y retry overlaps the quay.
        return ue.Vector(-1400, 1400 if origin.y > 0 else -1400, 0)

    def attempt(offset):
        results = []
        for player, origin in zip((host, guest), origins):
            local = retry_offset(origin) if phase == 9 else offset
            if local is None:
                local = ue.Vector(-2600 if phase == 7 else 2800, -1200 if origin.y > 0 else 1200, 0)
            pixel = ue.GameplayStatics.project_world_to_screen(player, origin + local, False)
            results.append(player.confirm_building(pixel))
        return results

    if phase in (5, 6):
        if phase == 6:
            if "等待房主" in guest.get_selection_message():
                return False
            assert "须保留出口" in guest.get_selection_message(), guest.get_selection_message()
        assert attempt(ue.Vector(-1600 if phase == 5 else 1600, 0, 0)) == [False, True]
        assert "须保留出口" in host.get_selection_message(), host.get_selection_message()
        assert "等待房主" in guest.get_selection_message(), guest.get_selection_message()
        ue.log(f"GARDEN exit attempt {phase} host={host.get_selection_message()} guest={guest.get_selection_message()}")
    elif phase in (7, 8, 9):
        if "等待房主" in guest.get_selection_message():
            return False
        expected = "须保留出口" if phase == 7 else "须保留道路"
        assert expected in guest.get_selection_message(), guest.get_selection_message()
        ue.log(f"GARDEN guest exit response={guest.get_selection_message()}")
        if phase < 9:
            assert attempt(None) == [False, True]
            assert "须保留道路" in host.get_selection_message(), host.get_selection_message()
            ue.log(f"GARDEN protected turn {phase} host={host.get_selection_message()}")
            phase += 1
            last = frames
            return False
        assert attempt(None) == [True, True]
        ue.log(f"GARDEN legal retry host={host.get_selection_message()} guest={guest.get_selection_message()}")
    elif phase == 10:
        if "等待房主" in guest.get_selection_message():
            return False
        assert "开始施工" in guest.get_selection_message(), guest.get_selection_message()
        ue.log(f"GARDEN retry feedback guest={guest.get_selection_message()}")
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 4.0)
    else:
        for player, origin in zip((host, guest), origins):
            buildings = ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmBuilding)
            target = origin + retry_offset(origin)
            if not any(abs(b.get_actor_location().x - target.x) <= 210
                       and abs(b.get_actor_location().y - target.y) <= 110 for b in buildings):
                return False
        ue.log("GARDEN PIE passed, both exits and both turns rejected and legal retry built on both peers")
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
        if time.monotonic() - started > 95:
            raise RuntimeError("PIE timeout in phase %s" % phase)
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
