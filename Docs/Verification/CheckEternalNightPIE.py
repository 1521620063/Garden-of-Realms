"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0
home = original = None
tracker = origin = None


def check():
    global phase, last, home, original, tracker, origin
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
            for i, civ in enumerate(['EMR', 'ARC', 'TAI'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'TAI'
            guest.choose(1, 'NGT')
        elif phase == 2:
            assert str(host.choice(1)) == 'NGT'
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
    if guest.battle_seat() != 1 or guest.countdown() or guest.observed_balance() <= 0:
        return False
    assert host.observed_elements() == 0
    buildings = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmBuilding)
    units = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmUnit)

    def screen(point):
        return ue.GameplayStatics.project_world_to_screen(guest, point, False)

    def select(point):
        pixel = screen(point)
        guest.select_screen(pixel, pixel, False, False)
        assert guest.get_selection_count() == 1

    if phase == 5:
        if len(buildings) != 2 or len(units) != 3:
            return False
        home = min((b.get_actor_location() for b in buildings), key=lambda p: p.y)
        original = {u.get_name() for u in units}
        guest.choose_building('NGT_B04')
        assert guest.confirm_building(screen(home + ue.Vector(1400, -1400, 0)))
    elif phase == 6:
        if len(buildings) < 3:
            return False
        guest.choose_building('NGT_B03')
        assert guest.confirm_building(screen(home + ue.Vector(-1400, -1400, 0)))
    elif phase == 7:
        if len(buildings) < 4:
            return False
        select(home + ue.Vector(-1400, -1400, 0))
        assert guest.order_production('NGT_U05')
    elif phase == 8:
        flak = next((u for u in units if u.get_name() not in original), None)
        if not flak:
            return False
        select(flak.get_actor_location())
        guest.command_at(screen(home + ue.Vector(1400, -2400, 0)), False, False)
    elif phase == 9:
        goal = home + ue.Vector(1400, -2400, 0)
        if not any(ue.MathLibrary.vector_distance(u.get_actor_location(), goal) < 100 for u in units):
            return False
        # Move the host's existing scout into firing range on the server. Combat
        # and the ground-only scout's target choice still run in the simulation.
        start = ue.GameplayStatics.get_player_pawn(host.get_world(), 0).get_actor_location()
        army = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
        tracker = min(army, key=lambda u: ue.MathLibrary.vector_distance(u.get_actor_location(), start))
        origin = tracker.get_actor_location()
        assert ue.MathLibrary.vector_distance(start, origin) < 1300
        tracker.set_actor_location(home + ue.Vector(1400, -3100, 0), False, False)
        select(home + ue.Vector(1400, -1400, 0))
        assert "已入库 0 盏" in guest.get_selection_message()
    elif phase == 10:
        if "已入库 1 盏" not in guest.get_selection_message():
            return False
        ue.log("GARDEN NGT " + guest.get_selection_message())
        tracker.set_actor_location(origin, False, False)
        assert '入库' not in host.get_selection_message()
        guest.command_at(screen(home + ue.Vector(1400, -1400, 0)), False, False)
    elif phase == 11:
        if len(units) != 3 or '已入库 0 盏' not in guest.get_selection_message():
            return False
        assert guest.cancel_production()
    elif phase == 12:
        if '已入库 1 盏' not in guest.get_selection_message():
            return False
        guest.command_at(screen(home + ue.Vector(1400, -1400, 0)), False, False)
    elif phase == 13:
        if len(units) != 4 or '已入库 0 盏' not in guest.get_selection_message():
            return False
        exit_point = home + ue.Vector(1400, -850, 0)
        assert any(ue.MathLibrary.vector_distance(u.get_actor_location(), exit_point) < 50 for u in units)
        assert host.battle_seat() == 0 and "入库" not in host.get_selection_message()
        ue.log("GARDEN PIE passed, guest recovered, cancelled, reformed one archer, host " + host.get_selection_message())
        return True
    ue.log(f"GARDEN NGT completed phase {phase}")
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
        if time.monotonic() - started > 155:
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
