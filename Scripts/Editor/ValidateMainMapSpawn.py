import unreal,pathlib,json,hashlib,traceback,sys,re
T=pathlib.Path(__file__).resolve().parents[2];sys.dont_write_bytecode=True;sys.path.insert(0,str(T/'Scripts/Editor'))
from MainMapCoverCommon import compare_vec,validate_cover
f=json.loads((T/'Scripts/Editor/Data/MainMapSpawnIntegration.json').read_text(encoding='utf-8'))
def vals(v,names):return [float(getattr(v,n)) for n in names]
def snapshot(a):
 d=dict(name=a.get_name(),cls=a.get_class().get_path_name(),label=a.get_actor_label(),location=vals(a.get_actor_location(),('x','y','z')),rotation=vals(a.get_actor_rotation(),('pitch','yaw','roll')),scale=vals(a.get_actor_scale3d(),('x','y','z')),tags=[str(t) for t in a.get_editor_property('tags')],hidden=a.is_hidden_ed())
 if isinstance(a,unreal.StaticMeshActor):
  c=a.get_component_by_class(unreal.StaticMeshComponent);mesh=c.get_editor_property('static_mesh')
  d['mesh']=mesh.get_path_name() if mesh else None;d['materials']=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]
 return d

match=re.search(r'-CAMainMapSpawnReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line());out=pathlib.Path((match.group(1) or match.group(2)) if match else str(T/'Saved/Validation/MainMapSpawn.json'))
r={'success':False,'errors':[],'map_saved':False}
try:
 mapfile=T/'Content/Map/Lv_MainMap.umap';before=hashlib.sha256(mapfile.read_bytes()).hexdigest();world=unreal.EditorLoadingAndSavingUtils.load_map(f['map_package']);assert world
 actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors();byname={a.get_name():a for a in actors};bytag={}
 for a in actors:
  for tag in a.get_editor_property('tags'):bytag.setdefault(str(tag),[]).append(a)
 for name,e in f['existing_actors'].items():
  assert name in byname;actual=snapshot(byname[name])
  for key in ('cls','label','tags','hidden','mesh','materials'):
   if key in e:assert actual.get(key)==e[key],name+' '+key
  for key in ('location','rotation','scale'):assert compare_vec(actual[key],e[key],key=='rotation'),name+' '+key
 row=f['manager'];matches=bytag.get(row['tag'],[]);assert len(matches)==1;a=matches[0];assert isinstance(a,unreal.CASpawnManager) and a.get_actor_label()==row['label']
 assert compare_vec(vals(a.get_actor_location(),('x','y','z')),row['location']) and compare_vec(vals(a.get_actor_rotation(),('pitch','yaw','roll')),row['rotation'],True) and compare_vec(vals(a.get_actor_scale3d(),('x','y','z')),row['scale'])
 assert a.get_editor_property('auto_start_initial_spawn') and a.get_editor_property('replenish_on_death') and abs(a.get_editor_property('spawn_interval')-.5)<.001 and a.get_editor_property('drone_class').get_path_name()==row['drone_class']
 pf=json.loads((T/'Scripts/Editor/Data/MainMapMovePointIntegration.json').read_text(encoding='utf-8'))
 for row in pf['points']:
  point=bytag[row['tag']][0];assert isinstance(point,unreal.CAMovePoint) and not point.is_occupied() and point.get_current_drone() is None and point.get_editor_property('can_spawn')
  assert compare_vec(vals(point.get_target_location(),('x','y','z')),row['location'])
 covers=json.loads((T/'Scripts/Editor/Data/MainMapCoverIntegration.json').read_text(encoding='utf-8'))
 for row in covers['placements']:validate_cover(bytag[row['tag']][0],row,next(x for x in covers['original'] if x['name']==row['name']))
 walls=json.loads((T/'Scripts/Editor/Data/MainMapWallIntegration.json').read_text(encoding='utf-8'))
 for row in walls['walls']:
  wall=bytag[row['source_tag']][0];center,extent=wall.get_actor_bounds(False);assert isinstance(wall,unreal.CAWall) and (center-unreal.Vector(*row['expected_bounds']['center'])).length()<.2 and (extent-unreal.Vector(*row['expected_bounds']['extent'])).length()<.2
 assert not unreal.GameplayStatics.get_all_actors_of_class(world,unreal.CAEnemyDrone)
 pending=[tag for tag in walls['required_actor_tags'] if tag not in bytag];assert not pending
 r.update(total_actors=len(actors),existing_actors_preserved=len(f['existing_actors']),points_verified=11,covers_verified=3,walls_verified=7,pending_original_tags=pending,map_sha256=hashlib.sha256(mapfile.read_bytes()).hexdigest());r['hash_unchanged']=before==r['map_sha256'];assert r['hash_unchanged'];r['success']=True
except Exception:r['errors'].append(traceback.format_exc())
out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if not r['success']:raise RuntimeError('MainMap manager reload failed')
print('MAINMAP_MANAGER_RELOADED',r['total_actors'],'pending',len(r['pending_original_tags']))
