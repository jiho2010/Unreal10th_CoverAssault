"""Moves asset references that used to be hard-coded in C++ constructors into Blueprint/level data.

Idempotent: re-running only re-applies the same values. Run with -run=pythonscript.
Writes a JSON report to the path given by -AssetDefaultsReport=<file>.
"""
import json
import unreal

REPORT_ARG = '-AssetDefaultsReport='
DRONE_BP = '/Game/CoverAssault/Blueprints/BP_EnemyDrone'
PLAYER_BP = '/Game/CoverAssault/Blueprints/BP_Player'
DRONE_MESH = '/Game/As/Sphere_Drone/Meshes/SK_SphereDrone.SK_SphereDrone'
DRONE_MATERIAL = '/Game/As/Sphere_Drone/Materials/M_White.M_White'
DEATH_MONTAGE = '/Game/Characters/Mannequins/Anims/Death/AM_Death.AM_Death'
COVER_MATERIAL = '/Game/As/TreatmentStation/Materials/MaterialInstance/MI_Concrete_2.MI_Concrete_2'
MAIN_MAP = '/Game/Map/Lv_MainMap'

report = {'success': False, 'steps': []}


def step(name, ok, detail=''):
    report['steps'].append({'name': name, 'ok': bool(ok), 'detail': detail})
    unreal.log(('COVERASSAULT_ASSET_DEFAULTS OK ' if ok else 'COVERASSAULT_ASSET_DEFAULTS FAIL ') + name + ' ' + detail)
    return ok


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError('Missing asset ' + path)
    return asset


def cdo_of(bp_path):
    bp = load(bp_path)
    return bp, unreal.get_default_object(bp.generated_class())


def run():
    # 1) Drone mesh + material -> BP_EnemyDrone
    bp, cdo = cdo_of(DRONE_BP)
    mesh = cdo.get_editor_property('mesh')
    mesh.set_editor_property('skeletal_mesh_asset', load(DRONE_MESH))
    mesh.set_material(0, load(DRONE_MATERIAL))
    bp.modify()
    step('drone_mesh_set', mesh.get_skeletal_mesh_asset() is not None)
    step('drone_saved', unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False))

    # 2) Death montage -> BP_Player
    bp, cdo = cdo_of(PLAYER_BP)
    cdo.set_editor_property('death_montage', load(DEATH_MONTAGE))
    bp.modify()
    step('player_death_montage_set', cdo.get_editor_property('death_montage') is not None)
    step('player_saved', unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False))

    # 3) Cover material -> the placed AMainMapCoverActor instances in Lv_MainMap
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAIN_MAP)
    material = load(COVER_MATERIAL)
    covers = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if isinstance(a, unreal.MainMapCoverActor)]
    for cover in covers:
        cover.modify()
        cover.set_editor_property('cover_material', material)
    step('cover_material_set', len(covers) > 0, '%d covers' % len(covers))
    step('map_saved', unreal.EditorLoadingAndSavingUtils.save_map(world, MAIN_MAP))
    report['cover_count'] = len(covers)
    report['success'] = all(s['ok'] for s in report['steps'])


try:
    run()
except Exception as error:  # report, never crash the commandlet silently
    report['error'] = repr(error)
    unreal.log_error('COVERASSAULT_ASSET_DEFAULTS ERROR ' + repr(error))
finally:
    for token in unreal.SystemLibrary.get_command_line().split():
        if token.startswith(REPORT_ARG):
            with open(token[len(REPORT_ARG):].strip('"'), 'w', encoding='utf-8') as f:
                json.dump(report, f, indent=2)
