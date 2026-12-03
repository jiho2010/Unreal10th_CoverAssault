import unreal,pathlib,json,hashlib,sys,re,traceback
T=pathlib.Path(__file__).resolve().parents[2];sys.dont_write_bytecode=True;sys.path.insert(0,str(T/'Scripts/Editor'))
from MainMapCoverCommon import validate_cover,vector_values,compare_vec
f=json.loads((T/'Scripts/Editor/Data/MainMapCoverIntegration.json').read_text(encoding='utf-8'))
match=re.search(r'-CAMainMapCoversReport=(?:"([^"]+)"|(\S+))',unreal.SystemLibrary.get_command_line());out=pathlib.Path((match.group(1) or match.group(2)) if match else str(T/'Saved/Validation/MainMapCovers.json'))
r={'success':False,'errors':[],'covers':[],'map_saved':False}
try:
    mapfile=T/'Content/Map/Lv_MainMap.umap';before=hashlib.sha256(mapfile.read_bytes()).hexdigest()
    world=unreal.EditorLoadingAndSavingUtils.load_map(f['map_package']);assert world
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    for row in f['placements']:
        matches=[a for a in actors if row['tag'] in [str(t) for t in a.get_editor_property('tags')]];assert len(matches)==1
        a=matches[0];assert a.get_actor_label()==row['label'];validate_cover(a,row,next(x for x in f['original'] if x['name']==row['name']))
        r['covers'].append(dict(source_name=row['name'],actor_name=a.get_name(),passed=True))
    r['total_actors']=len(actors);assert r['total_actors']>=264
    r['map_sha256']=hashlib.sha256(mapfile.read_bytes()).hexdigest();r['hash_unchanged']=before==r['map_sha256'];assert r['hash_unchanged'];r['success']=True
except Exception:r['errors'].append(traceback.format_exc())
out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if not r['success']:raise RuntimeError('Cover map validation failed')
print('MAINMAP_COVERS',len(r['covers']),'actors',r['total_actors'])
