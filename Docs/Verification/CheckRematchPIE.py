"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)

assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0


def check():
    global phase, last
    if phase not in (6, 11) and frames - last < 20:
        return False
    if phase == 11:
        live = [p for p in ue.ObjectIterator(ue.RealmPlayerController)
                if p.get_world() and p.is_local_controller() and not p.has_authority()
                and p.get_world().get_name().endswith('L_BAY')]
        if not live:
            raise AssertionError("Guest travelled before receiving its report")
        if live[0].has_result():
            assert ue.GameplayStatics.get_game_state(live[0].get_world()).winner() == 4
            if "-RealmReportPIE" in ue.SystemLibrary.get_command_line():
                ue.SystemLibrary.execute_console_command(live[0].get_world(), "Realm.TestReport", live[0])
            ue.log('GARDEN PIE guest received report after immediate R')
            phase = 7
            last = frames
        else:
            assert any(p.get_world() and p.is_local_controller() and p.has_authority()
                       and p.get_world().get_name().endswith('L_BAY')
                       for p in ue.ObjectIterator(ue.RealmPlayerController)), 'Host travelled before guest had a report'
        return False
    if phase in (7, 8, 9):
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 7:
            # A replicated room snapshot can arrive before the guest's BeginPlay.
            owners = [p.get_owning_player() for p in ue.ObjectIterator(ue.RealmLobby) if p.is_in_viewport()]
            if len(owners) < 2:
                return False
            assert len(owners) == 2 and host in owners and guest in owners
            for pc in pcs:
                assert [str(pc.choice(i)) for i in range(5)] == ['FED', 'EMR', 'ARC', 'TAI', 'NGT']
                assert not pc.is_seat_ready(0) and not pc.is_seat_ready(1)
                assert '失败' not in pc.notice()
            ue.log('GARDEN PIE returned with choices, no ready flags')
            ue.SystemLibrary.execute_console_command(host.get_world(), 'Net PktLag=0', host)
            guest.ready(True)
        if phase == 8:
            if not host.is_seat_ready(1):
                return False
            host.ready(True)
        if phase == 9:
            if not guest.is_seat_ready(0):
                return False
            host.launch()
        phase += 1
        last = frames
        return False
    if phase < 5:
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 0:
            host.choose(0, 'FED')
            for i, civ in enumerate(['ARC', 'TAI', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'EMR')
        elif phase == 2:
            assert str(host.choice(1)) == 'EMR'
            host.launch()
            assert '准备' in host.notice()
            guest.ready(True)
        elif phase == 3:
            assert host.is_seat_ready(1)
            host.ready(True)
        elif phase == 4:
            assert guest.is_seat_ready(0)
            ue.log("GARDEN PIE launching five seats")
            host.launch()
        phase += 1
        last = frames
        return False
    pcs = [p for p in ue.ObjectIterator(ue.RealmPlayerController)
           if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_BAY')]
    if len(pcs) != 2:
        return False
    host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
    if host.battle_seat() != 0 or guest.battle_seat() != 1:
        return False
    units = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
    if phase == 5 and host.countdown() > 0:
        assert len(units) == 0
    if (phase == 5 and len(units) < 15) or guest.countdown() != 0:
        return False

    state = ue.GameplayStatics.get_game_state(guest.get_world())
    if phase in (5, 10):
        if not guest.observed_balance() or state.alive_count() != 5:
            return False
        if phase == 10:
            assert host.observed_balance() >= 2000 and guest.observed_balance() >= 2000
            assert not guest.has_result() and not host.has_result()
            assert len(units) == 15
            ue.log('GARDEN PIE passed, fresh five-seat rematch with both clients and 15 units')
            return True
        ue.SystemLibrary.execute_console_command(host.get_world(), 'Net PktLag=400', host)
        ue.SystemLibrary.execute_console_command(host.get_world(), 'Realm.TestFinish', host)
    elif phase == 6:
        if not host.has_result():
            return False
        assert ue.GameplayStatics.get_game_state(host.get_world()).winner() == 4
        if "-RealmReportPIE" in ue.SystemLibrary.get_command_line():
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestReport", host)
        ue.log(f'GARDEN PIE early return, guest ready={guest.has_result()}')
        assert host.return_after_result()
        phase = 11
        return False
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
