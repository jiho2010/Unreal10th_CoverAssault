import unreal, json, hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[2]
fixture = json.loads((root / 'Scripts/Editor/Data/MainMapEnvironment.json').read_text(encoding='utf-8-sig'))
map_file = root / 'Content/Map/Lv_MainMap.umap'
before = hashlib.sha256(map_file.read_bytes()).hexdigest()
world = unreal.EditorLoadingAndSavingUtils.load_map(fixture['map_package'])
if not world:
    raise RuntimeError('Main map could not be loaded for read-only inspection')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
by_name = {a.get_name(): a for a in actors}
results = []
for expected in fixture['native_actors']:
    actor = by_name.get(expected['name'])
    item = dict(name=expected['name'], expected_class=expected['class'], found=bool(actor))
    ok = bool(actor and actor.get_class().get_path_name() == expected['class'])
    if actor:
        location = actor.get_actor_location()
        rotation = actor.get_actor_rotation()
        item['location_matches'] = all(abs(getattr(location, axis) - expected['location'][axis]) < .001 for axis in ('x', 'y', 'z'))
        item['rotation_matches'] = all(abs((getattr(rotation, axis) - expected['rotation'][axis] + 180) % 360 - 180) < .001 for axis in ('pitch', 'yaw', 'roll'))
        ok = ok and item['location_matches'] and item['rotation_matches']
        if isinstance(actor, unreal.StaticMeshActor):
            mesh = actor.get_component_by_class(unreal.StaticMeshComponent).get_editor_property('static_mesh')
            item['mesh'] = mesh.get_path_name() if mesh else None
            item['mesh_loaded'] = bool(mesh)
            ok = ok and bool(mesh)
    item['passed'] = bool(ok)
    results.append(item)
after = hashlib.sha256(map_file.read_bytes()).hexdigest()
result = dict(total=len(results), passed=sum(r['passed'] for r in results),
    total_loaded_actors=len(actors), static_mesh_actors=sum(isinstance(a, unreal.StaticMeshActor) for a in actors),
    map_loaded=True, map_saved=False, map_sha256_unchanged=(before == after),
    legacy_blueprint_actors_not_validated=22, results=results)
output = root / 'Saved/Validation/MainMapLayout.json'
output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
print('COVERASSAULT_MAINMAP_LAYOUT', result['passed'], '/', result['total'], 'map unchanged', result['map_sha256_unchanged'])
if result['passed'] != result['total'] or before != after:
    raise RuntimeError('Main map environment layout mismatch')
