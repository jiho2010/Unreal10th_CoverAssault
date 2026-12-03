import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-CADroneMovementReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/DroneMovement.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('CA_DRONE_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
    if not ok:
        raise AssertionError(name)

def finish():
    global handle
    report['passed'] = sum(x['passed'] for x in report['checks'])
    report['failed'] = sum(not x['passed'] for x in report['checks'])
    report['success'] = not report['errors'] and not report['failed'] and state['phase'] == 'done'
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    if handle is not None:
        unreal.unregister_slate_post_tick_callback(handle)
        handle = None
    if level.is_in_play_in_editor():
        level.editor_request_end_play()
    unreal.log('CA_DRONE_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()

def xy(a, b):
    return math.hypot(a.x-b.x, a.y-b.y)

def next_phase(name, t):
    state['phase'] = name
    state['phase_time'] = t

def current(world, name):
    return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == name), None)

def tick(delta):
    try:
        if time.monotonic() - state['started'] > 90:
            raise TimeoutError('Drone movement PIE watchdog expired: ' + state['phase'])
        phase = state['phase']
        if phase == 'navigation':
            if time.monotonic() - state['started'] < 2.0:
                return
            world = state['editor_world']
            if unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
                return
            navs = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.RecastNavMesh)
            if not navs:
                return
            if not state.get('dynamic_navigation'):
                for nav in navs:
                    nav.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
                state['dynamic_navigation'] = True
                report['validation_runtime_navigation'] = 'Dynamic (test scene only)'
                unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
                return
            report['nav_meshes'] = len(navs)
            level.editor_request_begin_play()
            report['pie_started'] = True
            next_phase('pie', 0.0)
            return
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:
            return
        t = unreal.GameplayStatics.get_time_seconds(world)
        if phase == 'pie':
            if t < .15:
                return
            actors = {key: current(world, name) for key, name in state['names'].items()}
            if not all(actors.values()):
                return
            path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world,
                actors['drone'].get_actor_location(), actors['goal'].get_actor_location(), actors['drone'])
            if not path or not path.is_valid() or path.is_partial():
                return
            check(True, 'Validation scene has a complete navigation path before movement starts')
            state['actors'] = actors
            d = actors['drone']
            capsule = d.get_component_by_class(unreal.CapsuleComponent)
            movement = d.get_component_by_class(unreal.CharacterMovementComponent)
            mesh = d.get_component_by_class(unreal.SkeletalMeshComponent)
            check(isinstance(d.get_controller(), unreal.AIController), 'Original automatic AI possession is active')
            check(abs(capsule.get_editor_property('capsule_radius')-80) < .01 and abs(capsule.get_editor_property('capsule_half_height')-80) < .01, 'Original capsule dimensions are eighty')
            check(abs(movement.get_editor_property('max_walk_speed')-600) < .01 and abs(movement.get_editor_property('gravity_scale')-1) < .01, 'Original walking speed and gravity are preserved')
            check(mesh.get_skeletal_mesh_asset().get_path_name() == '/Game/As/Sphere_Drone/Meshes/SK_SphereDrone.SK_SphereDrone', 'Drone skeletal mesh resolves under As')
            check(mesh.get_material(0).get_path_name() == '/Game/As/Sphere_Drone/Materials/M_White.M_White', 'Original white material resolves under As')
            offset = mesh.get_editor_property('relative_location')
            scale = mesh.get_editor_property('relative_scale3d')
            rotation = mesh.get_editor_property('relative_rotation')
            check(abs(offset.x-10) < .01 and abs(offset.y) < .01 and abs(offset.z) < .01 and abs(rotation.yaw+90) < .01 and max(abs(scale.x-.5), abs(scale.y-.5), abs(scale.z-.5)) < .001, 'Original mesh transform and scale are preserved')
            check(abs(d.get_editor_property('initial_move_delay')-1.5) < .001 and abs(d.get_editor_property('acceptance_radius')-5) < .001, 'Original movement delay and acceptance radius are preserved')
            check(not d.assign_move_point(None), 'Null move point assignment is rejected')
            state['start_location'] = d.get_actor_location()
            check(d.assign_move_point(actors['goal']), 'Valid move point starts the delayed request')
            check(not d.assign_move_point(actors['back']), 'Active movement cannot be silently retargeted')
            next_phase('delay', t)
            return
        actors = state['actors']
        d = actors['drone']
        move = d.get_movement_state()
        age = t - state['phase_time']
        if t-state['last_trace'] > .2 and phase in ('delay', 'moving'):
            p = d.get_actor_location()
            report['trace'].append(dict(time=t, phase=phase, state=str(move), location=[p.x, p.y, p.z]))
            state['last_trace'] = t
        if phase == 'delay':
            if age < .8:
                return
            check(move == unreal.CADroneMovementState.WAITING, 'Drone remains waiting before the original delay expires')
            check(xy(d.get_actor_location(), state['start_location']) < 1, 'Waiting does not move the drone horizontally')
            state['request_time'] = state['phase_time']
            next_phase('moving', t)
        elif phase == 'moving':
            check(move != unreal.CADroneMovementState.FAILED, 'Navigation request does not fail on a valid floor') if move == unreal.CADroneMovementState.FAILED else None
            if move == unreal.CADroneMovementState.MOVING and not state.get('observed_moving'):
                state['observed_moving'] = True
                check(t-state['request_time'] >= 1.45, 'Navigation starts after the original initial delay')
            if move != unreal.CADroneMovementState.ARRIVED:
                if age > 12:
                    raise TimeoutError('Drone failed to reach the navigation goal')
                return
            check(state.get('observed_moving', False), 'Actual moving state was observed before arrival')
            check(xy(d.get_actor_location(), actors['goal'].get_actor_location()) <= 10, 'Navigation reaches the assigned point within tolerance')
            check(math.hypot(d.get_velocity().x, d.get_velocity().y) < 1, 'Arrival stops horizontal velocity')
            state['arrival_location'] = d.get_actor_location()
            next_phase('hold', t)
        elif phase == 'hold':
            if age < .3:
                return
            check(d.is_arrived() and xy(d.get_actor_location(), state['arrival_location']) < 1, 'Arrival remains stopped without restarting movement')
            d.set_editor_property('initial_move_delay', .05)
            check(d.assign_move_point(actors['goal']), 'A completed request can be explicitly requested again')
            next_phase('same_goal', t)
        elif phase == 'same_goal':
            if age < .4:
                return
            check(d.is_arrived(), 'Already-at-goal request completes successfully')
            check(d.assign_move_point(actors['far']), 'Outside-navigation goal can be submitted for failure handling')
            next_phase('outside', t)
        elif phase == 'outside':
            if age < .5:
                return
            check(move == unreal.CADroneMovementState.FAILED and not d.is_arrived(), 'Unprojectable goal reports failure rather than arrival')
            check(d.assign_move_point(actors['goal']), 'Failed movement can be explicitly retried')
            next_phase('retry', t)
        elif phase == 'retry':
            if age < .4:
                return
            check(d.is_arrived(), 'Retry reaches the valid goal')
            other = actors['target_drone']
            state['other_location'] = other.get_actor_location()
            check(other.assign_move_point(actors['destroy_goal']), 'Second drone waits for its target')
            actors['destroy_goal'].destroy_actor()
            next_phase('destroyed_target', t)
        elif phase == 'destroyed_target':
            if age < 1.8:
                return
            other = actors['target_drone']
            check(other.get_movement_state() == unreal.CADroneMovementState.FAILED, 'Destroyed target cancels waiting movement')
            check(xy(other.get_actor_location(), state['other_location']) < 1, 'Canceled delay never starts movement later')
            missing = actors['no_controller']
            check(missing.get_controller() is None, 'Missing-controller test has no automatic AI controller')
            missing.set_editor_property('initial_move_delay', .05)
            check(missing.assign_move_point(actors['goal']), 'Missing-controller request is scheduled')
            next_phase('missing_controller', t)
        elif phase == 'missing_controller':
            if age < .4:
                return
            missing = actors['no_controller']
            check(missing.get_movement_state() == unreal.CADroneMovementState.FAILED and not missing.is_arrived(), 'Missing controller fails safely')
            check(d.assign_move_point(actors['back']), 'Longer valid request starts for interruption test')
            next_phase('abort', t)
        elif phase == 'abort':
            if move != unreal.CADroneMovementState.MOVING:
                if age > 4:
                    raise TimeoutError('Interruption request never started')
                return
            d.get_controller().stop_movement()
            next_phase('aborted', t)
        elif phase == 'aborted':
            if age < .3:
                return
            check(move == unreal.CADroneMovementState.FAILED and not d.is_arrived(), 'Aborted request is not reported as arrival')
            check(math.hypot(d.get_velocity().x, d.get_velocity().y) < 1, 'Aborted request stops velocity')
            missing = actors['no_controller']
            missing.set_editor_property('initial_move_delay', 1.5)
            check(missing.assign_move_point(actors['goal']), 'Final delayed request starts before actor cleanup')
            state['destroyed_drone_name'] = missing.get_name()
            missing.destroy_actor()
            next_phase('actor_cleanup', t)
        elif phase == 'actor_cleanup':
            if age < 1.8:
                return
            check(current(world, state['destroyed_drone_name']) is None, 'Destroyed drone remains removed after the old timer deadline')
            next_phase('done', t)
            finish()
    except Exception:
        report['errors'].append(traceback.format_exc())
        finish()

try:
    unreal.SystemLibrary.execute_console_command(None, 't.IdleWhenNotForeground 0')
    unreal.SystemLibrary.execute_console_command(None, 't.MaxFPS 120')
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    state['editor_world'] = world
    settings = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.WorldSettings)[0]
    settings.set_editor_property('default_game_mode', unreal.GameModeBase)
    subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    cube = unreal.load_asset('/Engine/BasicShapes/Cube')
    floor = subsystem.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -10))
    floor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(cube)
    floor.set_actor_scale3d(unreal.Vector(40, 40, .2))
    bounds = subsystem.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 150))
    bounds.set_actor_scale3d(unreal.Vector(10, 10, 3))
    center, extent = bounds.get_actor_bounds(False)
    check(extent.x >= 1000 and extent.y >= 1000, 'Validation navigation volume has real brush bounds')
    subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-1400, -1400, 150))
    actors = {}
    for key, location in dict(goal=(900,0,0), back=(-900,0,0), far=(6000,0,0), destroy_goal=(900,600,0)).items():
        actors[key] = subsystem.spawn_actor_from_class(unreal.CAMovePoint, unreal.Vector(*location))
    for key, location in dict(drone=(0,0,80), target_drone=(0,600,80), no_controller=(0,-600,80)).items():
        actors[key] = subsystem.spawn_actor_from_class(unreal.CAEnemyDrone, unreal.Vector(*location))
    actors['no_controller'].set_editor_property('auto_possess_ai', unreal.AutoPossessAI.DISABLED)
    state['names'] = {key: actor.get_name() for key, actor in actors.items()}
    unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
    handle = unreal.register_slate_post_tick_callback(tick)
    state['started'] = time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc())
    finish()
