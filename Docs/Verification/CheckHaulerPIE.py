"""Run on a two-player single-process listen server PIE with D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")
phase = last = 0
truck = None
host_truck = None


def pieces(actor, tag):
    return [part for part in actor.get_components_by_class(ue.StaticMeshComponent)
            if part.component_has_tag(tag)]


def check():
    global phase, last, truck, host_truck
    if phase < 5 and frames - last < 20:
        return False
    if phase < 5:
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 0:
            host.choose(0, 'TAI')
            for i, civ in enumerate(['EMR', 'ARC', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'FED')
        elif phase == 2:
            assert str(host.choice(1)) == 'FED'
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

    world = guest.get_world()
    if phase == 5:
        origin = ue.GameplayStatics.get_player_pawn(world, 0).get_actor_location()
        workers = [u for u in ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)
                   if len(pieces(u, "HaulerWheel")) == 6]
        if len(workers) != 2:
            return False
        truck = min(workers, key=lambda u: u.get_actor_location().x)
        point = truck.get_actor_location()
        host_truck = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                          if (u.get_actor_location() - point).length() < 5 and pieces(u, "HaulerCargo"))
        deposit = min(ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmDeposit),
                      key=lambda d: (d.get_actor_location() - point).length())
        pixel = ue.GameplayStatics.project_world_to_screen(guest, point, False)
        guest.select_screen(pixel, pixel, False, False)
        assert guest.get_selection_count() == 1, guest.get_selection_message()
        destination = ue.GameplayStatics.project_world_to_screen(guest, deposit.get_actor_location(), False)
        guest.command_at(destination, False, False)
        ue.log(f"GARDEN hauler ordered from {point} near {origin}")
        phase = 6
        return False
    assert not pieces(host_truck, "HaulerCargo")[0].is_visible(), "Host saw guest cargo"
    assert abs(pieces(host_truck, "HaulerHopper")[0].get_editor_property("relative_rotation").roll) < 1, "Host saw guest unloading"
    loaded = pieces(truck, "HaulerCargo")[0].is_visible()
    tilt = abs(pieces(truck, "HaulerHopper")[0].get_editor_property("relative_rotation").roll)
    if phase == 6 and loaded:
        phase = 7
        ue.log("GARDEN hauler guest full, host empty")
    elif phase == 7 and loaded and tilt > 35:
        phase = 8
        ue.log(f"GARDEN hauler guest tilt {tilt}, host level")
    elif phase == 8 and not loaded and guest.observed_balance() >= 2100:
        ue.log(f"GARDEN hauler passed balance={guest.observed_balance()}")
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
        if time.monotonic() - started > 52:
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
