import unreal, json, time, re, traceback, hashlib
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match=re.search(r'-CAMainMapCombatReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line())
output=Path(match.group(1) or match.group(2))
report=dict(checks=[],errors=[],trace=[],scene_saved=False,test_controls=['Initial player damage immunity until all eleven arrive','Stop ten other drones after initial natural attack observation','Clear in-flight bullets between isolated phases','Runtime player positioning and temporary rifle camera only; no saved actors or navigation settings changed'])
state=dict(phase='pie',started=time.monotonic(),phase_time=0.)
handle=None
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok,name):
    report['checks'].append(dict(name=name,passed=bool(ok)))
    unreal.log('CA_MAIN_COMBAT '+('PASS ' if ok else 'FAIL ')+name)
    if not ok:raise AssertionError(name)

def health(a):return a.get_component_by_class(unreal.CAHealthComponent).get_current_health()
def actors(world,cls):return list(unreal.GameplayStatics.get_all_actors_of_class(world,cls))
def current(world,name):return next((a for a in actors(world,unreal.Actor) if a.get_name()==name),None)
def clear_bullets(world):
    for a in actors(world,unreal.CAEnemyBullet):a.destroy_actor()
def next_phase(name,t):
    state.update(phase=name,phase_time=t)
    report['trace'].append(dict(phase=name,game_time=t))
def counts(n):
    check(state['player'].get_defeated_enemy_count()==n,'Player defeated count '+str(n))
    check(state['hud'].get_displayed_kill_count()==n,'HUD displayed count '+str(n))
def position(player,v):
    player.set_actor_location(v,False,False)
    player.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
def finish():
    global handle
    if state.get('finishing'):return
    state['finishing']=True
    if handle is not None:unreal.unregister_slate_post_tick_callback(handle);handle=None
    report.update(passed=sum(c['passed'] for c in report['checks']),failed=sum(not c['passed'] for c in report['checks']),success=not report['errors'] and all(c['passed'] for c in report['checks']) and state['phase']=='done')
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    if level.is_in_play_in_editor():level.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False);unreal.SystemLibrary.quit_editor()

def tick(delta):
    try:
        if time.monotonic()-state['started']>180:raise TimeoutError('MainMap combat watchdog: '+state['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        t=unreal.GameplayStatics.get_time_seconds(world);phase=state['phase'];live=actors(world,unreal.CAEnemyDrone)
        if phase=='pie':
            player=unreal.GameplayStatics.get_player_character(world,0)
            if player:player.set_editor_property('can_be_damaged',False)
            if t<.2:return
            managers=actors(world,unreal.CASpawnManager);points=actors(world,unreal.CAMovePoint);covers=actors(world,unreal.CAMainMapCoverActor)
            check(isinstance(player,unreal.CAPlayerCharacter),'Actual map native player')
            check(len(managers)==1 and len(points)==11 and len(covers)==3 and len(actors(world,unreal.CAWall))==7,'Actual map retains manager, eleven points, three covers and seven walls')
            pc=unreal.GameplayStatics.get_player_controller(world,0);hud=pc.get_hud()
            check(isinstance(hud,unreal.CAHUD),'Current native HUD is active')
            state.update(player=player,manager=managers[0],points=points,covers=covers,pc=pc,hud=hud,mode=unreal.GameplayStatics.get_game_mode(world))
            counts(0);next_phase('arrivals',t);return
        player=state['player'];manager=state['manager'];age=t-state['phase_time']
        if phase=='arrivals':
            report['initial_states']=[dict(name=d.get_name(),movement=str(d.get_movement_state()),shots=d.get_shots_fired()) for d in live]
            if len(live)!=11 or not all(d.is_arrived() and d.get_shots_fired()>=3 for d in live):
                if age>65:raise TimeoutError('All eleven drones must arrive and naturally fire a burst')
                return
            check(manager.get_total_spawned_count()==11 and manager.get_failed_spawn_count()==0,'Eleven initial drones generated without failures')
            check(all(d.get_attack_target()==player and d.can_attack() for d in live),'All eleven acquire player and enable attack after arrival')
            check(all(d.get_shots_fired()>=3 for d in live),'All eleven naturally fire a burst in actual map')
            cover=min(state['covers'],key=lambda a:abs(a.get_actor_location().y-260))
            d=min(live,key=lambda a:abs(a.get_actor_location().y-500))
            check(cover.is_available() and health(cover)>30,'Actual central cover remains available')
            for other in live:
                if other!=d:other.stop_attacking()
            clear_bullets(world)
            state.update(drone=d,point=d.get_move_point(),cover=cover,cover_health=health(cover),cover_shots=d.get_shots_fired())
            anchor=cover.get_editor_property('cover_anchor').get_world_location();position(player,anchor)
            player.set_editor_property('can_be_damaged',True)
            next_phase('cover_overlap',t)
        elif phase=='cover_overlap':
            if age<.15:return
            component=player.get_editor_property('cover_component');state['component']=component
            check(component.get_available_cover()==state['cover'] and component.toggle_cover(),'Actual overlap and F code path enter central cover')
            next_phase('cover_hit',t)
        elif phase=='cover_hit':
            cover=state['cover'];report['cover_health_observed']=health(cover);report['player_health_behind_cover']=health(player)
            if health(cover)==state['cover_health']:
                if age>9:raise TimeoutError('Natural drone burst did not strike actual cover')
                return
            check(health(cover)<state['cover_health'] and (state['cover_health']-health(cover))%10==0,'Natural drone projectile damages actual cover in tens')
            check(health(player)==100,'Cover blocks natural projectile damage to player')
            widget=cover.get_editor_property('health_bar_widget').get_user_widget_object()
            check(abs(widget.get_health_percent()-health(cover)/500)<.001,'Cover world health bar follows projectile damage')
            check(state['component'].toggle_cover(),'F code path exits after incoming fire')
            clear_bullets(world);d=state['drone'];v=d.get_actor_location();position(player,unreal.Vector(800,v.y,90));state['player_health_before']=health(player)
            next_phase('player_hit',t)
        elif phase=='player_hit':
            report['exposed_player_health']=health(player)
            if health(player)==state['player_health_before']:
                if age>9:raise TimeoutError('Natural drone burst did not hit exposed player')
                return
            check(0<health(player)<state['player_health_before'] and (state['player_health_before']-health(player))%10==0,'Natural projectile damages exposed player in tens')
            check(not state['mode'].is_run_over(),'Nonlethal incoming fire keeps run active')
            state['drone'].stop_attacking();clear_bullets(world);counts(0)
            d=state['drone'];location=d.get_actor_location()
            transform=unreal.Transform(location=location+unreal.Vector(-180,0,0),rotation=unreal.Rotator())
            lib=unreal.get_default_object(unreal.GameplayStatics)
            camera=lib.call_method('BeginDeferredActorSpawnFromClass',(world,unreal.CameraActor,transform,unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
            camera=lib.call_method('FinishSpawningActor',(camera,transform,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
            camera.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(),location),False)
            state['pc'].set_view_target_with_blend(camera,0);player.set_aiming(True)
            state.update(camera=camera,weapon=player.get_weapon(),rifle_shots=0,target_name=d.get_name(),total_before=manager.get_total_spawned_count(),replacements_before=manager.get_replacement_spawned_count())
            check(health(d)==100 and state['weapon'].get_ammo()==50,'Actual rifle target full health and magazine fifty')
            next_phase('rifle',t)
        elif phase=='rifle':
            if age<.18:return
            check(state['weapon'].try_fire(),'Actual rifle shot '+str(state['rifle_shots']+1));state['rifle_shots']+=1;n=state['rifle_shots']
            if n<20:
                check(health(state['drone'])==100-5*n,'Actual rifle damage '+str(n))
                check(player.get_defeated_enemy_count()==0 and manager.get_replacement_spawned_count()==state['replacements_before'],'Nonlethal round does not count or replenish '+str(n))
                state['phase_time']=t;return
            check(current(world,state['target_name']) is None,'Twentieth actual rifle round destroys target')
            counts(1)
            point=state['point'];replacement=point.get_current_drone()
            check(isinstance(replacement,unreal.CAEnemyDrone) and replacement.get_name()!=state['target_name'],'Same point immediately owns a different replacement')
            check(manager.get_total_spawned_count()==state['total_before']+1 and manager.get_replacement_spawned_count()==state['replacements_before']+1,'Exactly one replacement generated on lethal hit')
            check(manager.get_active_drone_count()==11 and len(actors(world,unreal.CAEnemyDrone))==11,'Eleven active drones after replacement')
            check(state['weapon'].get_ammo()==30,'Twenty rounds consumed exactly twenty ammo')
            check(health(replacement)==100 and replacement.get_move_point()==point,'Replacement health and bidirectional assignment correct')
            check(replacement.get_movement_state()==unreal.CADroneMovementState.WAITING,'Replacement retains initial movement delay')
            state.update(replacement=replacement,replacement_name=replacement.get_name());next_phase('replacement_move',t)
        elif phase=='replacement_move':
            d=state['replacement']
            if d.get_movement_state()==unreal.CADroneMovementState.MOVING:state['replacement_moved']=True
            if not d.is_arrived():
                if age>60:raise TimeoutError('Replacement navigation failed: '+str(d.get_movement_state()))
                return
            check(state.get('replacement_moved',False),'Replacement physically navigates through actual map')
            check(d.can_attack() and d.get_attack_target()==player,'Replacement arrival restores attack target and timer')
            counts(1);next_phase('replacement_attack',t)
        elif phase=='replacement_attack':
            d=state['replacement']
            if d.get_shots_fired()<3:
                if age>5:raise TimeoutError('Replacement never fired after arrival')
                return
            check(True,'Replacement naturally fires three-round burst')
            check(all(p.is_occupied() and p.get_current_drone() and p.get_current_drone().get_move_point()==p for p in state['points']),'All eleven point assignments remain consistent after combat')
            check(len({p.get_current_drone().get_name() for p in state['points']})==11,'No duplicate occupants after combat')
            check(manager.get_replacement_attempt_count()==1 and manager.get_failed_replacement_count()==0,'One replacement attempt and zero replacement failures')
            state['camera'].destroy_actor();state['pc'].set_view_target_with_blend(player,0)
            next_phase('lethal_player',t)
        elif phase=='lethal_player':
            report['final_player_health']=health(player)
            if player.is_alive():
                if age>40:raise TimeoutError('Natural incoming fire did not finish current run')
                return
            check(health(player)==0 and not state['mode'].is_run_over(),'Natural drone fire depletes player before result delay')
            next_phase('death_result',t)
        elif phase=='death_result':
            if age<2.1:return
            check(state['mode'].is_run_over(),'Natural fire run result appears after death delay')
            counts(1)
            check(state['mode'].get_result_kill_count()==1 and state['hud'].get_displayed_result_count()==1,'Current game-over result snapshots one rifle defeat')
            check(state['hash']==hashlib.sha256(state['mapfile'].read_bytes()).hexdigest(),'Combat PIE never saves actual map')
            report.update(real_rifle_rounds=state['rifle_shots'],initial_drones=11,replacements=manager.get_replacement_spawned_count(),result_count=state['mode'].get_result_kill_count(),hud_validation='Native HUD getters and data; graphical layout requires later visual review')
            next_phase('done',t);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()

try:
    state['mapfile']=Path(unreal.Paths.project_dir())/'Content/Map/Lv_MainMap.umap';state['hash']=hashlib.sha256(state['mapfile'].read_bytes()).hexdigest()
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_MainMap')),'Saved actual MainMap opens without navigation changes')
    handle=unreal.register_slate_post_tick_callback(tick);level.editor_request_begin_play()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
