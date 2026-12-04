"""Fresh-process check that Blueprint/level data now holds the assets C++ no longer hard-codes."""
import json
import unreal

REPORT_ARG = '-AssetDefaultsVerifyReport='
checks = {}


def cdo_of(path):
    bp = unreal.load_asset(path)
    return unreal.get_default_object(bp.generated_class())


try:
    drone = cdo_of('/Game/CoverAssault/Blueprints/BP_EnemyDrone')
    mesh = drone.get_editor_property('mesh')
    sk = mesh.get_skeletal_mesh_asset()
    mat = mesh.get_material(0)
    checks['drone_mesh'] = bool(sk and sk.get_path_name() == '/Game/As/Sphere_Drone/Meshes/SK_SphereDrone.SK_SphereDrone')
    checks['drone_material'] = bool(mat and mat.get_path_name() == '/Game/As/Sphere_Drone/Materials/M_White.M_White')
    missile = drone.get_editor_property('missile_class')
    checks['drone_missile_bp'] = bool(missile and 'BP_EnemyMissile' in missile.get_path_name())

    native_drone = unreal.get_default_object(unreal.EnemyDrone)
    checks['native_drone_has_no_mesh'] = native_drone.get_editor_property('mesh').get_skeletal_mesh_asset() is None

    player = cdo_of('/Game/CoverAssault/Blueprints/BP_Player')
    montage = player.get_editor_property('death_montage')
    checks['player_death_montage'] = bool(montage and montage.get_path_name() == '/Game/Characters/Mannequins/Anims/Death/AM_Death.AM_Death')
    checks['native_player_has_no_montage'] = unreal.get_default_object(unreal.PlayerCharacter).get_editor_property('death_montage') is None

    unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_MainMap')
    covers = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if isinstance(a, unreal.MainMapCoverActor)]
    concrete = '/Game/As/TreatmentStation/Materials/MaterialInstance/MI_Concrete_2.MI_Concrete_2'
    checks['cover_count'] = len(covers)
    ok = len(covers) > 0
    for cover in covers:
        m = cover.get_editor_property('cover_material')
        base = cover.get_editor_property('base_mesh').get_material(0)
        main = cover.get_editor_property('cover_mesh').get_material(0)
        ok = ok and bool(m and m.get_path_name() == concrete and base == m and main == m)
    checks['covers_use_concrete'] = ok
except Exception as error:
    checks['error'] = repr(error)

checks['success'] = all(v for k, v in checks.items() if k not in ('cover_count',)) and 'error' not in checks
for token in unreal.SystemLibrary.get_command_line().split():
    if token.startswith(REPORT_ARG):
        with open(token[len(REPORT_ARG):].strip('"'), 'w', encoding='utf-8') as f:
            json.dump(checks, f, indent=2)
