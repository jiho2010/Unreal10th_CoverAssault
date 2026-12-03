import unreal, json
from pathlib import Path
root = Path(__file__).resolve().parents[2]
player = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_CAPlayer')
weapon = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_CARifle')
cover = unreal.load_asset('/Game/CoverAssault/Blueprints/BP_CACover')
cdo = unreal.get_default_object(player.generated_class())
wcdo = unreal.get_default_object(weapon.generated_class())
ccdo = unreal.get_default_object(cover.generated_class())
animation = unreal.load_asset('/Game/Characters/Mannequins/Anims/Rifle/ABP_Rifle')
mesh = cdo.get_component_by_class(unreal.SkeletalMeshComponent)
checks = {
    'native_weapon': isinstance(wcdo, unreal.CAWeapon),
    'native_cover': isinstance(ccdo, unreal.CACoverActor),
    'weapon_reference': cdo.get_editor_property('weapon_class') == weapon.generated_class(),
    'combat_inputs': all(cdo.get_editor_property(k) for k in ['fire_action','reload_action','cover_action']),
    'rifle_mesh': wcdo.get_component_by_class(unreal.StaticMeshComponent).get_editor_property('static_mesh') is not None,
    'rifle_animation': mesh.get_editor_property('anim_class') == animation.generated_class(),
    'montages': bool(wcdo.get_editor_property('fire_montage') and wcdo.get_editor_property('reload_montage')),
    'weapon_defaults': wcdo.get_editor_property('magazine_capacity') == 50 and abs(wcdo.get_editor_property('fire_interval') - .15) < .001 and wcdo.get_editor_property('damage') == 5,
    'cover_defaults': ccdo.get_component_by_class(unreal.CAHealthComponent).get_editor_property('maximum_health') == 500 and ccdo.get_editor_property('respawn_delay') == 5,
    'no_legacy_gameplay_blueprints': not (root/'Content/Characters/Blueprints/BP_Player.uasset').exists() and not (root/'Content/Weapons/Rifle/BP_Rifle.uasset').exists()
}
health_widget = ccdo.get_component_by_class(unreal.WidgetComponent)
checks['native_cover_health_widget'] = bool(health_widget and health_widget.get_editor_property('widget_class') == unreal.CAHealthBarWidget.static_class())
checks['cover_health_widget_layout'] = bool(health_widget and health_widget.get_editor_property('space') == unreal.WidgetSpace.WORLD
    and health_widget.get_editor_property('draw_size') == unreal.IntPoint(200, 5)
    and health_widget.get_editor_property('relative_location') == unreal.Vector(0, 0, 170)
    and abs(abs(health_widget.get_editor_property('relative_rotation').yaw) - 180) < .001)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/CoverAssault/Maps/L_CAPrototype')
placed = [a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a, unreal.CACoverActor)]
checks['placed_cover_and_targets'] = len(placed) == 5
output = root/'Saved/Validation'
output.mkdir(parents=True, exist_ok=True)
(output/'CombatAssetReload.json').write_text(json.dumps(checks, indent=2), encoding='utf-8')
for name, ok in checks.items(): print('CA_COMBAT_ASSET_CHECK', name, ok)
if not all(checks.values()): raise RuntimeError('Combat asset validation failed')
