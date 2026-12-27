"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Practice")


def check():
    world = editor.get_game_world()
    player = ue.GameplayStatics.get_player_controller(world, 0)
    pawn = player.get_controlled_pawn()
    assert isinstance(pawn, ue.RealmCameraPawn)
    camera = pawn.get_component_by_class(ue.CameraComponent)
    assert abs(camera.get_world_rotation().pitch + 55) < .01
    assert abs(camera.ortho_width - 10000) < 1
    width, height = player.get_viewport_size()
    assert width and height

    maps = [w for w in ue.ObjectIterator(ue.RealmMinimap) if w.is_in_viewport()]
    assert len(maps) == 1
    assert isinstance(player, ue.RealmPlayerController)
    units = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmUnit)
    buildings = ue.GameplayStatics.get_all_actors_of_class(world, ue.RealmBuilding)
    assert len(units) == 21 and len(buildings) == 1

    def project(actor):
        return player.project_world_location_to_screen(actor.get_actor_location(), False)

    def expect(count):
        actual = player.get_selection_count()
        ue.log(f"GARDEN PIE expected {count} selected {actual}")
        assert actual == count

    rifle = max((a for a in units if a.get_actor_location().y < 0), key=lambda a: a.get_actor_location().x)
    target = project(rifle)
    barracks = project(buildings[0])
    enemy = project(max(units, key=lambda a: a.get_actor_location().y))
    player.select_screen(enemy, enemy, False, False)
    expect(0)
    player.select_screen(target, target, False, False)
    expect(1)
    assert player.command_at(enemy, False, False) == ue.RealmOrderResult.ACCEPTED
    assert player.command_at(barracks, False, False) == ue.RealmOrderResult.ACCEPTED
    assert player.command_at(ue.Vector2D(width * .65, height * .72), True, True) == ue.RealmOrderResult.ACCEPTED
    player.select_screen(target, target, False, True)
    expect(15)
    player.select_screen(barracks, barracks, True, False)
    expect(16)
    player.select_screen(barracks, barracks, True, False)
    expect(15)
    player.select_screen(ue.Vector2D(width, height), ue.Vector2D(0, 0), False, False)
    expect(20)
    player.use_group(2, True, 1.0)
    player.select_screen(ue.Vector2D(10, 10), ue.Vector2D(10, 10), False, False)
    expect(0)
    rifle.destroy_actor()
    player.use_group(2, False, 2.0)
    expect(19)
    before = pawn.get_actor_location()
    player.use_group(2, False, 2.2)
    assert (pawn.get_actor_location() - before).length() > 1000
    ue.log("GARDEN PIE passed")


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
            if frames >= 90:
                check()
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
