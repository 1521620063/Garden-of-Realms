"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


retreat_card_test = "-RealmRetreatCardPIE" in ue.SystemLibrary.get_command_line()
defense_test = "-RealmTaixuDefensePIE" in ue.SystemLibrary.get_command_line()
military_test = "-RealmTaixuMilitaryPIE" in ue.SystemLibrary.get_command_line()
start_age = 0
swords = {}
phase = 0
last = 0
home = original = None
moved = set()


def check():
    global phase, last, home, original, start_age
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

    def click(tag):
        ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestRosterChoice " + tag, guest)

    def select(point):
        pixel = screen(point)
        guest.select_screen(pixel, pixel, False, False)
        assert guest.get_selection_count() == 1

    if phase == 5:
        if len(buildings) != 2 or len(units) != 3:
            return False
        home = min((b.get_actor_location() for b in buildings), key=lambda p: p.y)
        original = {u.get_name() for u in units}
        if retreat_card_test:
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        elif defense_test or military_test:
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
            mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
            mine = min(mines, key=lambda m: ue.MathLibrary.vector_distance(m.get_actor_location(), home))
            for worker in units:
                if worker.get_actor_location().y > home.y + 2000:
                    select(worker.get_actor_location())
                    guest.command_at(screen(mine.get_actor_location()), False, False)
        guest.choose_building('TAI_B04')
        assert guest.confirm_building(screen(home + ue.Vector(1400, -1400, 0)))
    elif retreat_card_test:
        if phase == 6:
            if len(buildings) < 3:
                return False
            select(home + ue.Vector(1400, -1400, 0))
        elif phase == 7:
            def summary(player):
                bars = [bar for bar in ue.ObjectIterator(ue.RealmAbilityBar)
                        if bar.get_world() == player.get_world() and bar.is_in_viewport()]
                assert len(bars) == 1, len(bars)
                return bars[0].ability_summary()

            card = summary(guest)
            ue.log("GARDEN retreat card " + card.replace("\n", " "))
            assert "切阵免费" in card and "闭关完成消耗 100 修为" in card, card
            assert "闭关 20 秒可中断" in card and "中断闭关保留修为" in card, card
            assert "无消耗" not in card and "闭关" not in summary(host), card
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Retreat", guest)
            ue.log("GARDEN PIE passed, guest retreat cost and interruption")
            return True
    elif phase == 6:
        if len(buildings) < 3:
            return False
        guest.choose_building('TAI_B03')
        assert guest.confirm_building(screen(home + ue.Vector(-1400, -1400, 0)))
    elif phase == 7:
        if len(buildings) < 4:
            return False
        select(home + ue.Vector(-1400, -1400, 0))
        for i in range(3):
            assert guest.order_production('TAI_U04' if military_test and i == 2 else 'TAI_U03')
    elif phase == 8:
        for unit in units:
            name = unit.get_name()
            if name in original or name in moved:
                continue
            select(unit.get_actor_location())
            assert '修为' in guest.get_selection_message()
            if military_test:
                message = guest.get_selection_message()
                key = "破罡" if "破罡" in message else "剑气"
                assert ("破罡 5 秒" if key == "破罡" else "剑气至多 3 人") in message, message
                swords[key] = name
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
        if not defense_test and not military_test:
            ue.log("GARDEN PIE passed, guest " + message + ", host " + host.get_selection_message())
            return True
        click("TAI_B06")
        assert guest.confirm_building(screen(home + ue.Vector(-1800, 1000, 0)))
    elif phase == 14:
        if len(buildings) < 5:
            return False
        select(home + ue.Vector(-1900, 900, 0))
    elif military_test:
        def sword(key):
            return next(u.get_actor_location() for u in units if u.get_name() == swords[key])

        if phase == 15:
            click("TAI_T04")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 16:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 84 or guest.observed_balance() < 1350:
                return False
            assert guest.observed_studies() == 1
            click("TAI_T05")
            click("TAI_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 17:
            if len(buildings) < 6 or guest.observed_studies() != 2 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 18:
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 19:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("TAI_T06")
        elif phase == 20:
            if guest.observed_studies() != 3:
                return False
            select(sword("破罡"))
            assert "破罡 7 秒" in guest.get_selection_message(), guest.get_selection_message()
            ue.log("GARDEN TAI " + guest.get_selection_message())
            select(sword("剑气"))
            assert "剑气至多 4 人" in guest.get_selection_message(), guest.get_selection_message()
            assert guest.cast_element_at(screen(sword("剑气") + ue.Vector(0, -600, 0)))
        elif phase == 21:
            message = guest.get_selection_message()
            if "冷却" not in message:
                return False
            assert "剑气至多 4 人" in message and "聚灵阵" in message, message
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest " + message)
            return True
    elif phase == 15:
        click("TAI_T07")
        click("Age2")
        click("TAI_B05")
        assert guest.confirm_building(screen(home + ue.Vector(2300, -1400, 0)))
        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
    elif phase == 16:
        if len(buildings) < 6 or ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 84 or guest.observed_balance() < 1400:
            return False
        select(home + ue.Vector(2300, -1400, 0))
        assert "伤害 35" in guest.get_selection_message(), guest.get_selection_message()
        select(home + ue.Vector(-1900, 900, 0))
    elif phase == 17:
        click("TAI_T08")
        click("TAI_B07")
        assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
    elif phase == 18:
        if len(buildings) < 7 or guest.observed_studies() != 2 or guest.observed_balance() < 490:
            return False
        select(home + ue.Vector(2300, -1400, 0))
        assert "伤害 42" in guest.get_selection_message(), guest.get_selection_message()
        ue.log("GARDEN TAI " + guest.get_selection_message())
        click("TAI_B09")
        assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
    elif phase == 19:
        if len(buildings) < 8 or guest.observed_balance() < 1800:
            return False
        select(home + ue.Vector(-1900, 900, 0))
    elif phase == 20:
        click("Age3")
        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
    elif phase == 21:
        if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
            return False
        click("TAI_T09")
    elif phase == 22:
        if guest.observed_studies() != 3:
            return False
        select(home + ue.Vector(1800, 1400, 0))
        assert "已减速空军增伤 25%" in guest.get_selection_message(), guest.get_selection_message()
        assert host.observed_studies() == 0
        ue.log("GARDEN PIE passed, guest Taixu tower 35 to 42 under formation, 25 percent against slowed air")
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
        if time.monotonic() - started > (250 if defense_test or military_test else 155):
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
