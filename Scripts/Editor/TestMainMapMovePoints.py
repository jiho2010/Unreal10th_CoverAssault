import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-MainMapMovePointsPIEReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/MainMapMovePointsPIE.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='pie', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('COVERASSAULT_MAP_POINTS_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('COVERASSAULT_MAP_POINTS_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()

def xy(a, b):
    return math.hypot(a.x-b.x, a.y-b.y)

def next_phase(name, t):
    state['phase'] = name
    state['phase_time'] = t

def current(world, name):
    return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == name), None)

import sys,hashlib
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parent))
from MainMapCoverCommon import compare_vec
f=json.loads((Path(__file__).resolve().parent/'Data/MainMapMovePointIntegration.json').read_text(encoding='utf-8'))
def vals(v,keys):return [float(getattr(v,k)) for k in keys]
def validate_point(a,row):
 assert isinstance(a,unreal.MovePoint)
 assert compare_vec(vals(a.get_actor_location(),('x','y','z')),row['location'])
 assert compare_vec(vals(a.get_actor_rotation(),('pitch','yaw','roll')),row['rotation'],True)
 assert compare_vec(vals(a.get_actor_scale3d(),('x','y','z')),row['scale'])
 assert compare_vec(vals(a.get_move_location(),('x','y','z')),row['location'])
 assert not a.is_occupied() and a.get_current_drone() is None and a.get_editor_property('can_spawn')==row['can_spawn']
 return True


def tick(delta):
    try:
        if time.monotonic()-state['started']>90:raise TimeoutError('Point PIE startup watchdog')
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<.25:return
        points=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MovePoint)
        if len(points)!=11:return
        check(True,'Actual MainMap contains eleven runtime move points')
        for row in f['points']:
            matches=[a for a in points if row['tag'] in [str(t) for t in a.get_editor_property('tags')]]
            check(len(matches)==1,row['source_name']+' has one native runtime actor')
            check(validate_point(matches[0],row),row['source_name']+' original transform, target, CanSpawn and free state')
        check(not unreal.GameplayStatics.get_all_actors_of_class(world,unreal.SpawnManager),'Spawn manager intentionally not restored')
        check(not unreal.GameplayStatics.get_all_actors_of_class(world,unreal.EnemyDrone),'No drones generated in this stage')
        check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Wall))==7,'Seven walls retained')
        check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MainMapCoverActor))==3,'Three covers retained')
        check(state['hash']==hashlib.sha256(state['mapfile'].read_bytes()).hexdigest(),'Runtime validation does not save map')
        next_phase('done',0);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()
try:
    state['mapfile']=Path(unreal.Paths.project_dir())/'Content/Map/Lv_MainMap.umap';state['hash']=hashlib.sha256(state['mapfile'].read_bytes()).hexdigest()
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map(f['map_package'])),'Saved MainMap opens for runtime initial-state validation')
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic();level.editor_request_begin_play();report['pie_started']=True
except Exception:
    report['errors'].append(traceback.format_exc());finish()
