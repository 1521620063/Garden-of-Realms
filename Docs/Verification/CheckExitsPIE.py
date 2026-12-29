"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0

origins = []
detour = "-RealmDetourPIE" in ue.SystemLibrary.get_command_line()
groups = "-RealmGroupPIE" in ue.SystemLibrary.get_command_line()
pause = "-RealmPausePIE" in ue.SystemLibrary.get_command_line()
selection_time = None
scouts = []
sites = []
clearance = [float("inf"), float("inf")]
crossed = [False, False]


def move_scout(player, scout, destination):
    pixel = ue.GameplayStatics.project_world_to_screen(player, scout.get_actor_location(), False)
    player.select_screen(pixel, pixel, False, False)
    assert player.get_selection_count() == 1, player.get_selection_message()
    player.command_at(ue.GameplayStatics.project_world_to_screen(player, destination, False), False, False)


def check():
    global phase, last, origins, selection_time
    if phase < 12 and frames - last < 20:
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
    if pause:
        # In each direction the other human must still be able to move a scout.
        turn = (phase - 5) // 2
        owner, peer = ((host, guest), (guest, host))[turn]
        if phase in (5, 7):
            owner.open_battle_menu()
            owner.open_battle_menu()
            panels = [p for p in ue.ObjectIterator(ue.RealmPause)
                      if p.get_world() == owner.get_world() and p.is_in_viewport()]
            assert len(panels) == 1 and panels[0].get_class().get_name() == "WBP_Pause_C"
            if "-RealmSavePIE" in ue.SystemLibrary.get_command_line():
                assert not any(p.get_world() == owner.get_world() and p.is_in_viewport()
                               for p in ue.ObjectIterator(ue.RealmSaveSlots))
                ue.SystemLibrary.execute_console_command(owner.get_world(), "Realm.TestNetworkSaveMenu", owner)
            assert not ue.GameplayStatics.is_game_paused(host.get_world())
            assert not ue.GameplayStatics.is_game_paused(guest.get_world())
            assert not any(p.get_world() == peer.get_world() and p.is_in_viewport()
                           for p in ue.ObjectIterator(ue.RealmPause))
            origin = ue.GameplayStatics.get_player_pawn(peer.get_world(), 0).get_actor_location()
            scout = next(u for u in ue.GameplayStatics.get_all_actors_of_class(peer.get_world(), ue.RealmUnit)
                         if abs(u.get_actor_location().x - origin.x - 1050) < 60
                         and abs(u.get_actor_location().y - origin.y) < 60)
            scouts.append(scout)
            origins.append(scout.get_actor_location())
            move_scout(peer, scout, origins[-1] + ue.Vector(0, 900, 0))
        else:
            travel = (scouts[-1].get_actor_location() - origins[-1]).length()
            if travel < 200:
                return False
            panel = next(p for p in ue.ObjectIterator(ue.RealmPause)
                         if p.get_world() == owner.get_world() and p.is_in_viewport())
            assert not ue.GameplayStatics.is_game_paused(host.get_world())
            panel.resume()
            assert not panel.is_in_viewport()
            ue.log(f"GARDEN menu seat={owner.battle_seat()} peer moved {travel:.1f} cm")
            if phase == 8:
                ue.log("GARDEN PIE passed, each local menu allowed movement on the other peer")
                return True
        phase += 1
        last = frames
        return False
    if groups:
        if selection_time is None:
            for player in (host, guest):
                player.select_screen(ue.Vector2D(0, 0), ue.Vector2D(1920, 1080), False, False)
                assert player.get_selection_count() == 5, player.get_selection_message()
                player.use_group(2, True, 1.0)
            selection_time = time.monotonic()
            return False
        if time.monotonic() - selection_time < 0.5:
            return False
        for player, nation in ((host, "FED"), (guest, "ARC")):
            ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestGroupChoice " + nation + "_U01", player)
            assert player.get_selection_count() == 2, player.get_selection_message()
            player.use_group(2, False, 3.0)
            assert player.get_selection_count() == 5, player.get_selection_message()
            ue.log(f"GARDEN {nation} workers 2 of 5, saved group recalled")
        ue.log("GARDEN PIE passed, host and guest filtered their own workers")
        return True
    if phase == 5:
        for player, seat, nation in ((host, 0, "FED"), (guest, 1, "ARC")):
            bars = [bar for bar in ue.ObjectIterator(ue.RealmPracticeBar)
                    if bar.get_world() == player.get_world() and bar.is_in_viewport()]
            assert len(bars) == 1 and bars[0].get_class().get_name() == "WBP_BattleHUD_C"
            hud = bars[0].get_editor_property("hud")
            actual = hud.get_editor_property("seat")
            if actual == 255:
                ue.log(f"GARDEN waiting for HUD seat={seat} at frame={frames}")
                return False
            assert actual == seat, (seat, actual)
            assert str(hud.get_editor_property("civilization")) == nation
            resources = hud.get_editor_property("resources")
            assert f"庭晶 {player.observed_balance()}　" in resources, resources
            ue.log(f"GARDEN HUD seat={seat} nation={nation} {resources}")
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
    elif phase == 11:
        centers = []
        for player, origin in zip((host, guest), origins):
            buildings = ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmBuilding)
            target = origin + retry_offset(origin)
            site = next((b.get_actor_location() for b in buildings if abs(b.get_actor_location().x - target.x) <= 210
                         and abs(b.get_actor_location().y - target.y) <= 110), None)
            if site is None:
                return False
            centers.append(site)
        if not detour:
            ue.log("GARDEN PIE passed, both exits and both turns rejected and legal retry built on both peers")
            return True
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
        sites.extend(centers)
        for player, origin, site in zip((host, guest), origins, sites):
            units = ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
            scout = next(u for u in units if abs(u.get_actor_location().x - origin.x - 1050) < 60
                         and abs(u.get_actor_location().y - origin.y) < 60)
            scouts.append(scout)
            # Cross along Y. The X approach may end inside the starting refinery.
            move_scout(player, scout, site + ue.Vector(0, 1250, 0))
        ue.log(f"GARDEN detour start sites={sites}")
    elif phase == 12:
        for scout, site in zip(scouts, sites):
            delta = scout.get_actor_location() - site
            if abs(delta.x) > 10 or abs(delta.y - 1250) > 10:
                if frames - last > 1000:
                    raise AssertionError(f"Staging failed near {site}, offset={delta}")
                return False
        for player, scout, site in zip((host, guest), scouts, sites):
            move_scout(player, scout, site - ue.Vector(0, 1250, 0))
        ue.log("GARDEN detour both scouts ordered across completed buildings")
    else:
        arrived = True
        for i, (scout, site) in enumerate(zip(scouts, sites)):
            delta = scout.get_actor_location() - site
            clearance[i] = min(clearance[i], max(abs(delta.x) - 400, abs(delta.y) - 300))
            crossed[i] |= abs(delta.y) < 300
            assert clearance[i] >= 104, (i, delta, clearance)
            arrived &= abs(delta.x) < 10 and abs(delta.y + 1250) < 10
            if frames - last > 1000 and not arrived:
                raise AssertionError(f"Detour failed near {site}, offset={delta}")
        if not arrived:
            return False
        assert all(crossed), crossed
        ue.log(f"GARDEN PIE passed, both scouts detoured around B03, sampled clearance cm={clearance}")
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
