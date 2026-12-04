import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-SpawnManagerReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/SpawnManager.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('COVERASSAULT_SPAWN_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('COVERASSAULT_SPAWN_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()

def xy(a, b):
    return math.hypot(a.x-b.x, a.y-b.y)

def next_phase(name, t):
    state['phase'] = name
    state['phase_time'] = t

def current(world, name):
    return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == name), None)

def drones(world):
    return list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.EnemyDrone))

def free_count(points):
    return sum(not p.is_occupied() for p in points)

def tick(delta):
    try:
        if time.monotonic()-state['started'] > 120:
            raise TimeoutError('Spawn manager test watchdog: '+state['phase'])
        phase=state['phase']
        if phase=='navigation':
            world=state['editor_world']
            if time.monotonic()-state['started']<2 or unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):return
            navs=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.RecastNavMesh)
            if not navs:return
            if not state.get('dynamic_navigation'):
                for nav in navs:nav.set_editor_property('runtime_generation',unreal.RuntimeGenerationType.DYNAMIC)
                state['dynamic_navigation']=True
                unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
                return
            level.editor_request_begin_play();report['pie_started']=True;state['phase']='pie'
            return
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        t=unreal.GameplayStatics.get_time_seconds(world)
        points=list(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MovePoint))
        if phase=='pie':
            if t<.2 or len(points)!=11:return
            actors={key:current(world,name) for key,name in state['names'].items()}
            if not all(actors.values()):return
            origin=actors['primary'].get_actor_location()
            path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,
                unreal.Vector(origin.x,origin.y,80),points[0].get_actor_location())
            if not path or not path.is_valid() or path.is_partial():return
            check(True,'Validation scene has a complete runtime navigation path')
            check(len(drones(world))==0,'Disabled test instances do not spawn before explicit start')
            defaults=unreal.get_default_object(unreal.SpawnManager.static_class())
            check(defaults.get_editor_property('auto_start_initial_spawn'),'Production manager defaults to automatic BeginPlay start')
            check(abs(defaults.get_editor_property('spawn_interval')-.5)<.001,'Original half-second interval is the default')
            check(free_count(points)==11,'All original eleven points begin free')
            state['actors']=actors;state['observed_moves']=set();state['spawn_times']={}
            check(actors['primary'].start_initial_spawning(),'Primary initial batch starts')
            check(actors['primary'].get_total_spawned_count()==1,'First drone is spawned immediately')
            first=drones(world)[0]
            check(xy(first.get_actor_location(),origin)<.1 and abs(first.get_actor_location().z-origin.z)<.1,'First drone starts at the original manager transform')
            check(not actors['primary'].start_initial_spawning(),'Duplicate start cannot create another initial batch')
            state['phase']='batch';state['phase_time']=t
            return
        actors=state['actors'];manager=actors['primary'];live=drones(world)
        for drone in live:
            if drone.get_movement_state() in (unreal.DroneMovementState.MOVING,unreal.DroneMovementState.ARRIVED):state['observed_moves'].add(drone.get_name())
            if drone.get_name() not in state['spawn_times']:
                state['spawn_times'][drone.get_name()]=t-drone.get_game_time_since_creation()
        age=t-state['phase_time']
        if phase=='batch':
            if manager.is_initial_spawning():return
            check(manager.get_initial_point_count()==11,'Manager collects eleven native move points')
            check(manager.get_spawn_attempt_count()==11 and manager.get_failed_spawn_count()==0,'Eleven initial attempts succeed without reservation leaks')
            check(manager.get_total_spawned_count()==11 and len(live)==11,'Exactly eleven drones are initially spawned')
            check(manager.get_active_drone_count()==11,'Manager tracks its live drones')
            check(all(p.is_occupied() and p.get_current_drone() is not None for p in points),'Every point has one occupant')
            check(len({p.get_current_drone().get_name() for p in points})==11,'No drone is assigned to multiple points')
            check(all(p.get_current_drone().get_move_point()==p for p in points),'Point and drone assignments agree')
            times=sorted(state['spawn_times'].values())
            check(len(times)==11 and all(b-a>=.48 for a,b in zip(times,times[1:])),'Repeated spawns respect the half-second interval')
            check(times[-1]-times[0]>=4.95,'Eleven initial drones span at least five seconds')
            report['spawn_times']=times
            state['phase']='moves';state['phase_time']=t
        elif phase=='moves':
            if len(state['observed_moves'])<11:
                if age>20:raise TimeoutError('Not all assigned drones began navigation')
                return
            check(True,'All eleven spawned drones are observed moving or arrived')
            report['arrived_at_observation']=sum(d.is_arrived() for d in live)
            state['phase']='cap';state['phase_time']=t
        elif phase=='cap':
            if age<1.0:return
            check(len(live)==11 and manager.get_total_spawned_count()==11,'Completed batch does not over-spawn')
            victim=live[0];state['released_point']=victim.get_move_point();victim.destroy_actor()
            state['phase']='no_replenishment';state['phase_time']=t
        elif phase=='no_replenishment':
            if age<1.0:return
            check(len(live)==10 and manager.get_total_spawned_count()==11,'Drone destruction does not enable replenishment in this stage')
            check(not state['released_point'].is_occupied(),'Destroyed drone returns its reservation')
            for drone in live[:2]:drone.destroy_actor()
            check(free_count(points)==3,'Three released points are available for another manager')
            pending=actors['pending']
            check(pending.start_initial_spawning() and pending.get_total_spawned_count()==1,'A second manager can use the shared free pool')
            check(pending.is_initial_spawning(),'Second manager has a pending interval')
            check(len(drones(world))==9,'Second manager creates one immediate drone')
            pending.destroy_actor();state['phase']='stopped';state['phase_time']=t
        elif phase=='stopped':
            if age<1.2:return
            check(len(live)==9,'Destroyed manager does not spawn after its old timer deadline')
            check(free_count(points)==2,'Manager shutdown does not evict existing drones')
            before={p.get_name():p.get_current_drone().get_name() if p.get_current_drone() else None for p in points}
            failure=actors['failure']
            check(failure.start_initial_spawning(),'Missing-class batch starts its guarded failure path')
            check(failure.get_failed_spawn_count()==1 and failure.get_total_spawned_count()==0,'Missing class records failure without a drone')
            check(not failure.is_initial_spawning(),'Missing class stops instead of retrying indefinitely')
            after={p.get_name():p.get_current_drone().get_name() if p.get_current_drone() else None for p in points}
            check(before==after and free_count(points)==2,'Failed spawn returns reservation and does not steal an occupied point')
            state['phase']='done';finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()

try:
    fixture=json.loads((Path(__file__).resolve().parent/'Data/SpawnManagerPlacement.json').read_text(encoding='utf-8-sig'))
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0')
    unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False);state['editor_world']=world
    unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0].set_editor_property('default_game_mode',unreal.GameModeBase)
    subsystem=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    positions=[p['location'] for p in fixture['points']]+[fixture['manager']['location']]
    min_x=min(p[0] for p in positions)-2000;max_x=max(p[0] for p in positions)+2000
    min_y=min(p[1] for p in positions)-2000;max_y=max(p[1] for p in positions)+2000
    center=unreal.Vector((min_x+max_x)/2,(min_y+max_y)/2,-10)
    floor=subsystem.spawn_actor_from_class(unreal.StaticMeshActor,center)
    floor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
    floor.set_actor_scale3d(unreal.Vector((max_x-min_x)/100,(max_y-min_y)/100,.2))
    bounds=subsystem.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(center.x,center.y,300))
    bounds.set_actor_scale3d(unreal.Vector((max_x-min_x)/200+2,(max_y-min_y)/200+2,20))
    subsystem.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(min_x+300,min_y+300,150))
    for point in fixture['points']:subsystem.spawn_actor_from_class(unreal.MovePoint,unreal.Vector(*point['location']))
    actors={}
    for key in ('primary','pending','failure'):
        actor=subsystem.spawn_actor_from_class(unreal.SpawnManager,unreal.Vector(*fixture['manager']['location']))
        actor.set_editor_property('auto_start_initial_spawn',False);actors[key]=actor
    actors['failure'].set_editor_property('drone_class',None)
    state['names']={k:a.get_name() for k,a in actors.items()}
    unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
