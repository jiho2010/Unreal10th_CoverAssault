import unreal, json, time, math, re, traceback
from pathlib import Path

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
match = re.search(r'-CAWallReport=(?:"([^"]+)"|(\S+))', unreal.SystemLibrary.get_command_line())
output = Path((match.group(1) or match.group(2)) if match else str(Path(unreal.Paths.project_saved_dir()) / 'Validation/Wall.json'))
report = dict(checks=[], trace=[], errors=[], scene_saved=False, pie_started=False)
state = dict(phase='navigation', started=time.monotonic(), phase_time=0.0, last_trace=-1.0)
handle = None
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def check(ok, name):
    report['checks'].append(dict(name=name, passed=bool(ok)))
    unreal.log('CA_WALL_CHECK ' + ('PASS ' if ok else 'FAIL ') + name)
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
    unreal.log('CA_WALL_RESULT=' + ('PASSED' if report['success'] else 'FAILED'))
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

def points(path):
    return list(path.get_editor_property('path_points'))

def path_across(world, drone):
    return unreal.NavigationSystemV1.find_path_to_location_synchronously(world,unreal.Vector(0,-700,80),unreal.Vector(0,700,80),drone)

def tick(delta):
    try:
        if time.monotonic()-state['started']>110:raise TimeoutError('Wall PIE watchdog: '+state['phase'])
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
                    nav.set_editor_property('agent_radius',100)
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
            path=path_across(world,a['drone'])
            if not path or not path.is_valid() or path.is_partial():return
            state['actors']=a;state['pc']=unreal.GameplayStatics.get_player_controller(world,0)
            check(max(abs(p.x) for p in points(path))>1000,'Navigation routes around original width rather than crossing wall')
            report['path_with_wall']=[[p.x,p.y,p.z] for p in points(path)]
            box=a['wall'].get_component_by_class(unreal.BoxComponent)
            check(box.get_editor_property('hidden_in_game'),'Wall shape hidden during gameplay')
            check(not a['wall'].get_components_by_class(unreal.StaticMeshComponent),'Wall has no rendered mesh')
            check(box.get_collision_object_type()==unreal.CollisionChannel.ECC_WORLD_DYNAMIC,'Original world dynamic object type')
            check(box.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY,'Original query only collision')
            check(box.get_editor_property('can_ever_affect_navigation') and not box.get_editor_property('dynamic_obstacle'),'Original regular navigation geometry policy')
            check(box.get_editor_property('use_system_default_obstacle_area_class') and box.get_editor_property('area_class_override') is None,'Original default area settings retained')
            # Actual root capsule sweeps in the PIE physics world.
            a['shooter'].set_actor_location(unreal.Vector(-700,400,90),True,False)
            check(a['shooter'].get_actor_location().y<0,'Player capsule cannot sweep through thin wall')
            a['shooter'].set_actor_location(unreal.Vector(-1600,-1600,90),False,False)
            a['drone'].set_actor_location(unreal.Vector(0,700,80),True,False)
            check(a['drone'].get_actor_location().y<0,'Drone capsule cannot sweep through wall')
            a['drone'].set_actor_location(unreal.Vector(0,-700,80),False,False)
            check(a['drone'].assign_move_point(a['goal']),'Drone begins a real navigation request around wall')
            state['pc'].set_view_target_with_blend(a['camera'],0);a['shooter'].set_aiming(True)
            check(health(a['target'])==100,'Target behind wall starts with full health')
            next_phase('rifle',t);return
        a=state['actors'];age=t-state['phase_time']
        if phase=='rifle':
            if age<.3:return
            check(a['shooter'].get_weapon().try_fire(),'Real camera based rifle trace fires across wall')
            check(health(a['target'])==95,'Rifle trace ignores wall and hits pawn behind it')
            bullet=spawn(world,unreal.CAEnemyBullet,(700,-500,90),unreal.Rotator(pitch=0,yaw=90,roll=0));state['bullet_name']=bullet.get_name()
            next_phase('projectile_crossing',t)
        elif phase=='projectile_crossing':
            if age<.6:return
            bullet=current(world,state['bullet_name'])
            check(bullet is not None and bullet.get_actor_location().y>0,'Enemy projectile crosses wall without being consumed')
            next_phase('projectile_hit',t)
        elif phase=='projectile_hit':
            if age<.8:return
            check(health(a['target'])==85,'Enemy projectile crosses wall and delivers ten damage to target')
            check(current(world,state['bullet_name']) is None,'Projectile consumed at target instead of wall')
            next_phase('navigation_move',t)
        elif phase=='navigation_move':
            d=a['drone'];loc=d.get_actor_location()
            if d.get_movement_state()==unreal.CADroneMovementState.MOVING:state['observed_moving']=True
            state['max_drone_x']=max(state.get('max_drone_x',0),abs(loc.x))
            if not d.is_arrived():
                if age>18:raise TimeoutError('Drone could not travel around wall')
                return
            check(state.get('observed_moving',False),'Actual drone navigation movement observed')
            check(state['max_drone_x']>1000,'Actual drone travels around wall end')
            check(xy(loc,a['goal'].get_actor_location())<10,'Drone reaches goal behind wall')
            a['wall'].destroy_actor();unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
            next_phase('wall_removed',t)
        elif phase=='wall_removed':
            if age<.8 or unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):return
            path=path_across(world,a['drone'])
            if not path or not path.is_valid() or path.is_partial() or max(abs(p.x) for p in points(path))>50:
                if age>15:raise TimeoutError('Navigation did not update after wall removal')
                return
            check(True,'Removing wall restores direct navigation path')
            report['path_without_wall']=[[p.x,p.y,p.z] for p in points(path)];report['max_drone_x']=state['max_drone_x']
            next_phase('done',t);finish()
    except Exception:
        report['errors'].append(traceback.format_exc());finish()

try:
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False);state['editor_world']=world
    unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0].set_editor_property('default_game_mode',unreal.GameModeBase)
    sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    # Confirm all seven exported placements without touching the imported map.
    data=json.loads((Path(__file__).parent/'Data/WallPlacement.json').read_text(encoding='utf-8'))
    for row in data:
        pitch,yaw,roll=row['rotation'];w=sub.spawn_actor_from_class(unreal.CAWall,unreal.Vector(*row['location']),unreal.Rotator(pitch=pitch,yaw=yaw,roll=roll));w.set_actor_scale3d(unreal.Vector(*row['scale']))
        center,extent=w.get_actor_bounds(False)
        check((center-unreal.Vector(*row['expected_bounds']['center'])).length()<.2 and (extent-unreal.Vector(*row['expected_bounds']['extent'])).length()<.2,'Original placement bounds match '+row['name'])
        w.destroy_actor()
    floor=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(0,0,-10));floor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'));floor.set_actor_scale3d(unreal.Vector(60,60,.2))
    bounds=sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(0,0,150));bounds.set_actor_scale3d(unreal.Vector(20,20,4))
    sub.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(-1800,-1800,150))
    a={'wall':sub.spawn_actor_from_class(unreal.CAWall,unreal.Vector()),'drone':sub.spawn_actor_from_class(unreal.CAEnemyDrone,unreal.Vector(0,-700,80)),'goal':sub.spawn_actor_from_class(unreal.CAMovePoint,unreal.Vector(0,700,0)),'shooter':sub.spawn_actor_from_class(unreal.CAPlayerCharacter,unreal.Vector(-700,-400,90)),'target':sub.spawn_actor_from_class(unreal.CAPlayerCharacter,unreal.Vector(700,600,90)),'camera':sub.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(700,-600,90),unreal.Rotator(pitch=0,yaw=90,roll=0))}
    state['names']={k:v.get_name() for k,v in a.items()};unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
    handle=unreal.register_slate_post_tick_callback(tick);state['started']=time.monotonic()
except Exception:
    report['errors'].append(traceback.format_exc());finish()
