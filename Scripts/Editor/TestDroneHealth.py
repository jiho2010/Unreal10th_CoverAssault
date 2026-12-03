import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-CADroneHealthReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/DroneHealth.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('CA_HEALTH_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('CA_HEALTH_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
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

def damage(world, actor, amount):
    return unreal.GameplayStatics.apply_damage(actor,amount,None,None,unreal.DamageType)

def bar(d):
    return d.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()

def bind(d,p):
    return p.try_reserve() and p.bind_drone(d) and d.assign_move_point(p)

def tick(delta):
    try:
        if time.monotonic()-state['started']>110:raise TimeoutError('Health test watchdog: '+state['phase'])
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
            pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not pc:return
            pc.possess(a['player']);state['pc']=pc
            path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,unreal.Vector(0,0,80),a['goal'].get_actor_location(),a['player'])
            if not path or not path.is_valid() or path.is_partial():return
            state['actors']=a
            check(a['manager'].start_initial_spawning(),'One point manager creates initial drone')
            d=a['goal'].get_current_drone();a['drone']=d;state['drone_name']=d.get_name()
            check(isinstance(d,unreal.CAEnemyDrone),'Manager creates native drone')
            check(health(d)==100 and not d.is_dead(),'Original initial health is one hundred')
            w=d.get_component_by_class(unreal.WidgetComponent);state['widget']=bar(d)
            check(isinstance(state['widget'],unreal.CAHealthBarWidget),'Native health bar widget initialized')
            check(abs(state['widget'].get_health_percent()-1)<.001,'Initial health bar is full')
            color=state['widget'].get_fill_color()
            check(abs(color.r-1)<.001 and abs(color.g)<.001 and abs(color.b)<.001,'Original red health bar fill')
            check(w.get_draw_size()==unreal.Vector2D(200,10),'Original health bar draw size')
            loc=w.get_editor_property('relative_location')
            check(abs(loc.x-10)<.001 and abs(loc.y)<.001 and abs(loc.z-100)<.001,'Original health bar relative placement')
            check(str(w.get_collision_profile_name())=='UI','Original UI collision profile')
            check(w.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA)==unreal.CollisionResponseType.ECR_OVERLAP,'Original camera channel overlap response')
            damage(world,d,5)
            check(health(d)==95 and not d.is_dead(),'Generic ApplyDamage reduces drone health')
            check(abs(bar(d).get_health_percent()-.95)<.001,'Health change updates bar immediately')
            d.get_component_by_class(unreal.CAHealthComponent).reset_health()
            check(health(d)==100 and bar(d).get_health_percent()==1,'Fixture reset restores full health and display')
            # Extra actors are spawned after the manager snapshots the single initial point.
            p=spawn(world,unreal.CAMovePoint,(900,600,0));wait=spawn(world,unreal.CAEnemyDrone,(0,600,80))
            check(bind(wait,p),'Waiting drone owns its point')
            check(wait.get_movement_state()==unreal.CADroneMovementState.WAITING,'Waiting death test has active initial delay')
            state['waiting_name']=wait.get_name();a['waiting_point']=p
            damage(world,wait,100)
            check(current(world,state['waiting_name']) is None,'Lethal waiting damage removes drone immediately')
            check(not p.is_occupied() and p.get_current_drone() is None,'Waiting death returns point immediately')
            p2=spawn(world,unreal.CAMovePoint,(900,-600,0));moving=spawn(world,unreal.CAEnemyDrone,(0,-600,80));moving.set_editor_property('initial_move_delay',.05)
            check(bind(moving,p2),'Moving death fixture owns its point')
            a['moving']=moving;a['moving_point']=p2;state['moving_name']=moving.get_name()
            next_phase('moving',t);return
        a=state['actors'];d=a['drone'];age=t-state['phase_time']
        if phase=='moving':
            moving=a['moving']
            if moving.get_movement_state()==unreal.CADroneMovementState.MOVING and not state.get('moving_killed'):
                check(True,'Actual movement observed before lethal damage')
                damage(world,moving,150)
                check(current(world,state['moving_name']) is None,'Overkill removes navigating drone immediately')
                check(not a['moving_point'].is_occupied(),'Moving death returns its own point')
                state['moving_killed']=True
            if not d.is_arrived() or not state.get('moving_killed'):
                if age>15:raise TimeoutError('Movement/death setup incomplete')
                return
            check(current(world,state['waiting_name']) is None,'Waiting drone is removed before delay can execute')
            check(current(world,state['moving_name']) is None,'Moving drone is removed')
            check(d.can_attack(),'Surviving arrived drone can attack')
            next_phase('burst',t)
        elif phase=='burst':
            if d.get_shots_fired()<1:
                if age>5:raise TimeoutError('Arrived drone never fired')
                return
            # Real weapon camera trace, aimed from a fixed validation camera.
            camera=spawn(world,unreal.CameraActor,(-500,0,90))
            rotation=unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(),d.get_actor_location())
            camera.set_actor_rotation(rotation,False);state['pc'].set_view_target_with_blend(camera,0)
            a['camera']=camera;a['weapon']=a['player'].get_weapon();a['player'].set_aiming(True)
            check(a['weapon'].get_editor_property('damage')==5,'Original rifle damage remains five')
            check(a['weapon'].get_ammo()==50,'Rifle starts with original fifty rounds')
            state['shots']=0;next_phase('shoot',t)
        elif phase=='shoot':
            if age<.17:return
            weapon=a['weapon'];state['last_live_shots']=d.get_shots_fired();check(weapon.try_fire(),'Actual rifle trace shot '+str(state['shots']+1))
            state['shots']+=1;n=state['shots']
            expected=max(0,100-5*n)
            if n<20:
                check(health(d)==expected,'Rifle applies expected health after shot '+str(n))
                check(abs(state['widget'].get_health_percent()-expected/100)<.001,'Rifle updates displayed health after shot '+str(n))
                check(not d.is_dead() and a['goal'].is_occupied(),'Nonlethal shot preserves drone and occupancy '+str(n))
                state['phase_time']=t;return
            check(current(world,state['drone_name']) is None,'Twentieth rifle shot destroys the drone')
            check(not a['goal'].is_occupied() and a['goal'].get_current_drone() is None,'Lethal rifle shot releases occupied point')
            check(weapon.get_ammo()==30,'Exactly twenty rifle rounds consumed')
            state['shots_on_death']=state['last_live_shots']
            next_phase('cleanup',t)
        elif phase=='cleanup':
            if age<5.5:return
            check(current(world,state['drone_name']) is None,'Killed drone stays removed beyond burst and movement deadlines')
            check(a['manager'].get_total_spawned_count()==1 and a['manager'].get_active_drone_count()==0,'Initial manager does not replenish deaths in this stage')
            check(not a['goal'].is_occupied() and a['goal'].get_current_drone() is None,'Point stays free after delayed callbacks')
            check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.CAEnemyBullet))==0,'Existing projectiles finish without new dead-drone shots')
            check(len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.CAEnemyDrone))==0,'All three lethal scenarios remain destroyed')
            cover=spawn(world,unreal.CACoverActor,(-900,900,0));cw=cover.get_component_by_class(unreal.WidgetComponent).get_user_widget_object();col=cw.get_fill_color()
            check(abs(col.r-.704348)<.0001 and abs(col.g-.451776)<.0001 and abs(col.b)<.001,'Shared widget retains original gold cover tint')
            damage(world,cover,100)
            check(abs(cw.get_health_percent()-.8)<.001,'Cover health display still updates after widget reuse')
            report['rifle_rounds']=state['shots'];report['shots_at_death']=state['shots_on_death'];report['initial_spawn_total']=a['manager'].get_total_spawned_count()
            next_phase('done',t);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()

try:
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0')
    unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False);state['editor_world']=world
    unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0].set_editor_property('default_game_mode',unreal.GameModeBase)
    sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    floor=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(0,0,-10));floor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'));floor.set_actor_scale3d(unreal.Vector(40,40,.2))
    bounds=sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(0,0,150));bounds.set_actor_scale3d(unreal.Vector(10,10,3))
    sub.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(-1400,-1400,150))
    a={'goal':sub.spawn_actor_from_class(unreal.CAMovePoint,unreal.Vector(900,0,0)),'manager':sub.spawn_actor_from_class(unreal.CASpawnManager,unreal.Vector(0,0,80)),'player':sub.spawn_actor_from_class(unreal.CAPlayerCharacter,unreal.Vector(0,-1200,90))}
    a['manager'].set_editor_property('auto_start_initial_spawn',False)
    a['manager'].set_editor_property('replenish_on_death',False)
    state['names']={k:v.get_name() for k,v in a.items()}
    unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
