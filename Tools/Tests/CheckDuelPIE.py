"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last_change = 0


def panel(kind):
    visible = [widget for widget in ue.ObjectIterator(kind) if widget.is_in_viewport()]
    assert len(visible) == 1, (kind, len(visible))
    return visible[0]


def check():
    global phase, last_change
    world = editor.get_game_world()
    game = ue.GameplayStatics
    if frames - last_change < 30:
        return False
    if phase == 0:
        panel(ue.RealmBootMenu).open_setup()
        phase = 1
    elif phase == 1:
        assert panel(ue.RealmMatchSetup).launch(True, 1)
        ue.log("GARDEN PIE chose EMR on east shore")
        phase = 2
    elif game.get_current_level_name(world) != "L_BAY":
        return False
    else:
        player = game.get_player_controller(world, 0)
        state = game.get_game_state(world)
        harvest = game.get_game_mode(world).get_component_by_class(ue.RealmHarvestComponent)
        seconds = game.get_time_seconds(world)
        if phase in (2, 5):
            buildings = game.get_all_actors_of_class(world, ue.RealmBuilding)
            units = game.get_all_actors_of_class(world, ue.RealmUnit)
            assert len(units) == 6 and len(buildings) == 4 and not state.is_finished()
            assert 2000 <= harvest.get_economy(0).get_balance() < 2010
            assert all(b.get_editor_property("hidden") == (b.get_actor_location().y < 0) for b in buildings)
            if phase == 5:
                ue.log("GARDEN PIE passed, fresh armies, fog, balance, east shore retained")
                return True
            deposits = [mine for mine in game.get_all_actors_of_class(world, ue.RealmDeposit)
                        if not mine.get_editor_property("hidden")]
            assert len(deposits) == 1, f"Opening mine visibility: {len(deposits)}"
            pixel = player.project_world_location_to_screen(deposits[0].get_actor_location(), False)
            workers = [u for u in units if u.get_actor_location().y > 20000]
            assert len(workers) == 2
            pick = player.project_world_location_to_screen(workers[0].get_actor_location(), False)
            player.select_screen(pick, pick, False, True)
            assert player.get_selection_count() == 2
            player.command_at(pixel, False, False)
            game.set_global_time_dilation(world, 5.0)
            phase = 3
        elif phase == 3:
            if seconds < 45:
                return False
            assert harvest.get_economy(0).get_balance() >= 2290
            assert len(game.get_all_actors_of_class(world, ue.RealmUnit)) > 6
            assert player.surrender()
            phase = 4
        elif phase == 4:
            assert state.is_finished() and state.winner() == 1
            assert panel(ue.RealmResult).rematch()
            ue.log(f"GARDEN PIE rematch from report after {seconds:.1f}s")
            phase = 5
    last_change = frames
    return False


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 150:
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
