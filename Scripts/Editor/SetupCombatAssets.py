import unreal, json
from pathlib import Path
root = Path(__file__).resolve().parents[2]
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
def required(path):
    asset = unreal.load_asset(path)
    if not asset: raise RuntimeError('Missing asset ' + path)
    return asset
def blueprint(name, parent):
    path = '/Game/CoverAssault/Blueprints/' + name
    bp = unreal.load_asset(path)
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = tools.create_asset(name, '/Game/CoverAssault/Blueprints', unreal.Blueprint, factory)
    if not bp or not isinstance(unreal.get_default_object(bp.generated_class()), parent):
        raise RuntimeError('Unexpected Blueprint parent ' + path)
    return bp
def save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    if not lib.save_loaded_asset(bp, False): raise RuntimeError('Save failed ' + bp.get_path_name())
# Only presentation assets are reused; gameplay Blueprint is redirected to its native replacement.
animation = required('/Game/Characters/Mannequins/Anims/Rifle/ABP_Rifle')
save(animation)
weapon = blueprint('BP_CARifle', unreal.CAWeapon)
wcdo = unreal.get_default_object(weapon.generated_class())
wcdo.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(required('/Game/Weapons/Rifle/Meshes/SM_Rifle'))
wcdo.set_editor_property('fire_montage', required('/Game/Characters/Mannequins/Anims/Rifle/AM_Fire'))
wcdo.set_editor_property('reload_montage', required('/Game/Characters/Mannequins/Anims/Rifle/AM_Reload'))
save(weapon)
cover = blueprint('BP_CACover', unreal.CACoverActor)
save(cover)
player = required('/Game/CoverAssault/Blueprints/BP_CAPlayer')
cdo = unreal.get_default_object(player.generated_class())
for prop, name in [('fire_action','IA_Fire'), ('reload_action','IA_Reload'), ('cover_action','IA_Cover')]:
    cdo.set_editor_property(prop, required('/Game/Characters/Input/Actions/' + name))
cdo.set_editor_property('weapon_class', weapon.generated_class())
mesh = cdo.get_component_by_class(unreal.SkeletalMeshComponent)
mesh.modify()
mesh.set_anim_instance_class(animation.generated_class())
save(player)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/CoverAssault/Maps/L_CAPrototype')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
for i, y in enumerate([-600, 600]):
    label = 'CA_Cover_' + str(i)
    if label not in existing:
        actor = actors.spawn_actor_from_class(cover.generated_class(), unreal.Vector(150, y, 0))
        actor.set_actor_label(label)
# Destructible range targets let this milestone be played without importing unfinished enemy logic.
for i, y in enumerate([-450, 0, 450]):
    label = 'CA_Target_' + str(i)
    if label not in existing:
        actor = actors.spawn_actor_from_class(cover.generated_class(), unreal.Vector(650, y, 0))
        actor.set_actor_label(label)
if not unreal.EditorLoadingAndSavingUtils.save_map(world, '/Game/CoverAssault/Maps/L_CAPrototype'):
    raise RuntimeError('Map save failed')
print('CA_COMBAT_ASSETS_COMPLETE')
