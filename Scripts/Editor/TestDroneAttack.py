import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-CADroneAttackReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/DroneAttack.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('CA_ATTACK_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('CA_ATTACK_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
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

def tick(delta):
    try:
        if time.monotonic()-state['started'] > 100:
            raise TimeoutError('Attack test watchdog: '+state['phase'])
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
        if phase == 'pie':
            if t < .15: return
            actors={key:current(world,name) for key,name in state['names'].items()}
            if not all(actors.values()): return
            pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not pc:return
            pc.possess(actors['player'])
            path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,actors['drone'].get_actor_location(),actors['goal'].get_actor_location(),actors['drone'])
            if not path or not path.is_valid() or path.is_partial():return
            check(True,'Complete runtime navigation path prepared')
            state['actors']=actors;d=actors['drone']
            check(abs(d.get_editor_property('attack_interval')-3)<.001,'Original three second attack period')
            check(abs(d.get_editor_property('burst_shot_interval')-.2)<.001,'Original point two second shot interval')
            check(not d.can_attack() and d.get_shots_fired()==0,'No attacks before movement')
            check(d.assign_move_point(actors['goal']),'Movement begins with valid goal')
            check(not d.can_attack(),'Waiting does not enable attacks')
            next_phase('moving',t);return
        a=state['actors'];d=a['drone'];age=t-state['phase_time']
        if phase in ('moving','attack'):
            if phase=='moving':
                check(not d.can_attack() and d.get_shots_fired()==0,'No attacks during walking') if d.get_movement_state()==unreal.CADroneMovementState.MOVING and not state.get('walking_checked') else None
                if d.get_movement_state()==unreal.CADroneMovementState.MOVING:state['walking_checked']=True
                if not d.is_arrived():
                    if age>15:raise TimeoutError('Drone did not arrive')
                    return
                check(state.get('walking_checked',False),'Actual movement observed')
                check(d.can_attack(),'Arrival enables attack timer')
                check(d.get_attack_target()==a['player'],'Player zero character was acquired')
                check(d.get_shots_fired()==0,'Arrival does not fire immediately')
                state['arrival']=t;next_phase('attack',t);return
            arrival_age=t-state['arrival'];count=d.get_shots_fired()
            if arrival_age>.7 and not state.get('facing_checked'):
                to=a['player'].get_actor_location()-d.get_actor_location()
                check(d.get_actor_forward_vector().dot(to.normal())>.995,'Arrived drone faces player')
                a['player'].set_actor_location(unreal.Vector(900,-1400,90),False,False)
                state['facing_checked']=True
            if count>len(report['shot_times']):
                check(count==len(report['shot_times'])+1,'Shots were individually observed')
                report['shot_times'].append(t)
                if count==1:
                    check(2.95<=arrival_age<=3.15,'First shot waits three seconds after arrival')
                    bullets=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.CAEnemyBullet)
                    check(len(bullets)==1,'One first projectile exists')
                    b=bullets[0];state['first_bullet']=b.get_name()
                    mesh=d.get_component_by_class(unreal.SkeletalMeshComponent)
                    muzzle=mesh.get_socket_transform('Muzzle',unreal.RelativeTransformSpace.RTS_WORLD)
                    check((b.get_actor_location()-muzzle.translation).length()<40,'Projectile starts at current Muzzle socket')
                    check(abs(b.get_actor_scale3d().x-.5)<.001,'Muzzle world scale preserved')
                    check(abs(b.get_velocity().length()-1000)<1,'Projectile flies at original speed')
                    check(b.get_owner() is None and b.get_instigator() is None,'Original null owner and instigator preserved')
                    direction=a['player'].get_actor_location()-d.get_actor_location()
                    check(d.get_actor_forward_vector().dot(direction.normal())>.995,'Tracking updates after player changes position')
                elif count==3:
                    times=report['shot_times'];check(all(.18<=times[i+1]-times[i]<=.27 for i in range(2)),'Three shots retain point two second spacing')
                elif count==4:
                    check(2.95<=report['shot_times'][3]-report['shot_times'][0]<=3.1,'Next burst begins three seconds later')
                    d.stop_attacking();state['count_at_stop']=count;next_phase('stopped',t);return
            if arrival_age>5.2 and not state.get('damage_checked'):
                check(count==3,'Only three shots in first burst')
                check(abs(health(a['player'])-70)<.01,'Three real projectiles each deal ten player damage')
                check(current(world,state['first_bullet']) is None,'Projectile is destroyed after hit')
                state['damage_checked']=True
        elif phase=='stopped':
            if age<1.7:return
            check(d.get_shots_fired()==state['count_at_stop'] and not d.can_attack(),'Stopping mid burst cancels delayed shots and recurring timer')
            check(abs(health(a['player'])-60)<.01,'Already launched projectile still hits once')
            a['player'].destroy_actor();d.set_editor_property('initial_move_delay',.05)
            check(d.assign_move_point(a['goal']),'Explicit movement request restarts arrival cycle')
            next_phase('missing_target',t)
        elif phase=='missing_target':
            if age<3.6:return
            check(d.is_arrived() and d.get_attack_target() is None,'Missing player leaves no stale target')
            check(d.get_shots_fired()==4 and not d.can_attack(),'Missing target cancels attack without firing')
            state['destroyed']=d.get_name();d.destroy_actor()
            # Isolated projectile lanes above the floor, away from the combat actors.
            target=spawn(world,unreal.CAPlayerCharacter,(0,1000,90));a['target']=target
            b=spawn(world,unreal.CAEnemyBullet,(-500,1000,90));state['hit_bullet']=b.get_name()
            life=spawn(world,unreal.CAEnemyBullet,(-1000,0,2000));state['life_bullet']=life.get_name();state['life_start']=life.get_actor_location()
            pm=life.get_component_by_class(unreal.ProjectileMovementComponent)
            cap=life.get_component_by_class(unreal.CapsuleComponent)
            check(abs(life.get_editor_property('damage')-10)<.001 and abs(life.get_life_span()-5)<.1,'Original damage and five second lifespan')
            check(abs(pm.get_editor_property('initial_speed')-1000)<.001 and abs(pm.get_editor_property('max_speed')-1000)<.001 and pm.get_editor_property('projectile_gravity_scale')==0,'Original projectile movement defaults')
            check(abs(cap.get_editor_property('capsule_radius')-2.5)<.001 and abs(cap.get_editor_property('capsule_half_height')-5)<.001,'Original capsule dimensions')
            check(cap.get_collision_response_to_channel(unreal.CollisionChannel.ECC_WORLD_STATIC)==unreal.CollisionResponseType.ECR_IGNORE,'Original static world ignore policy')
            check(cap.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)==unreal.CollisionResponseType.ECR_OVERLAP and cap.get_collision_response_to_channel(unreal.CollisionChannel.ECC_WORLD_DYNAMIC)==unreal.CollisionResponseType.ECR_OVERLAP,'Original pawn and dynamic overlap policy')
            meshes=life.get_components_by_class(unreal.StaticMeshComponent)
            check(len(meshes)==2 and all(x.get_material(0).get_path_name()=='/Game/Enemy/Materials/M_EnemyBullet.M_EnemyBullet' for x in meshes),'Original projectile meshes and material load')
            next_phase('projectile',t)
        elif phase=='projectile':
            if age<.8:return
            check(abs(health(a['target'])-90)<.01,'Standalone projectile applies damage once')
            check(current(world,state['hit_bullet']) is None,'Standalone hit removes projectile')
            life=current(world,state['life_bullet']);check(life is not None,'Unhit projectile survives before lifespan')
            pos=life.get_actor_location();start=state['life_start']
            check(abs(pos.z-start.z)<.01 and abs(pos.y-start.y)<.01 and abs((pos.x-start.x)-age*1000)<40,'Projectile travels straight with zero gravity')
            cover=spawn(world,unreal.CACoverActor,(0,500,0));a['cover']=cover
            # Exercise the current cover setup as shipped; no collision override in this test.
            b=spawn(world,unreal.CAEnemyBullet,(-500,500,80));state['cover_bullet']=b.get_name()
            next_phase('cover',t)
        elif phase=='cover':
            if age<.8:return
            report['native_cover_health_after_shot']=health(a['cover'])
            report['native_cover_object_type']=str(a['cover'].get_editor_property('cover_mesh').get_collision_object_type())
            check(abs(health(a['cover'])-490)<.01,'Real cover receives ten projectile damage')
            check(current(world,state['cover_bullet']) is None,'Cover hit consumes projectile')
            next_phase('expiry',t)
        elif phase=='expiry':
            if age<4:return
            check(current(world,state['life_bullet']) is None,'Unhit projectile expires after five seconds')
            check(current(world,state['destroyed']) is None,'Destroyed drone stays removed beyond attack deadlines')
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
    actors={'drone':sub.spawn_actor_from_class(unreal.CAEnemyDrone,unreal.Vector(0,0,80)), 'goal':sub.spawn_actor_from_class(unreal.CAMovePoint,unreal.Vector(900,0,0)), 'player':sub.spawn_actor_from_class(unreal.CAPlayerCharacter,unreal.Vector(0,-1200,90))}
    state['names']={k:a.get_name() for k,a in actors.items()};report['shot_times']=[]
    unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
