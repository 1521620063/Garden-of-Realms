"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_ScoutTest")


phase = 0
enemies = []
scout = None
base = None


def check():
    global phase, scout, base
    world = editor.get_game_world()
    player = ue.GameplayStatics.get_player_controller(world, 0)

    def command(y):
        point = player.project_world_location_to_screen(ue.Vector(0, y, 0), False)
        assert player.command_at(point, False, False) == ue.RealmOrderResult.ACCEPTED

    def expect(shown, building):
        actual = sum(not unit.get_editor_property("hidden") for unit in enemies)
        visible_base = not base.get_editor_property("hidden")
        ue.log(f"GARDEN PIE enemies {actual}, post {visible_base}")
        assert actual == shown and visible_base == building

    if phase == 0:
        units = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)
        ue.log(f"GARDEN PIE roster {len(units)}")
        assert len(units) == 3
        scout = min(units, key=lambda unit: unit.get_actor_location().y)
        enemies.extend(unit for unit in units if unit != scout)
        base = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)[0]
        expect(0, False)
        width, height = player.get_viewport_size()
        player.select_screen(ue.Vector2D(0, 0), ue.Vector2D(width, height), False, False)
        assert player.get_selection_count() == 1
        ue.GameplayStatics.set_global_time_dilation(world, 2.0)
        command(450)
        phase = 1
    y = scout.get_actor_location().y
    if phase == 1 and y >= -1700:
        expect(1, False)
        phase = 2
    if phase == 2 and y >= 440:
        expect(2, True)
        command(-3400)
        phase = 3
    if phase == 3 and y <= -3300:
        expect(0, False)
        ue.log("GARDEN PIE passed")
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
