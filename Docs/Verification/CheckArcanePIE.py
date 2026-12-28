"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


mixed = "-RealmMixedTerrainPIE" in ue.SystemLibrary.get_command_line()
mark = 0.0


def terrain_check(host, guest):
    global phase, mark

    def probe(player, action):
        ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestMixedTerrain " + action, player)
        return ue.SystemLibrary.get_console_variable_int_value("Realm.TestSurfaceSample")

    if phase == 5:
        assert (probe(host, "Read"), probe(guest, "Read")) == (0, 100)
        probe(host, "Setup")
    elif phase == 6:
        paid = probe(host, "Cast")
        if paid == -1:
            return False
        assert paid == 9, paid
        mark = ue.GameplayStatics.get_time_seconds(host.get_world())
        ue.log(f"GARDEN terrain paid={paid}")
    else:
        elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - mark
        assert elapsed < 4.5, (phase, elapsed)
        pair = (probe(host, "Read"), probe(guest, "Read"))
        assert host.observed_elements() == guest.observed_elements() == 0
        if phase == 7:
            assert pair[1] == 100, pair
            if pair[0] != 23 or elapsed < 0.45:
                return False
            probe(host, "Reveal")
        elif phase == 8:
            if pair != (23, 123):
                return False
            assert probe(host, "Eliminate") == 1
        elif phase == 9:
            if pair != (0, 100) or ue.GameplayStatics.get_game_state(host.get_world()).alive_count() != 4:
                return False
            ue.log(f"GARDEN PIE passed, mixed terrain cleared on both peers after {elapsed:.2f}s")
            return True
        ue.log(f"GARDEN terrain phase={phase} samples={pair} elapsed={elapsed:.2f}")
    phase += 1
    return False


phase = 0
last = 0
home = original = before = None


def check():
    global phase, last, home, original, before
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
            for i, civ in enumerate(['ARC' if mixed else 'EMR', 'TAI', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'EMR' if mixed else 'ARC')
        elif phase == 2:
            assert str(host.choice(1)) == ('EMR' if mixed else 'ARC')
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
    if mixed:
        last = frames
        return terrain_check(host, guest)
    assert host.observed_elements() == 0
    buildings = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmBuilding)
    units = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmUnit)

    def screen(point):
        return ue.GameplayStatics.project_world_to_screen(guest, point, False)

    if phase == 5:
        if len(buildings) != 2 or len(units) != 3:
            return False
        home = min((b.get_actor_location() for b in buildings), key=lambda p: p.y)
        original = {u.get_name() for u in units}
        guest.choose_building('ARC_B04')
        assert guest.confirm_building(screen(home + ue.Vector(1400, -1400, 0)))
        ue.log("GARDEN ARC guest ordered tower")
    elif phase == 6:
        if len(buildings) < 3:
            return False
        guest.choose_building('ARC_B03')
        assert guest.confirm_building(screen(home + ue.Vector(-1400, -1400, 0)))
        ue.log("GARDEN ARC guest ordered academy")
    elif phase == 7:
        if len(buildings) < 4:
            return False
        site = screen(home + ue.Vector(-1400, -1400, 0))
        guest.select_screen(site, site, False, False)
        assert guest.order_production('ARC_U03')
        ue.log(f"GARDEN ARC guest ordered apprentice, energy={guest.observed_elements()}")
    elif phase == 8:
        recruits = [u for u in units if u.get_name() not in original]
        if not recruits or guest.observed_elements() < 4:
            return False
        point = recruits[0].get_actor_location()
        pixel = screen(point)
        guest.select_screen(pixel, pixel, False, False)
        assert guest.get_selection_count() == 1
        before = guest.observed_elements()
        assert guest.cast_element_at(pixel)
        ue.log(f"GARDEN ARC guest cast rain at {before} energy")
    elif phase == 9:
        if guest.observed_elements() > before - 3:
            return False
        ue.log(f"GARDEN PIE passed, guest energy={guest.observed_elements()}, host energy={host.observed_elements()}")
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
