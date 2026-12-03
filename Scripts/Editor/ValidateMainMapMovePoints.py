import unreal,pathlib,json,hashlib,traceback,sys,re
T=pathlib.Path(unreal.Paths.project_dir());sys.dont_write_bytecode=True;sys.path.insert(0,str(T/'Scripts/Editor'))
from MainMapCoverCommon import compare_vec,validate_cover
f=json.loads((T/'Scripts/Editor/Data/MainMapMovePointIntegration.json').read_text(encoding='utf-8'))
def vals(v,names):return [float(getattr(v,n)) for n in names]
def snapshot(a):
 d=dict(name=a.get_name(),cls=a.get_class().get_path_name(),label=a.get_actor_label(),location=vals(a.get_actor_location(),('x','y','z')),rotation=vals(a.get_actor_rotation(),('pitch','yaw','roll')),scale=vals(a.get_actor_scale3d(),('x','y','z')),tags=[str(t) for t in a.get_editor_property('tags')],hidden=a.is_hidden_ed())
 if isinstance(a,unreal.StaticMeshActor):
  c=a.get_component_by_class(unreal.StaticMeshComponent);mesh=c.get_editor_property('static_mesh')
  d['mesh']=mesh.get_path_name() if mesh else None;d['materials']=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]
 return d
def validate_point(a,row):
 assert isinstance(a,unreal.CAMovePoint)
 assert compare_vec(vals(a.get_actor_location(),('x','y','z')),row['location'])
 assert compare_vec(vals(a.get_actor_rotation(),('pitch','yaw','roll')),row['rotation'],True)
 assert compare_vec(vals(a.get_actor_scale3d(),('x','y','z')),row['scale'])
 assert compare_vec(vals(a.get_target_location(),('x','y','z')),row['location'])
 assert not a.is_occupied() and a.get_current_drone() is None and a.get_editor_property('can_spawn')==row['can_spawn']
 return True

match=re.search(r'-CAMainMapMovePointsReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line());out=pathlib.Path((match.group(1) or match.group(2)) if match else str(T/'Saved/Validation/MainMapMovePoints.json'))
r={'success':False,'map_saved':False,'errors':[],'points':[]}
try:
 mapfile=T/'Content/Map/Lv_MainMap.umap';before=hashlib.sha256(mapfile.read_bytes()).hexdigest();world=unreal.EditorLoadingAndSavingUtils.load_map(f['map_package']);assert world
 actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors();byname={a.get_name():a for a in actors};bytag={}
 for a in actors:
  for tag in a.get_editor_property('tags'):bytag.setdefault(str(tag),[]).append(a)
 for name,expected in f['existing_actors'].items():
  assert name in byname,'Missing existing actor '+name
  actual=snapshot(byname[name])
  for key in ('cls','label','tags','hidden','mesh','materials'):
   if key in expected:assert actual.get(key)==expected[key],name+' '+key
  for key in ('location','rotation','scale'):assert compare_vec(actual[key],expected[key],key=='rotation'),name+' '+key
 for row in f['points']:
  matches=bytag.get(row['tag'],[]);assert len(matches)==1
  a=matches[0];assert a.get_name()==row['actor_name'] and a.get_actor_label()==row['label'];validate_point(a,row)
  r['points'].append(dict(source_name=row['source_name'],actor_name=a.get_name(),passed=True))
 walls=json.loads((T/'Scripts/Editor/Data/MainMapWallIntegration.json').read_text(encoding='utf-8'))
 for row in walls['walls']:
  a=bytag[row['source_tag']][0];assert isinstance(a,unreal.CAWall);center,extent=a.get_actor_bounds(False)
  assert (center-unreal.Vector(*row['expected_bounds']['center'])).length()<.2 and (extent-unreal.Vector(*row['expected_bounds']['extent'])).length()<.2
  box=a.get_component_by_class(unreal.BoxComponent);assert box.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY and box.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)==unreal.CollisionResponseType.ECR_BLOCK and box.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA)==unreal.CollisionResponseType.ECR_IGNORE
 covers=json.loads((T/'Scripts/Editor/Data/MainMapCoverIntegration.json').read_text(encoding='utf-8'))
 for row in covers['placements']:validate_cover(bytag[row['tag']][0],row,next(x for x in covers['original'] if x['name']==row['name']))
 assert sum(isinstance(a,unreal.CAMovePoint) for a in actors)==11 and not any(isinstance(a,unreal.CASpawnManager) for a in actors) and not any(isinstance(a,unreal.CAEnemyDrone) for a in actors)
 settings=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0];mode=settings.get_editor_property('default_game_mode');assert (mode.get_path_name() if mode else None)==f['game_mode']
 r.update(total_actors=len(actors),existing_actors_preserved=len(f['existing_actors']),walls_verified=7,covers_verified=3,pending_original_tags=[tag for tag in walls['required_actor_tags'] if tag not in bytag],hash_unchanged=before==hashlib.sha256(mapfile.read_bytes()).hexdigest(),map_sha256=hashlib.sha256(mapfile.read_bytes()).hexdigest());assert r['hash_unchanged'] and len(r['pending_original_tags'])==1;r['success']=True
except Exception:r['errors'].append(traceback.format_exc())
out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if not r['success']:raise RuntimeError('Move point map validation failed')
print('MAINMAP_MOVE_POINTS',len(r['points']),'existing',r['existing_actors_preserved'],'remaining',len(r['pending_original_tags']))
