"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
council = "-RealmCouncilPIE" in ue.SystemLibrary.get_command_line()

assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0


def check():
    global phase, last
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
    if host.countdown() > 0:
        assert len(units) == 0
    if (phase == 5 and len(units) < 15) or guest.countdown() != 0:
        return False

    def actors(pc):
        return ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)

    def remains(pc):
        return ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), 'CouncilRemnant')

    state = ue.GameplayStatics.get_game_state(guest.get_world())
    if phase == 5:
        if not guest.observed_balance() or state.alive_count() != 5:
            return False
        if council:
            for pc in (host, guest):
                sites = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                tree = next(b for b in sites if b.actor_has_tag('EMR_B01_Mesh'))
                parts = tree.get_components_by_class(ue.StaticMeshComponent)
                assert sum(p.component_has_tag('CouncilCrown') for p in parts) == 5
                assert sum(p.component_has_tag('CouncilSeat') for p in parts) == 7
                assert not remains(pc)
            ue.log('GARDEN council host and guest models ready')
        assert host.surrender()
        assert not host.surrender()
    elif phase == 6:
        if state.alive_count() != 4:
            return False
        assert not state.is_finished()
        assert host.observed_balance() == 0
        assert guest.observed_balance() >= 2000
        ue.log('GARDEN PIE host eliminated, four alive, host has no private view, guest still playing')
        assert guest.surrender()
    elif phase == 7:
        if state.alive_count() != 3 or len(actors(guest)):
            return False
        assert guest.observed_balance() == 0 and not state.is_finished()
        assert not guest.surrender()
        if council:
            assert not remains(host), 'Unobserved council revealed on host'
            props = remains(guest)
            assert len(props) == 1, len(props)
            parts = props[0].get_components_by_class(ue.StaticMeshComponent)
            beacon = next(p for p in parts if p.component_has_tag('CouncilBeacon'))
            if beacon.is_visible():
                return False
            ue.log('GARDEN council guest beacon off, no prop outside host vision')
            phase += 1
            last = frames
            return False
        ue.log('GARDEN PIE passed, guest surrendered, no live units on guest, three seats remain')
        return True
    elif phase == 8:
        if remains(guest):
            return False
        assert not remains(host)
        ue.log('GARDEN PIE passed, guest surrendered, no live units on guest, three seats remain')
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
