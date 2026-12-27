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
    # A command-line editor can leave the Slate paint cache empty. Inspect
    # the actual viewport slot and verify pixels separately in the game.
    slot = ue.get_engine_subsystem(ue.GameViewportSubsystem).get_widget_slot(maps[0])
    for point in (slot.anchors.minimum, slot.anchors.maximum, slot.alignment):
        assert point.x == 0 and point.y == 1
    offsets = slot.offsets
    assert (offsets.left, offsets.top, offsets.right, offsets.bottom) == (24, -24, 260, 260)
    ue.log(f"GARDEN PIE {width}x{height} minimap {offsets}")

    pos, ray = player.deproject_screen_position_to_world(width / 2, height / 2)
    ground = pos - ray * (pos.z / ray.z)
    error = (ground - pawn.get_actor_location()).length()
    ue.log(f"GARDEN PIE center error cm {error}")
    assert error < 200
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
