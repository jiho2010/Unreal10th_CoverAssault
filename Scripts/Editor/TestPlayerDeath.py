import unreal,json,time,re,traceback,hashlib
from pathlib import Path
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match=re.search(r'-CAPlayerDeathReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line())
output=Path(match.group(1) or match.group(2))
r=dict(checks=[],errors=[],trace=[],scene_saved=False,controls=['Destroy runtime spawner and initial drones to isolate player death','Runtime player positioning, one ammo expenditure and cover reload','Additional runtime actors for kill credits and EndPlay timer cleanup','Second PIE clears runtime mesh animation class to exercise playback-unavailable fallback; no assets saved'])
s=dict(phase='boot',started=time.monotonic());handle=None
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
def check(ok,name):
    r['checks'].append(dict(passed=bool(ok),name=name));unreal.log('CA_DEATH '+('PASS ' if ok else 'FAIL ')+name)
    if not ok:raise AssertionError(name)
def phase(name,t):s.update(phase=name,at=t);r['trace'].append(dict(phase=name,time=t))
def spawn(w,cls,v):
    lib=unreal.get_default_object(unreal.GameplayStatics);tf=unreal.Transform(location=v)
    a=lib.call_method('BeginDeferredActorSpawnFromClass',(w,cls,tf,unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    return lib.call_method('FinishSpawningActor',(a,tf,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
def damage(a,v):return unreal.GameplayStatics.apply_damage(a,v,None,None,unreal.DamageType)
def credit(w):
    d=spawn(w,unreal.CAEnemyDrone,unreal.Vector(5000,0,2000));damage(d,100)
def count(n):
    check(s['player'].get_defeated_enemy_count()==n and s['hud'].get_displayed_kill_count()==n,'Player and HUD current count '+str(n))
def clean(w):
    for cls in [unreal.CASpawnManager,unreal.CAEnemyDrone,unreal.CAEnemyBullet]:
        for a in unreal.GameplayStatics.get_all_actors_of_class(w,cls):a.destroy_actor()
def finish():
    global handle
    if s.get('finishing'):return
    s['finishing']=True
    if handle is not None:unreal.unregister_slate_post_tick_callback(handle);handle=None
    r.update(success=not r['errors'] and all(c['passed'] for c in r['checks']) and s['phase']=='done',passed=sum(c['passed'] for c in r['checks']),failed=sum(not c['passed'] for c in r['checks']))
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    if level.is_in_play_in_editor():level.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False);unreal.SystemLibrary.quit_editor()
def tick(delta):
    try:
        if time.monotonic()-s['started']>100:raise TimeoutError(s['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        name=s['phase']
        if name=='restart':
            if w is not None:return
            level.editor_request_begin_play();phase('fallback_boot',0);return
        if w is None:return
        t=unreal.GameplayStatics.get_time_seconds(w)
        if name in ['boot','fallback_boot']:
            if t<.2:return
            clean(w);p=unreal.GameplayStatics.get_player_character(w,0);pc=unreal.GameplayStatics.get_player_controller(w,0)
            check(isinstance(p,unreal.CAPlayerCharacter),'Actual map native player: '+name)
            s.update(player=p,pc=pc,hud=pc.get_hud(),mode=unreal.GameplayStatics.get_game_mode(w))
            if name=='fallback_boot':
                mesh=p.get_component_by_class(unreal.SkeletalMeshComponent);mesh.set_anim_instance_class(None)
                check(mesh.get_anim_instance() is None,'Second PIE has no animation instance at runtime')
                damage(p,100);s['death_at']=t
                check(p.get_editor_property('is_death') and not s['mode'].is_run_over(),'Unavailable animation playback still starts delay')
                phase('fallback',t);return
            check(not p.get_editor_property('is_death') and p.is_alive(),'Fresh player alive and death flag false')
            montage=p.get_editor_property('death_montage');mesh=p.get_component_by_class(unreal.SkeletalMeshComponent);anim=mesh.get_anim_instance()
            check(montage is not None and montage.get_path_name()=='/Game/Characters/Mannequins/Anims/Death/AM_Death.AM_Death','Original death montage resolves in fresh process')
            check(abs(montage.get_play_length()-3.033333)<.001 and anim is not None,'Original montage length and actual player animation instance')
            s.update(montage=montage,anim=anim,weapon=p.get_weapon(),player_class=p.get_class())
            temp=spawn(w,unreal.CAPlayerCharacter,unreal.Vector(5000,1000,2000));damage(temp,100);temp.destroy_actor()
            check(True,'Destroyed pending-death pawn exercises timer cleanup')
            credit(w);count(1)
            p.set_aiming(True);check(s['weapon'].try_fire() and s['weapon'].get_ammo()==49,'Spend one real round before reload death')
            p.set_aiming(False)
            cover=min(unreal.GameplayStatics.get_all_actors_of_class(w,unreal.CAMainMapCoverActor),key=lambda a:abs(a.get_actor_location().y-260))
            v=cover.get_editor_property('cover_anchor').get_world_location();p.set_actor_location(v,False,False);p.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
            s.update(cover=cover,component=p.get_editor_property('cover_component'));phase('enter',t);return
        p=s['player'];age=t-s['at'];mode=s['mode']
        if name=='enter':
            if age<.2:return
            check(s['component'].get_available_cover()==s['cover'] and s['component'].toggle_cover(),'Actual cover overlap enters before death')
            check(s['weapon'].try_reload() and s['weapon'].is_reloading(),'Real reload montage starts before lethal hit')
            check(damage(p,1000)>0,'Lethal damage uses native damage route')
            s['death_at']=t
            check(not p.is_alive() and p.get_health_component().get_current_health()==0 and p.get_editor_property('is_death'),'Death clamps health and sets original presentation flag')
            check(not p.is_aiming() and not s['component'].is_in_cover() and not s['weapon'].is_reloading(),'Death clears aim, cover and reload immediately')
            check(p.get_component_by_class(unreal.CharacterMovementComponent).get_editor_property('movement_mode')==unreal.MovementMode.MOVE_NONE,'Death disables movement immediately')
            check(not s['weapon'].try_fire() and not s['weapon'].try_reload(),'Dead pawn cannot fire or reload')
            check(not mode.is_run_over() and mode.get_result_kill_count()==0,'No immediate result or premature count snapshot')
            check(s['anim'].montage_is_playing(s['montage']),'Original death montage starts immediately')
            check(abs(s['anim'].montage_get_play_rate(s['montage'])-1)<.001,'Death montage original play rate one')
            check(damage(p,10)==0,'Repeated damage rejected after death')
            phase('delay',t)
        elif name=='delay':
            if age>=.75 and not s.get('repeated'):
                before=s['anim'].montage_get_position(s['montage']);p.call_method('HandleHealthDepleted')
                after=s['anim'].montage_get_position(s['montage'])
                check(before>.5 and abs(before-after)<.01,'Duplicate depletion neither restarts montage nor timer')
                check(not mode.is_run_over(),'Result hidden before two seconds')
                credit(w);count(2);check(mode.get_result_kill_count()==0,'Kill during delay is not snapshotted early')
                s['repeated']=True
            if age>=1.85 and not s.get('pre_result'):
                check(not mode.is_run_over(),'Still hidden at 1.85 seconds, including cancelled EndPlay timer')
                check(s['weapon'].get_ammo()==49,'Death cancellation grants no reload ammunition')
                s['pre_result']=True
            if not mode.is_run_over():
                if age>2.2:raise TimeoutError('Result did not appear at two seconds')
                return
            r['result_delay_seconds']=t-s['death_at']
            check(1.99<=r['result_delay_seconds']<=2.2,'Result appears after original two second delay')
            check(s.get('repeated') and s.get('pre_result'),'Duplicate callback and pre-result checks both observed')
            check(s['anim'].montage_is_playing(s['montage']),'Result does not wait for full 3.03 second montage completion')
            check(mode.get_result_kill_count()==2 and s['hud'].get_displayed_result_count()==2,'Result snapshots count after delay, including late kill')
            credit(w);count(3);mode.finish_run()
            check(mode.get_result_kill_count()==2 and s['hud'].get_displayed_result_count()==2,'Late kill and repeated finish do not rewrite result snapshot')
            phase('hold',t)
        elif name=='hold':
            if age<1:return
            check(mode.get_result_kill_count()==2 and s['weapon'].get_ammo()==49,'No duplicate result or delayed reload grant')
            level.editor_request_end_play();phase('restart',0)
        elif name=='fallback':
            if not mode.is_run_over():
                if age>2.2:raise TimeoutError('Unavailable playback prevented result')
                return
            check(1.99<=t-s['death_at']<=2.2,'Unavailable animation playback still finishes after two seconds')
            check(mode.get_result_kill_count()==0,'Fresh PIE resets result and defeat count')
            check(s['hash']==hashlib.sha256(s['mapfile'].read_bytes()).hexdigest(),'Both PIE sessions leave saved MainMap unchanged')
            phase('done',t);finish()
    except Exception:r['errors'].append(traceback.format_exc());finish()
try:
    s['mapfile']=Path(unreal.Paths.project_dir())/'Content/Map/Lv_MainMap.umap';s['hash']=hashlib.sha256(s['mapfile'].read_bytes()).hexdigest()
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_MainMap')),'Actual saved MainMap loads')
    handle=unreal.register_slate_post_tick_callback(tick);level.editor_request_begin_play()
except Exception:r['errors'].append(traceback.format_exc());finish()
