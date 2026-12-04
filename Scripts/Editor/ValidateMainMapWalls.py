import unreal,json,pathlib,hashlib,traceback,re
T=pathlib.Path(__file__).resolve().parents[2]
f=json.loads((T/'Scripts/Editor/Data/MainMapWallIntegration.json').read_text(encoding='utf-8'))
match=re.search(r'-MainMapWallsReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line())
out=pathlib.Path((match.group(1) or match.group(2)) if match else str(T/'Saved/Validation/MainMapWalls.json'))
r={'success':False,'errors':[],'environment':[],'walls':[],'map_saved':False}
def vals(v,names):return [float(getattr(v,n)) for n in names]
def snapshot(a):
 d=dict(name=a.get_name(),cls=a.get_class().get_path_name(),label=a.get_actor_label(),location=vals(a.get_actor_location(),('x','y','z')),rotation=vals(a.get_actor_rotation(),('pitch','yaw','roll')),scale=vals(a.get_actor_scale3d(),('x','y','z')),tags=[str(t) for t in a.get_editor_property('tags')],hidden=a.is_hidden_ed())
 if isinstance(a,unreal.StaticMeshActor):
  c=a.get_component_by_class(unreal.StaticMeshComponent);mesh=c.get_editor_property('static_mesh')
  d['mesh']=mesh.get_path_name() if mesh else None;d['materials']=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]
 return d
try:
 mapfile=T/'Content/Map/Lv_MainMap.umap';before=hashlib.sha256(mapfile.read_bytes()).hexdigest()
 world=unreal.EditorLoadingAndSavingUtils.load_map(f['source_package']);assert world,'Cannot load integrated map'
 actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors();byname={a.get_name():a for a in actors};bytag={}
 for a in actors:
  for tag in a.get_editor_property('tags'):bytag.setdefault(str(tag),[]).append(a)
 for name,expected in f['environment'].items():
  actor=byname.get(name);item={'name':name,'passed':False};r['environment'].append(item)
  assert actor,'Missing environment actor '+name
  actual=snapshot(actor)
  for key in ('cls','label','tags','hidden','mesh','materials'):
   if key in expected:assert actual.get(key)==expected[key],name+' '+key
  for key in ('location','rotation','scale'):
   for a,b in zip(actual[key],expected[key]):assert abs((a-b+180)%360-180 if key=='rotation' else a-b)<.001,name+' '+key
  item['passed']=True
 for row in f['walls']:
  item={'source_name':row['name'],'passed':False};r['walls'].append(item)
  matches=bytag.get(row['source_tag'],[]);assert len(matches)==1,'Missing or duplicate source tag '+row['name']
  a=matches[0];assert isinstance(a,unreal.Wall) and a.get_name()==row['actor_name'] and a.get_actor_label()==row['label']
  for actual,expected,key in [(vals(a.get_actor_location(),('x','y','z')),row['location'],'location'),(vals(a.get_actor_rotation(),('pitch','yaw','roll')),row['rotation'],'rotation'),(vals(a.get_actor_scale3d(),('x','y','z')),row['scale'],'scale')]:
   assert all(abs((x-y+180)%360-180 if key=='rotation' else x-y)<.001 for x,y in zip(actual,expected)),row['name']+' '+key
  center,extent=a.get_actor_bounds(False);assert (center-unreal.Vector(*row['expected_bounds']['center'])).length()<.2 and (extent-unreal.Vector(*row['expected_bounds']['extent'])).length()<.2
  box=a.get_component_by_class(unreal.BoxComponent)
  assert box.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY and box.get_collision_object_type()==unreal.CollisionChannel.ECC_WORLD_DYNAMIC
  for ch in (unreal.CollisionChannel.ECC_PAWN,unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionChannel.ECC_VISIBILITY,unreal.CollisionChannel.ECC_WORLD_STATIC,unreal.CollisionChannel.ECC_WORLD_DYNAMIC,unreal.CollisionChannel.ECC_PHYSICS_BODY,unreal.CollisionChannel.ECC_VEHICLE,unreal.CollisionChannel.ECC_DESTRUCTIBLE):
   assert box.get_collision_response_to_channel(ch)==(unreal.CollisionResponseType.ECR_BLOCK if ch==unreal.CollisionChannel.ECC_PAWN else unreal.CollisionResponseType.ECR_IGNORE)
  assert box.get_editor_property('hidden_in_game') and box.get_editor_property('can_ever_affect_navigation') and not box.get_editor_property('dynamic_obstacle')
  item.update(passed=True,actor_name=a.get_name())
 settings=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0];mode=settings.get_editor_property('default_game_mode')
 assert (mode.get_path_name() if mode else None)==f['default_game_mode'],'Game mode override changed'
 r['total_actors']=len(actors);r['native_walls']=sum(isinstance(a,unreal.Wall) for a in actors)
 r['environment_passed']=sum(a['passed'] for a in r['environment']);r['walls_passed']=sum(a['passed'] for a in r['walls'])
 r['pending_original_actor_tags']=[tag for tag in f['required_actor_tags'] if tag not in bytag]
 r['map_sha256']=hashlib.sha256(mapfile.read_bytes()).hexdigest();r['map_hash_unchanged']=before==r['map_sha256'];assert r['map_hash_unchanged']
 assert r['native_walls']==7 and r['environment_passed']==254 and r['walls_passed']==7
 r['success']=True
except Exception:r['errors'].append(traceback.format_exc())
out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if not r['success']:raise RuntimeError('Integrated wall map validation failed; see '+str(out))
print('COVERASSAULT_MAINMAP_WALLS',r['walls_passed'],'environment',r['environment_passed'],'pending',len(r['pending_original_actor_tags']))
