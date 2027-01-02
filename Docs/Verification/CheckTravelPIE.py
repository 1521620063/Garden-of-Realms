"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
retry = '-RealmTestLoadFailure' in ue.SystemLibrary.get_command_line()
assert levels.load_level("/Game/Maps/L_Boot")


phase = 0
last = 0
seen = [set(), set()]


def ridge_instances(world):
    terrain, = ue.GameplayStatics.get_all_actors_with_tag(world, 'OpenFieldRocks')
    batches = {}
    for part in terrain.get_components_by_class(ue.InstancedStaticMeshComponent):
        mesh = part.get_editor_property('static_mesh')
        assert mesh and part.is_visible(), part
        name = mesh.get_name()
        assert name not in batches and part.get_instance_count() > 0, name
        poses = []
        for index in range(part.get_instance_count()):
            transform = part.get_instance_transform(index, True)
            assert transform is not None, (name, index)
            p = transform.translation
            q = transform.rotation
            s = transform.scale3d
            poses.append((p.x, p.y, p.z, q.x, q.y, q.z, q.w, s.x, s.y, s.z))
        # Component registration and instance order need not match between worlds.
        batches[name] = sorted(poses)
    return batches


def check():
    global phase, last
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
            for i, civ in enumerate(['ARC', 'TAI', 'NGT'], 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == 'NGT'
            guest.choose(1, 'EMR')
        elif phase == 2:
            assert str(host.choice(1)) == 'EMR'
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
            host.choose(0, 'ARC')
            assert '锁定' in host.notice() and str(host.choice(0)) == 'FED'
        phase += 1
        last = frames
        return False
    if not retry:
        phase = 8
    lobbies = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
    if len(lobbies) == 2 and phase in (5, 6, 7):
        host, guest = sorted(lobbies, key=lambda pc: not pc.has_authority())
        if phase == 5:
            if str(guest.choice(1)) != 'EMR':
                return False
            assert not host.is_seat_ready(0) and not host.is_seat_ready(1)
            assert not guest.is_seat_ready(0) and not guest.is_seat_ready(1)
            assert str(host.choice(0)) == 'FED' and str(guest.choice(4)) == 'NGT'
            # A replicated room snapshot can arrive before the guest's BeginPlay.
            owners = [p.get_owning_player() for p in ue.ObjectIterator(ue.RealmLobby) if p.is_in_viewport()]
            if len(owners) < 2:
                return False
            assert len(owners) == 2 and host in owners and guest in owners
            ue.log('GARDEN PIE recovered lobby after failed load, 2 online, original civilizations, neither ready')
            assert all('加载失败' in pc.notice() for pc in lobbies)
            ue.log("GARDEN PIE two lobby panels and failure notices")
            host.ready(True)
        elif phase == 6:
            assert guest.is_seat_ready(0)
            guest.ready(True)
        elif phase == 7:
            assert host.is_seat_ready(1)
            host.launch()
        phase += 1
        last = frames
        return False
    if phase < 8:
        return False
    pcs = [p for p in ue.ObjectIterator(ue.RealmPlayerController)
           if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_OPEN')]
    if len(pcs) != 2:
        return False
    host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
    if host.battle_seat() != 0 or guest.battle_seat() != 1:
        return False
    for i, pc in enumerate([host, guest]):
        seen[i].add(pc.countdown())
    units = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
    if host.countdown() > 0:
        assert len(units) == 0
    if len(units) < 15 or guest.countdown() != 0:
        return False
    assert all({3, 2, 1, 0}.issubset(view) for view in seen), seen
    cameras = []
    for pc in (host, guest):
        assert ue.GameplayStatics.get_player_pawn(pc.get_world(), 0), pc
        cameras.append(ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).get_actor_location())
        ue.log(f"GARDEN PIE seat {pc.battle_seat()} {pc.get_path_name()} camera {cameras[-1]}")
    layout = ue.load_asset('/Game/Data/Maps/DA_OPEN_5')
    assert cameras[0] != cameras[1]
    for position, pc in zip(cameras, (host, guest)):
        assert any(abs(position.x - p.x) < 3000 and abs(position.y - p.y) < 3000 for p in layout.get_editor_property('Starts'))
    server = ridge_instances(host.get_world())
    client = ridge_instances(guest.get_world())
    rocks = ('SM_OpenTor_Spine', 'SM_OpenTor_Saddle', 'SM_OpenTor_Crescent')
    trees = ('BAY_Forest_Pine', 'BAY_Forest_Fir')
    assert server.keys() == client.keys() == set(rocks + trees), (server.keys(), client.keys())
    for name in rocks + trees:
        assert server[name] == client[name], (name, 'host and guest world transforms differ')
    patches = sum(len(server[name]) for name in rocks)
    conifers = sum(len(server[name]) for name in trees)
    assert patches == 15 and conifers >= 5 * patches, (patches, conifers)
    ue.log(f'GARDEN PIE OPEN_5 host and guest match all world transforms for {patches} rocks and {conifers} trees')
    assert len(ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmDeposit)) == 15
    ue.log('GARDEN PIE OPEN_5 host and guest terrain, camera starts and 15 server deposits')
    ue.log("GARDEN PIE passed, countdown " + str(seen) + " server units " + str(len(units)))
    return True


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > 45:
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
