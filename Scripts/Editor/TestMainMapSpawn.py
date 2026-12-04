import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-MainMapSpawnPIEReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/MainMapSpawnPIE.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='pie', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('COVERASSAULT_MAIN_SPAWN_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('COVERASSAULT_MAIN_SPAWN_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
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

import hashlib
f=json.loads((Path(__file__).parent/'Data/MainMapSpawnIntegration.json').read_text(encoding='utf-8'))
def vec(v):return [v.x,v.y,v.z]
def path_survey(world,points):
    rows=[];origin=f['manager']['location']
    for point in points:
        path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,unreal.Vector(origin[0],origin[1],80),point.get_move_location())
        rows.append(dict(point=point.get_name(),valid=bool(path and path.is_valid()),partial=bool(path and path.is_partial())))
    return rows
def tick(delta):
    try:
        if time.monotonic()-state['started']>150:raise TimeoutError('Actual map spawn watchdog: '+state['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        t=unreal.GameplayStatics.get_time_seconds(world);phase=state['phase'];live=drones(world)
        player=unreal.GameplayStatics.get_player_character(world,0)
        if player:player.set_editor_property('can_be_damaged',False)
        for d in live:
            d.stop_attacking() # Isolate initial generation/navigation; combat is the next stage.
            state.setdefault('spawn_times',{}).setdefault(d.get_name(),t-d.get_game_time_since_creation())
            if d.get_movement_state()==unreal.DroneMovementState.MOVING:state.setdefault('moving',set()).add(d.get_name())
            if d.is_arrived():state.setdefault('arrived',set()).add(d.get_name())
        if phase=='pie':
            managers=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.SpawnManager);points=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MovePoint)
            if t<.2 or len(managers)!=1 or len(points)!=11:return
            state.update(manager=managers[0],points=points)
            check(managers[0].get_initial_point_count()==11,'Automatic BeginPlay collects eleven actual map points')
            check(managers[0].get_total_spawned_count()>=1,'Automatic initial generation starts without manual call')
            report['navigation']=[dict(name=n.get_name(),mode=str(n.get_editor_property('runtime_generation')),radius=n.get_editor_property('agent_radius')) for n in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.RecastNavMesh)]
            next_phase('batch',t);return
        m=state['manager'];points=state['points'];age=t-state['phase_time']
        if phase=='batch':
            if m.is_initial_spawning():
                if age>10:raise TimeoutError('Initial batch did not complete')
                return
            check(m.get_spawn_attempt_count()==11 and m.get_failed_spawn_count()==0,'Eleven actual-map spawn attempts succeed')
            check(m.get_total_spawned_count()==11 and m.get_active_drone_count()==11 and len(live)==11,'Exactly eleven live initial drones')
            check(all(p.is_occupied() and p.get_current_drone() is not None for p in points),'All actual map points occupied')
            check(len({p.get_current_drone().get_name() for p in points})==11,'No duplicated occupant')
            check(all(p.get_current_drone().get_move_point()==p for p in points),'All point/drone references agree')
            times=sorted(state['spawn_times'].values());check(len(times)==11 and all(b-a>=.48 for a,b in zip(times,times[1:])),'Original half-second initial spawn spacing')
            report['spawn_times']=times;report['path_survey']=path_survey(world,points)
            next_phase('movement',t)
        elif phase=='movement':
            report['drone_states']=[dict(name=d.get_name(),state=str(d.get_movement_state()),location=vec(d.get_actor_location()),target=vec(d.get_move_point().get_move_location()) if d.get_move_point() else None,velocity=vec(d.get_velocity())) for d in live]
            failed=[d for d in live if d.get_movement_state()==unreal.DroneMovementState.FAILED]
            if failed:check(False,'Actual map navigation must not fail for assigned targets')
            if len(state.get('arrived',set()))<11:
                if age>60:raise TimeoutError('Not all eleven drones arrived; see positions and path survey')
                return
            check(len(state.get('moving',set()))==11,'All eleven drones observed actually navigating')
            check(all(d.is_arrived() for d in live),'All eleven drones reach assigned navigation goals')
            report['raw_target_xy_distances']={d.get_name():xy(d.get_actor_location(),d.get_move_point().get_move_location()) for d in live}
            next_phase('hold',t)
        elif phase=='hold':
            if age<.7:return
            check(m.get_total_spawned_count()==11 and m.get_replacement_attempt_count()==0,'No duplicate initial batch or replacements during isolated movement')
            check(all(p.is_occupied() and p.get_current_drone() is not None for p in points),'Occupancy persists after arrival')
            check(state['hash']==hashlib.sha256(state['mapfile'].read_bytes()).hexdigest(),'Runtime validation did not save map')
            report['arrived_count']=len(state.get('arrived',set()));next_phase('done',t);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()
try:
    state['mapfile']=Path(unreal.Paths.project_dir())/'Content/Map/Lv_MainMap.umap';state['hash']=hashlib.sha256(state['mapfile'].read_bytes()).hexdigest()
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map(f['map_package'])),'Saved actual MainMap opens')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic();level.editor_request_begin_play();report['pie_started']=True
except Exception:
    report['errors'].append(traceback.format_exc());finish()
