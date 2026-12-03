import unreal,json,re,traceback
from pathlib import Path
m=re.search(r'-CAFlowSetupReport="?([^"\s]+)',unreal.SystemLibrary.get_command_line());out=Path(m[1]);r=dict(success=False,errors=[])
try:
    assert not unreal.EditorAssetLibrary.does_asset_exist('/Game/Map/Lv_StartMap'),'Preserve existing start map'
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    settings=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.WorldSettings)[0]
    settings.set_editor_property('default_game_mode',unreal.CAMenuGameMode)
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Map/Lv_StartMap')
    r.update(success=True,created_map='/Game/Map/Lv_StartMap',game_mode=str(settings.get_editor_property('default_game_mode')))
except Exception:r['errors'].append(traceback.format_exc())
out.write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['success'],r['errors']
