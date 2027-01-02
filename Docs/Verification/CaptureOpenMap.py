"""Capture the playable five-seat field in an isolated Development Editor PIE session."""
import time
import traceback
from pathlib import Path
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert levels.load_level('/Game/Maps/L_Boot')
out = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / 'Screenshots' / 'WindowsEditor'
started = time.monotonic()
launched = done = False
frame = 0
actions = {1: 'Focus', 65: 'Home', 85: 'Overlook', 125: 'Ridge',
           135: 'Overlook1', 165: 'Saddle', 175: 'Overlook2', 205: 'Crescent', 750: 'Overview', 801: 'Field'}
for i in range(25):
    actions[225 + i * 20] = f'Aim{i}'
    actions[241 + i * 20] = f'Tile{i:02}'


def check():
    global launched, frame
    if not launched:
        for travel in ue.ObjectIterator(ue.RealmMatchTravel):
            world = travel.get_world()
            if world and 'UEDPIE' in world.get_path_name() and world.get_name().endswith('L_Boot'):
                assert travel.launch_skirmish('OPEN', 5, 'FED', 0)
                launched = True
                break
        return False
    for pc in ue.ObjectIterator(ue.RealmPlayerController):
        world = pc.get_world()
        if not world or not pc.is_local_controller() or not world.get_name().endswith('L_OPEN'):
            continue
        if ue.GameplayStatics.get_time_seconds(world) < 1:
            continue
        frame += 1
        if frame in actions:
            ue.log('GARDEN capture ' + actions[frame])
            ue.SystemLibrary.execute_console_command(world, 'Realm.InspectOpenMap ' + actions[frame], pc)
        if frame > 825:
            for key in ['Home', 'Ridge', 'Saddle', 'Crescent', 'Field'] + [f'Tile{i:02}' for i in range(25)]:
                path = out / ('Open' + key + '.png')
                assert path.is_file() and path.stat().st_mtime >= stamp, str(path)
            ue.log('GARDEN OPEN captures verified')
            return True
        break
    return False


def tick(_dt):
    global done
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 150:
            raise RuntimeError('OPEN inspection timed out at frame ' + str(frame))
        if levels.is_in_play_in_editor() and check():
            done = True
            levels.editor_request_end_play()
    except Exception:
        ue.log_error(traceback.format_exc())
        done = True
        if levels.is_in_play_in_editor():
            levels.editor_request_end_play()


stamp = time.time()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
