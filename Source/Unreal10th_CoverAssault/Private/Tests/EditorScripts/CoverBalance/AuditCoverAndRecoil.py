import unreal,json,traceback
from pathlib import Path
S=Path(r'C:\Users\user2\Desktop\CoverAssault\Validation\Balance\COVER-HP-HALF-01');r={'success':False,'errors':[]}
def health(a):return a.get_editor_property('health_component').get_editor_property('maximum_health')
def placement(a):
    p=a.get_actor_location();q=a.get_actor_rotation();v=a.get_actor_scale3d()
    return dict(name=a.get_name(),cls=a.get_class().get_path_name(),location=[p.x,p.y,p.z],rotation=[q.pitch,q.yaw,q.roll],scale=[v.x,v.y,v.z])
try:
    cover=unreal.load_asset('/Game/CoverAssault/Blueprints/BP_CACover');r['bp_maximum_health']=health(unreal.get_default_object(cover.generated_class()))
    rifle=unreal.load_asset('/Game/CoverAssault/Blueprints/BP_CARifle');weapon=unreal.get_default_object(rifle.generated_class());montage=weapon.get_editor_property('fire_montage')
    r['weapon']={'fire_interval':weapon.get_editor_property('fire_interval'),'fire_montage':montage.get_path_name() if montage else None}
    if montage:
        for field in ['blend_in','blend_out','rate_scale']:
            try:
                value=montage.get_editor_property(field)
                r['weapon'][field]=value.get_editor_property('blend_time') if field!='rate_scale' else value
            except Exception:r['weapon'][field]='not exposed'
        task=unreal.AssetExportTask();task.object=montage;task.exporter=unreal.ObjectExporterT3D();task.filename=str(S/'FireMontage.t3d');task.automated=True;task.prompt=False;task.replace_identical=True
        r['weapon']['exported']=unreal.Exporter.run_asset_export_task(task)
    world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_MainMap');assert world
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    r['placements']=sorted([placement(a) for a in actors],key=lambda a:a['name'])
    r['covers']=[dict(name=a.get_name(),maximum_health=health(a)) for a in actors if isinstance(a,unreal.CoverActor)]
    r['success']=True
except Exception:r['errors'].append(traceback.format_exc())
(S/'BeforeAudit.json').write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8');unreal.SystemLibrary.quit_editor()

