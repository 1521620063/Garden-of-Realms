"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)

assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0
origin = None
tracker = None


def check():
    global phase, last, origin, tracker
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
    if len(units) < 15 or guest.countdown() != 0:
        return False

    def actors(pc):
        return ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)

    if not guest.observed_balance() or len(actors(guest)) < 3 or ue.GameplayStatics.get_game_state(guest.get_world()).alive_count() != 5:
        return False
    if phase == 5:
        assert len(actors(guest)) == 3 and len(actors(host)) == 15
        assert host.observed_balance() >= 2000 and guest.observed_balance() >= 2000
        assert ue.GameplayStatics.get_game_state(guest.get_world()).alive_count() == 5
        a, b = [ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).get_actor_location() for pc in (host, guest)]
        tracker = min(actors(host), key=lambda u: ue.MathLibrary.vector_distance(u.get_actor_location(), a))
        origin = tracker.get_actor_location()
        assert ue.MathLibrary.vector_distance(origin, a) < 1300, origin
        tracker.set_actor_location(b + ue.Vector(1200, 550, 0), False, False)
        ue.log('GARDEN PIE five alive, guest sees three own units, seat wallets populated')
    elif phase == 6:
        if len(actors(guest)) != 4:
            return False
        ue.log('GARDEN PIE enemy entered vision, guest sees four units')
        tracker.set_actor_location(origin, False, False)
    elif phase == 7:
        if len(actors(guest)) != 3:
            return False
        assert len(actors(host)) == 15
        ue.log('GARDEN PIE passed, enemy left vision, guest sees three units, server still owns fifteen')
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
