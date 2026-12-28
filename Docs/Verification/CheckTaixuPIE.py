"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0
home = original = None
moved = set()


def check():
    global phase, last, home, original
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
            for i, civ in enumerate(['EMR', 'ARC', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'TAI')
        elif phase == 2:
            assert str(host.choice(1)) == 'TAI'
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
        guest.choose_building('TAI_B04')
        assert guest.confirm_building(screen(home + ue.Vector(1400, -1400, 0)))
    elif phase == 6:
        if len(buildings) < 3:
            return False
        guest.choose_building('TAI_B03')
        assert guest.confirm_building(screen(home + ue.Vector(-1400, -1400, 0)))
    elif phase == 7:
        if len(buildings) < 4:
            return False
        select(home + ue.Vector(-1400, -1400, 0))
        for _ in range(3):
            assert guest.order_production('TAI_U03')
    elif phase == 8:
        for unit in units:
            name = unit.get_name()
            if name in original or name in moved:
                continue
            select(unit.get_actor_location())
            assert '修为' in guest.get_selection_message()
            goal = home + ue.Vector(800, -1800 + len(moved) * 400, 0)
            guest.command_at(screen(goal), False, False)
            moved.add(name)
        if len(moved) < 3:
            return False
    elif phase == 9:
        trained = [u for u in units if u.get_name() in moved]
        if len(trained) != 3 or any(u.get_actor_location().x < home.x + 550 for u in trained):
            return False
        select(home + ue.Vector(1400, -1400, 0))
        guest.command_at(screen(home + ue.Vector(1400, -1400, 0)), False, False)
    elif phase in (10, 11, 12):
        expected = ('剑阵', '防御阵', '聚灵阵')[phase - 10]
        message = guest.get_selection_message()
        if expected not in message:
            return False
        ue.log("GARDEN TAI " + message)
        if phase < 12:
            guest.command_at(screen(home + ue.Vector(1400, -1400, 0)), False, False)
    elif phase == 13:
        disciple = next(u for u in units if u.get_name() in moved)
        select(disciple.get_actor_location())
        message = guest.get_selection_message()
        if '聚灵阵' not in message or '修为 0' in message:
            return False
        assert host.battle_seat() == 0 and '修为' not in host.get_selection_message()
        ue.log("GARDEN PIE passed, guest " + message + ", host " + host.get_selection_message())
        return True
    ue.log(f"GARDEN TAI completed phase {phase}")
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
