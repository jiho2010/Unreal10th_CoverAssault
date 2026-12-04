import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-MainMapCoversPIEReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/MainMapCoversPIE.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='pie', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('COVERASSAULT_MAIN_COVER_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('COVERASSAULT_MAIN_COVER_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()

def xy(a, b):
    return math.hypot(a.x-b.x, a.y-b.y)

def next_phase(name, t):
    state['phase'] = name
    state['phase_time'] = t

def current(world, name):
    return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == name), None)

def health(a):return a.get_component_by_class(unreal.HealthComponent).get_current_health()
def tick(delta):
    try:
        if time.monotonic()-state['started']>120:raise TimeoutError('MainMap cover watchdog: '+state['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        t=unreal.GameplayStatics.get_time_seconds(world);phase=state['phase']
        if phase=='pie':
            if t<.2:return
            player=unreal.GameplayStatics.get_player_character(world,0)
            if not isinstance(player,unreal.PlayerCharacter):return
            covers=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MainMapCoverActor)
            if len(covers)!=3:return
            state['player']=player;state['component']=player.get_editor_property('cover_component');state['covers']=sorted(covers,key=lambda a:a.get_actor_label());state['index']=0
            check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Wall))==7,'Actual map retains seven walls during PIE')
            check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MovePoint))==0 and len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.SpawnManager))==0,'Twelve remaining map actors are intentionally not restored yet')
            next_phase('approach',t);return
        player=state['player'];component=state['component'];cover=state['covers'][state['index']];age=t-state['phase_time'];label=cover.get_actor_label()
        if phase=='approach':
            anchor=cover.get_editor_property('cover_anchor').get_world_location()
            player.set_actor_location(unreal.Vector(0,anchor.y,anchor.z),False,False);player.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
            state['anchor']=anchor;next_phase('enter',t)
        elif phase=='enter':
            if age<.15:return
            check(component.get_available_cover()==cover,label+' real overlap selects correct cover')
            check(component.toggle_cover(),label+' F code path enters')
            check(component.get_current_cover()==cover and player.get_editor_property('is_in_cover'),label+' occupancy and player state agree')
            check((player.get_actor_location()-state['anchor']).length()<.01,label+' entry reaches original anchor without collision adjustment')
            expected=cover.get_editor_property('cover_anchor').get_world_rotation();actual=player.get_actor_rotation()
            check(abs((actual.yaw-expected.yaw+180)%360-180)<.001,label+' original anchor rotation')
            previous=player.get_actor_location();rotation=player.get_actor_rotation()
            check(component.toggle_cover(),label+' F code path exits')
            location=player.get_actor_location()
            check(abs(location.x)<.001 and abs(location.y-previous.y)<.001 and abs(location.z-previous.z)<.001,label+' exit changes X only')
            check(abs((player.get_actor_rotation().yaw-rotation.yaw+180)%360-180)<.001,label+' exit preserves rotation')
            check(component.toggle_cover(),label+' can occupy again')
            unreal.GameplayStatics.apply_damage(cover,25,None,player,unreal.DamageType)
            widget=cover.get_editor_property('health_bar_widget').get_user_widget_object()
            check(health(cover)==475 and abs(widget.get_health_percent()-.95)<.001,label+' damage updates actual world health bar')
            color=widget.get_fill_color();check(abs(color.r-.704348)<.0001 and abs(color.g-.451776)<.0001,label+' original gold bar')
            unreal.GameplayStatics.apply_damage(cover,475,None,player,unreal.DamageType)
            check(not component.is_in_cover() and not player.get_editor_property('is_in_cover'),label+' break forces occupant exit')
            check(not cover.is_available() and cover.get_editor_property('hidden'),label+' broken cover hidden as an actor')
            check(cover.get_editor_property('cover_mesh').get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION and cover.get_editor_property('interaction_area').get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION,label+' main and trigger collision disabled')
            check(cover.get_editor_property('base_mesh').get_collision_enabled()==unreal.CollisionEnabled.QUERY_AND_PHYSICS,label+' original secondary cube collision retained while hidden')
            next_phase('broken',t)
        elif phase=='broken':
            if age<4.6:return
            check(not cover.is_available(),label+' original five second delay has not elapsed')
            next_phase('restored',t)
        elif phase=='restored':
            if age<.6:return
            check(cover.is_available() and health(cover)==500 and not cover.get_editor_property('hidden'),label+' recovers after five seconds')
            widget=cover.get_editor_property('health_bar_widget').get_user_widget_object()
            check(widget.get_health_percent()==1 and cover.get_editor_property('health_bar_widget').is_visible(),label+' recovered bar full and visible')
            check(cover.get_editor_property('cover_mesh').get_collision_enabled()==unreal.CollisionEnabled.QUERY_AND_PHYSICS and cover.get_editor_property('interaction_area').get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY,label+' original collision modes restored')
            check(component.toggle_cover() and component.get_current_cover()==cover,label+' overlaps and entry restored')
            check(component.toggle_cover(),label+' restored cover exits normally')
            state['index']+=1
            if state['index']==len(state['covers']):
                report['tested_covers']=3;report['map_sha256_unchanged']=state['map_hash']==hashlib.sha256(state['map_file'].read_bytes()).hexdigest();check(report['map_sha256_unchanged'],'PIE did not save map')
                next_phase('done',t);finish()
            else:next_phase('approach',t)
    except Exception:
        report['errors'].append(traceback.format_exc());finish()
try:
    import hashlib
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    state['map_file']=Path(unreal.Paths.project_dir())/'Content/Map/Lv_MainMap.umap';state['map_hash']=hashlib.sha256(state['map_file'].read_bytes()).hexdigest()
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_MainMap')),'Actual saved MainMap loads for PIE')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic();level.editor_request_begin_play();report['pie_started']=True
except Exception:
    report['errors'].append(traceback.format_exc());finish()
