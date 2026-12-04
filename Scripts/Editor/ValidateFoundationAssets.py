import unreal
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
player = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_Player')
controller = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_MainPlayerController')
mode = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_MainGameMode')
cdo = unreal.get_default_object(player.generated_class())
mesh = cdo.get_component_by_class(unreal.SkeletalMeshComponent)
health = cdo.get_component_by_class(unreal.HealthComponent)
checks = {
    'player_native_base': isinstance(cdo, unreal.PlayerCharacter),
    'player_health_component': health is not None and health.get_editor_property('maximum_health') == 100,
    'player_has_no_life_component': cdo.get_component_by_class(unreal.PlayerLifeComponent) is None,
    'mesh_persisted': mesh.get_skeletal_mesh_asset() is not None,
    'animation_persisted': mesh.get_editor_property('anim_class') is not None,
    'input_assets_persisted': all(cdo.get_editor_property(k) is not None for k in
        ['move_action', 'look_action', 'mouse_look_action', 'jump_action', 'aim_action']),
    'mapping_contexts_persisted': all(
        unreal.get_default_object(controller.generated_class()).get_editor_property(k) is not None
        for k in ['default_mapping_context', 'mouse_look_mapping_context']),
    'game_mode_pawn': unreal.get_default_object(mode.generated_class()).get_editor_property('default_pawn_class') == player.generated_class(),
    'game_mode_controller': unreal.get_default_object(mode.generated_class()).get_editor_property('player_controller_class') == controller.generated_class(),
}
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/CoverAssault/Maps/L_Prototype')
checks['map_game_mode'] = world.get_world_settings().get_editor_property('default_game_mode') == mode.generated_class()
output = root / 'Saved/Validation'
output.mkdir(parents=True, exist_ok=True)
(output / 'FoundationAssetReload.json').write_text(json.dumps(checks, indent=2), encoding='utf-8')
for name, ok in checks.items():
    print('COVERASSAULT_ASSET_CHECK', name, ok)
if not all(checks.values()):
    raise RuntimeError('Serialized foundation asset validation failed')
