import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-CAReplenishmentReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/Replenishment.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('CA_REFILL_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('CA_REFILL_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()

def xy(a, b):
    return math.hypot(a.x-b.x, a.y-b.y)

def next_phase(name, t):
    state['phase'] = name
    state['phase_time'] = t

def current(world, name):
    return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == name), None)

def health(a):
    return a.get_component_by_class(unreal.CAHealthComponent).get_current_health()

def spawn(world, cls, location, rotation=unreal.Rotator()):
    transform=unreal.Transform(location=unreal.Vector(*location), rotation=rotation)
    library=unreal.get_default_object(unreal.GameplayStatics)
    a=library.call_method('BeginDeferredActorSpawnFromClass',(world,cls,transform,unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    return library.call_method('FinishSpawningActor',(a,transform,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT)) if a else None

def damage(world,a,amount):
    return unreal.GameplayStatics.apply_damage(a,amount,None,None,unreal.DamageType)

def counts(expected):
    a=state['actors'];check(a['player'].get_defeated_enemy_count()==expected,'Player count is '+str(expected))
    check(state['hud'].get_displayed_kill_count()==expected,'HUD count is '+str(expected))

def new_manager(world):
    return spawn(world,unreal.CASpawnManager,(0,0,880))

def tick(delta):
    try:
        if time.monotonic()-state['started']>110:raise TimeoutError('Replenishment watchdog: '+state['phase'])
        phase=state['phase']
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
        if phase=='pie':
            if t<.2:return
            a={k:current(world,n) for k,n in state['names'].items()}
            if not all(a.values()):return
            player=unreal.GameplayStatics.get_player_character(world,0);pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not isinstance(player,unreal.CAPlayerCharacter) or not pc:return
            hud=pc.get_hud()
            if not isinstance(hud,unreal.CAHUD):return
            path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,unreal.Vector(0,0,80),a['goal'].get_actor_location(),player)
            if not path or not path.is_valid() or path.is_partial():return
            a['player']=player;state['actors']=a;state['pc']=pc;state['hud']=hud;state['mode']=unreal.GameplayStatics.get_game_mode(world)
            player.set_editor_property('can_be_damaged',False)
            counts(0)
            check(a['manager'].get_editor_property('replenish_on_death'),'Replenishment enabled by default')
            check(a['manager'].start_initial_spawning(),'Initial batch starts')
            first=a['goal'].get_current_drone();name=first.get_name()
            check(first.get_movement_state()==unreal.CADroneMovementState.WAITING,'Initial drone killed before movement and target acquisition')
            damage(world,first,100)
            counts(1)
            check(current(world,name) is None,'Lethal source removed')
            d=a['goal'].get_current_drone();a['drone']=d
            check(isinstance(d,unreal.CAEnemyDrone) and d.get_name()!=name,'Point already owns a different replacement in same frame')
            check(health(d)==100 and not d.is_dead(),'Replacement starts at full health')
            check((d.get_actor_location()-a['manager'].get_actor_location()).length()<1,'Early-death collision does not obstruct original spawn position')
            check(d.get_move_point()==a['goal'] and a['goal'].is_occupied(),'Replacement target and ownership agree')
            check(a['manager'].get_replacement_spawned_count()==1 and a['manager'].get_total_spawned_count()==2,'Exactly one immediate replacement counted')
            check(a['manager'].get_active_drone_count()==1,'Dying actor excluded from active count')
            check(a['manager'].get_spawn_attempt_count()==1,'Initial attempt counter is separate')
            check(d.get_movement_state()==unreal.CADroneMovementState.WAITING,'Replacement uses original initial movement delay')
            next_phase('delay',t);return
        a=state['actors'];manager=a['manager'];age=t-state['phase_time']
        if phase=='delay':
            if age<.7:return
            check(a['drone'].get_movement_state()==unreal.CADroneMovementState.WAITING,'Replacement waits before original 1.5 second move delay')
            check(manager.get_total_spawned_count()==2,'No duplicate delayed replacement')
            counts(1);next_phase('movement',t)
        elif phase=='movement':
            d=a['drone']
            if d.get_movement_state()==unreal.CADroneMovementState.MOVING:state['observed_movement']=True
            if not d.is_arrived():
                if age>15:raise TimeoutError('Replacement did not arrive')
                return
            check(state.get('observed_movement',False),'Replacement actually navigates')
            check(xy(d.get_actor_location(),a['goal'].get_actor_location())<10,'Replacement reaches assigned point')
            check(d.can_attack(),'Replacement arrival enables attack')
            next_phase('attack',t)
        elif phase=='attack':
            d=a['drone']
            if d.get_shots_fired()<1:
                if age>5:raise TimeoutError('Replacement never attacked')
                return
            check(True,'Replacement fires after arrival')
            camera=spawn(world,unreal.CameraActor,(-500,0,90));camera.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(),d.get_actor_location()),False)
            state['pc'].set_view_target_with_blend(camera,0);a['camera']=camera;a['weapon']=a['player'].get_weapon();a['player'].set_aiming(True)
            state['rifle_shots']=0;state['rifle_target_name']=d.get_name();next_phase('rifle',t)
        elif phase=='rifle':
            if age<.17:return
            check(a['weapon'].try_fire(),'Rifle shot '+str(state['rifle_shots']+1));state['rifle_shots']+=1
            n=state['rifle_shots']
            if n<20:
                check(health(a['drone'])==100-5*n,'Rifle nonlethal damage '+str(n))
                check(a['player'].get_defeated_enemy_count()==1,'Nonlethal shot does not count '+str(n))
                state['phase_time']=t;return
            check(current(world,state['rifle_target_name']) is None,'Real rifle kills replacement')
            counts(2)
            check(manager.get_replacement_spawned_count()==2 and manager.get_total_spawned_count()==3,'Second lethal death replenishes once')
            check(manager.get_active_drone_count()==1,'One live replacement after rifle kill')
            check(a['weapon'].get_ammo()==30,'Original twenty round kill consumed exactly twenty ammo')
            manual=a['goal'].get_current_drone();manual.destroy_actor();counts(2)
            check(not a['goal'].is_occupied(),'Ordinary Destroy still frees point')
            next_phase('manual',t)
        elif phase=='manual':
            if age<.8:return
            check(manager.get_total_spawned_count()==3 and manager.get_active_drone_count()==0,'Ordinary deletion neither replenishes nor creates delayed spawn')
            counts(2);manager.destroy_actor()
            fail=new_manager(world);a['failure_manager']=fail
            # Auto-start discovers the existing point and creates its initial drone.
            source=a['goal'].get_current_drone();check(source is not None,'Failure fixture has initial source')
            fail.set_editor_property('drone_class',None);damage(world,source,100)
            counts(3)
            check(fail.get_replacement_attempt_count()==1 and fail.get_failed_replacement_count()==1,'Missing replacement class fails once')
            check(fail.get_total_spawned_count()==1 and fail.get_active_drone_count()==0,'Failure creates no false live drone')
            check(not a['goal'].is_occupied() and a['goal'].get_current_drone() is None,'Failure returns reservation')
            next_phase('failure',t)
        elif phase=='failure':
            if age<.8:return
            check(a['failure_manager'].get_replacement_attempt_count()==1,'Failure does not retry indefinitely')
            counts(3);a['failure_manager'].destroy_actor()
            ended=new_manager(world);source=a['goal'].get_current_drone();check(source is not None,'Shutdown fixture has initial source')
            ended.destroy_actor();damage(world,source,100)
            counts(4)
            check(not a['goal'].is_occupied(),'Death after manager destruction still returns point')
            next_phase('shutdown',t)
        elif phase=='shutdown':
            if age<.8:return
            check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.CAEnemyDrone))==0,'No replacements after manager shutdown')
            counts(4)
            a['player'].set_editor_property('can_be_damaged',True);damage(world,a['player'],100)
            check(not state['mode'].is_run_over(),'Actual player death starts result delay')
            next_phase('death_result',t)
        elif phase=='death_result':
            if age<2.1:return
            check(state['mode'].is_run_over(),'Actual player death ends run after delay')
            check(state['mode'].get_result_kill_count()==4 and state['hud'].get_displayed_result_count()==4,'Game-over result uses current four defeats')
            state['mode'].finish_run()
            check(state['mode'].get_result_kill_count()==4,'Repeated FinishRun does not reset result')
            late=spawn(world,unreal.CAEnemyDrone,(0,1000,80));damage(world,late,100)
            counts(5)
            check(state['mode'].get_result_kill_count()==4 and state['hud'].get_displayed_result_count()==4,'Displayed result remains the snapshot from run end')
            fresh=spawn(world,unreal.CAPlayerCharacter,(1000,1000,90))
            check(fresh.get_defeated_enemy_count()==0,'Fresh player starts a new count at zero')
            report['real_rifle_rounds']=state['rifle_shots'];report['player_count']=a['player'].get_defeated_enemy_count();report['game_over_count']=state['mode'].get_result_kill_count()
            next_phase('done',t);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()

try:
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False);state['editor_world']=world
    unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0].set_editor_property('default_game_mode',unreal.CAGameMode)
    sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    floor=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(0,0,-10));floor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'));floor.set_actor_scale3d(unreal.Vector(40,40,.2))
    bounds=sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(0,0,150));bounds.set_actor_scale3d(unreal.Vector(10,10,3))
    sub.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(0,-1200,90))
    a={'goal':sub.spawn_actor_from_class(unreal.CAMovePoint,unreal.Vector(900,0,0)),'manager':sub.spawn_actor_from_class(unreal.CASpawnManager,unreal.Vector(0,0,880))}
    a['manager'].set_editor_property('auto_start_initial_spawn',False);state['names']={k:v.get_name() for k,v in a.items()}
    unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation');handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
