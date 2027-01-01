"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


mixed = "-RealmMixedTerrainPIE" in ue.SystemLibrary.get_command_line()
siege = mixed and "-RealmSiegeInterceptPIE" in ue.SystemLibrary.get_command_line()
mark = 0.0


def probe(player, action):
    ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestMixedTerrain " + action, player)
    return ue.SystemLibrary.get_console_variable_int_value("Realm.TestSurfaceSample")


def siege_check(host, guest):
    global phase, mark

    def warnings(action):
        ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestWarnings " + action, host)

    now = ue.GameplayStatics.get_time_seconds(host.get_world())
    elapsed = now - mark
    if phase == 5:
        assert (probe(host, "Read"), probe(guest, "Read")) == (0, 100)
        assert probe(host, "Setup") == 1, "Missing terrain setup for EMR host and FED guest"
        warnings("Setup")
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        mark = now
    elif phase == 6:
        if elapsed < 182:
            return False
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
        assert host.observed_areas() == guest.observed_areas() == 0
        if "-RealmAccessPIE" in ue.SystemLibrary.get_command_line():
            # Keep the attacks above the guest viewport regardless of the randomized seat order.
            origin = ue.GameplayStatics.get_player_pawn(host.get_world(), 0).get_actor_location()
            camera = ue.GameplayStatics.get_player_pawn(guest.get_world(), 0)
            camera.focus_ground(origin - ue.Vector(9500, 0, 0))
            ue.log(f"GARDEN warning camera host={origin} guest={camera.get_actor_location()}")
        warnings("Cast")
        warnings("Observe")
        mark = now
    else:
        # Seconds after launch, host / guest area counts, then local terrain samples.
        checkpoints = [
            (1.2, 4, 3, 0, 100),
            (4.0, 4, 3, 0, 100),
            (5.0, 4, 3, 0, 123),
            (6.5, 4, 3, 23, 123),
            (9.0, 2, 1, 0, 100),
            (11.5, 1, 0, 0, 100),
            (12.35, 0, 0, 0, 100),
            (14.0, 0, 0, 0, 100),
        ]
        due, *expected = checkpoints[phase - 7]
        if elapsed < due:
            return False
        actual = [host.observed_areas(), guest.observed_areas(), probe(host, "Read"), probe(guest, "Read")]
        assert elapsed < due + 0.35 and actual == expected, (phase, elapsed, actual, expected)
        assert host.observed_elements() == guest.observed_elements() == 0
        alive = ue.GameplayStatics.get_game_state(host.get_world()).alive_count()
        assert alive == (5 if phase < 11 else 4), (elapsed, alive)
        ue.log(f"GARDEN mixed siege phase={phase} elapsed={elapsed:.3f} peers={actual} alive={alive}")
        warnings("Observe")
        if phase == 7 and "-RealmAccessPIE" in ue.SystemLibrary.get_command_line():
            for player in (host, guest):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Terrain", player)
        if phase == 8:
            paid = probe(host, "Cast")
            assert paid == 9, paid
            ue.log(f"GARDEN terrain paid={paid}")
        elif phase == 9:
            probe(host, "Reveal")
        elif phase == 14:
            ue.log("GARDEN PIE passed, five seats local areas 4/2/1/0, guest 3/1/0, mixed siege")
            return True
    phase += 1
    return False


def tide_check(host, guest):
    global phase, mark
    now = ue.GameplayStatics.get_time_seconds(host.get_world())
    convoy = "-RealmConvoyPIE" in ue.SystemLibrary.get_command_line()
    station = "-RealmStationPIE" in ue.SystemLibrary.get_command_line()
    audio = station and "-RealmAudioPIE" in ue.SystemLibrary.get_command_line()

    def set_audio(player, level):
        ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAudio " + level, player)

    landed = convoy and "-RealmAfterLandingPIE" in ue.SystemLibrary.get_command_line()
    merge = landed and "-RealmLateMergePIE" in ue.SystemLibrary.get_command_line()
    late = landed or (convoy and "-RealmLateParkPIE" in ue.SystemLibrary.get_command_line())
    reopen = convoy and "-RealmReopenExitPIE" in ue.SystemLibrary.get_command_line()

    def sample(player, action):
        ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestConvoy " + action, player)
        return ue.SystemLibrary.get_console_variable_int_value("Realm.TestConvoySample")

    if phase == 5:
        mark = now
        for player in (host, guest):
            check_span(player, False)
        if audio:
            set_audio(host, "Mute")
            set_audio(guest, "Half")
        for player in (host, guest):
            ue.GameplayStatics.get_player_pawn(player.get_world(), 0).focus_ground(ue.Vector(0, 0, 0))
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
    else:
        elapsed = now - mark
        checkpoints = [(151, 0, "Fog"), (182, 1, "Terrain"), (227, 0, "Cleared")]
        if audio:
            checkpoints.insert(1, (155, 0, "Fog"))
        if convoy:
            checkpoints = [(182, 1, "Fog"), (216, 1, "Terrain"), (255, 0, "Cleared")]
        if late:
            checkpoints.insert(2, (229 if landed else 225, 0, None))
        if reopen:
            checkpoints[2:] = [(236, 0, None), (241, 0, None), (271, 0, "Cleared")]
        due, expected, stage = checkpoints[phase - 6]
        if elapsed < due:
            return False
        gates = tuple(probe(p, "Gate") for p in (host, guest))
        if late and phase == 8 and gates != (0, 0) and elapsed < due + 2:
            return False
        assert elapsed < due + 3 and gates == (expected, expected), (elapsed, gates)
        warning = not convoy and stage == "Fog"
        for player in (host, guest):
            check_span(player, bool(expected), warning)
        if reopen and stage is None:
            counts = tuple(sample(p, "Waiting") for p in (host, guest))
            ue.log(f"GARDEN convoy waiting elapsed={elapsed:.2f} gates={gates} counts={counts}")
            assert counts == (6, 6), counts
            if phase == 9:
                assert sample(host, "Release") == 2
                ue.log(f"GARDEN convoy both exits released elapsed={elapsed:.2f}")
            phase += 1
            return False
        if late and phase == 8:
            if landed:
                leaders = tuple(sample(p, "Landed") for p in (host, guest))
                if min(leaders) < (3 if merge else 1):
                    return False
                ue.log(f"GARDEN convoy landed before new orders elapsed={elapsed:.2f} counts={leaders}")
            assert sample(host, "Park") == 4
            ue.log(f"GARDEN late park after closure elapsed={elapsed:.2f} gates={gates}")
            phase += 1
            return False
        if station:
            captions = []
            playing = []
            for player in (host, guest):
                panels = [p for p in ue.ObjectIterator(ue.RealmTideWarning)
                          if p.get_world() == player.get_world() and p.is_in_viewport()]
                assert len(panels) == 1, len(panels)
                captions.append(panels[0].tide_caption())
                bells = [a for a in ue.ObjectIterator(ue.AudioComponent)
                         if a.get_world() == player.get_world() and a.is_playing()
                         and a.get_editor_property("sound") == panels[0].get_editor_property("station_bell")]
                playing.append(len(bells))
                if audio and bells:
                    volume = bells[0].get_editor_property("volume_multiplier")
                    ue.log(f"GARDEN station volume={volume:.3f}")
                    assert abs(volume - 0.35) < 0.001, volume
            ue.log(f"GARDEN station elapsed={elapsed:.2f} caption={captions} playing={playing}")
            label = {"Fog": "界潮预警", "Terrain": "旧路通行", "Cleared": "旧路关闭"}[stage]
            assert all(label in c and "桥下旧路" in c and "秒后" in c for c in captions), captions
            audible = stage == "Fog" and "-nosound" not in ue.SystemLibrary.get_command_line().lower()
            if audio:
                assert playing == ([0, 1] if phase == 6 else [0, 0]), playing
                if phase == 6:
                    set_audio(host, "Full")
                    set_audio(guest, "Mute")
            else:
                assert playing == [int(audible)] * 2, playing
        ue.log(f"GARDEN tide elapsed={elapsed:.2f} gates={gates}")
        if convoy:
            if phase == 6:
                assert sample(host, "Start") == 12
            else:
                action = "Below" if phase == 7 else "Clear"
                counts = tuple(sample(player, action) for player in (host, guest))
                ue.log(f"GARDEN convoy {action} counts={counts}")
                assert counts == (6, 6), counts
                if phase == 7 and "-RealmBlockedExitPIE" in ue.SystemLibrary.get_command_line():
                    if not late:
                        parked = sample(host, "Park")
                        narrow = reopen or "-RealmNarrowExitPIE" in ue.SystemLibrary.get_command_line()
                        assert parked == (8 if narrow else 4), parked
                        ue.log(f"GARDEN convoy parked={parked}")
                    for player, side in ((host, -1), (guest, 1)):
                        camera = ue.GameplayStatics.get_player_pawn(player.get_world(), 0)
                        camera.focus_ground(ue.Vector(-920, side * 4050, 0))
        for player in (host, guest):
            ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot " + stage, player)
        if phase == len(checkpoints) + 5:
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.log("GARDEN PIE passed, scheduled tide on both peers")
            return True
    phase += 1
    return False


def check_span(player, opened, warning=False):
    spans = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), 'BayBridgeSpan')
    assert len(spans) == 1, spans
    meshes = spans[0].get_components_by_class(ue.StaticMeshComponent)
    signals = [part for part in meshes if part.component_has_tag('BaySignal')]
    assert len(signals) == 2
    expected = 'MI_Aqua' if opened else 'MI_Clay'
    for lamp in signals:
        material = lamp.get_material(lamp.get_material_index('amber'))
        assert material.get_name() == expected, material
    face = "Go" if opened else "Warn" if warning else "Stop"
    for name in ("Frame", "Stop", "Warn", "Go"):
        parts = [part for part in meshes if part.component_has_tag("BayShutter" + name)]
        assert len(parts) == 2, (name, parts)
        banks = set()
        for part in parts:
            frame = part if name == "Frame" else part.get_attach_parent()
            assert frame.component_has_tag("BayShutterFrame")
            banks.add(round(frame.get_editor_property("relative_location").y))
            assert part.is_visible() == (name in ("Frame", face)), (face, name, part)
        assert banks == {-2925, 2925}, banks
    peer = "host" if player.has_authority() else "guest"
    ue.log(f"GARDEN shutters {peer} both banks={face} lamp={expected}")


def underpass_check(host, guest):
    global phase, mark
    now = ue.GameplayStatics.get_time_seconds(host.get_world())
    if phase == 5:
        for player in (host, guest):
            assert probe(player, "Gate") == 0
            check_span(player, False)
            ue.GameplayStatics.get_player_pawn(player.get_world(), 0).focus_ground(ue.Vector(400, 0, 0))
        assert probe(host, "Setup") == 1
        mark = now
    elif phase == 6:
        if now - mark > 2.0:
            gates = tuple(probe(p, "Gate") for p in (host, guest))
            assert gates == (1, 1), gates
        cost = probe(host, "Cast")
        if cost == -1:
            return False
        assert cost == 9, cost
        mark = now
    else:
        elapsed = now - mark
        gates = tuple(probe(p, "Gate") for p in (host, guest))
        pair = tuple(probe(p, "Read") for p in (host, guest))
        assert elapsed < 4.5, (phase, gates, pair)
        if phase == 7:
            if elapsed < 0.7:
                return False
            assert gates == (1, 1) and pair == (11, 112), (gates, pair)
            for player in (host, guest):
                check_span(player, True)
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Terrain", player)
            probe(host, "Close")
        elif phase == 8:
            if gates != (0, 0) or elapsed < 1.35:
                return False
            assert pair == (11, 112), pair
            for player in (host, guest):
                check_span(player, False)
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Fog", guest)
            assert probe(host, "Eliminate") == 1
        else:
            if pair != (0, 100) or ue.GameplayStatics.get_game_state(host.get_world()).alive_count() != 4:
                return False
            ue.log(f"GARDEN PIE passed, underpass layers isolated and cleared at {elapsed:.2f}s")
            return True
        ue.log(f"GARDEN underpass phase={phase} gates={gates} views={pair} elapsed={elapsed:.2f}")
    phase += 1
    return False


def terrain_check(host, guest):
    global phase, mark

    def capture(player, stage):
        ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot " + stage, player)

    if phase == 5:
        assert (probe(host, "Read"), probe(guest, "Read")) == (0, 100)
        camera = ue.GameplayStatics.get_player_pawn(host.get_world(), 0)
        if "-RealmBridgeTerrainPIE" in ue.SystemLibrary.get_command_line():
            camera.focus_ground(ue.Vector(500, 1750, 0))
        center = camera.get_actor_location()
        ue.GameplayStatics.get_player_pawn(guest.get_world(), 0).focus_ground(center)
        assert probe(host, "Setup") == 1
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
            capture(guest, "Fog")
            probe(host, "Reveal")
        elif phase == 8:
            if pair != (23, 123):
                return False
            capture(host, "Terrain")
            capture(guest, "Terrain")
            assert probe(host, "Eliminate") == 1
        elif phase == 9:
            if pair != (0, 100) or ue.GameplayStatics.get_game_state(host.get_world()).alive_count() != 4:
                return False
            capture(guest, "Cleared")
            ue.log(f"GARDEN PIE passed, terrain cleared on both peers after {elapsed:.2f}s")
            return True
        ue.log(f"GARDEN terrain phase={phase} samples={pair} elapsed={elapsed:.2f}")
    phase += 1
    return False


phase = 0
last = 0
home = original = before = None


def check():
    global phase, last, home, original, before
    watch_merge = phase == 8 and "-RealmLateMergePIE" in ue.SystemLibrary.get_command_line()
    if not watch_merge and (not siege or phase < 5) and frames - last < 20:
        return False
    if phase < 5:
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 0:
            host.choose(0, 'EMR' if siege else 'FED')
            for i, civ in enumerate(['ARC' if mixed else 'EMR', 'TAI', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'FED' if siege else 'EMR' if mixed else 'ARC')
        elif phase == 2:
            assert str(host.choice(1)) == ('FED' if siege else 'EMR' if mixed else 'ARC')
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
    if siege:
        return siege_check(host, guest)
    if mixed:
        last = frames
        if "-RealmTidePIE" in ue.SystemLibrary.get_command_line():
            return tide_check(host, guest)
        if "-RealmUnderpassPIE" in ue.SystemLibrary.get_command_line():
            return underpass_check(host, guest)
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
