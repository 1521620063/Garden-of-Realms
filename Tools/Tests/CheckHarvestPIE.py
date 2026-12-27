"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_HarvestTest")


workers = []
payments = []
balance = 0


def check():
    global balance
    world = editor.get_game_world()
    mode = ue.GameplayStatics.get_game_mode(world)
    harvest = mode.get_component_by_class(ue.RealmHarvestComponent)
    wallet = harvest.get_economy(0)
    player = ue.GameplayStatics.get_player_controller(world, 0)
    if not workers:
        units = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)
        buildings = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)
        deposits = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmDeposit)
        assert len(units) == 3 and len(buildings) == len(deposits) == 2
        workers.extend(unit for unit in units if unit.get_actor_location().y > -2000)
        assert len(workers) == 2
        points = [player.project_world_location_to_screen(unit.get_actor_location(), False) for unit in workers]
        low = ue.Vector2D(min(p.x for p in points) - 25, min(p.y for p in points) - 25)
        high = ue.Vector2D(max(p.x for p in points) + 25, max(p.y for p in points) + 25)
        player.select_screen(low, high, False, False)
        assert player.get_selection_count() == 2
        mine = min(deposits, key=lambda d: d.get_actor_location().y)
        target = player.project_world_location_to_screen(mine.get_actor_location(), False)
        assert player.command_at(target, False, False) == ue.RealmOrderResult.ACCEPTED
        ue.GameplayStatics.set_global_time_dilation(world, 4.0)
        balance = wallet.get_balance()
        ue.log(f"GARDEN PIE assigned two workers at {balance}")
    after = wallet.get_balance()
    if after - balance >= 100:
        assert after - balance <= 102
        payments.append(after)
        ue.log(f"GARDEN PIE delivery {len(payments)} balance {after}")
    balance = after
    if len(payments) < 2:
        return False
    ue.log("GARDEN PIE passed")
    return True


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 90:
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
