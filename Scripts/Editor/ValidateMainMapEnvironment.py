import unreal, json, hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[2]
fixture = json.loads((root / 'Scripts/Editor/Data/MainMapEnvironment.json').read_text(encoding='utf-8'))
mapping = fixture['mappings']
if len(mapping) != 52:
    raise RuntimeError('Expected 52 original map environment dependencies')

results = []
for row in mapping:
    old = row['original_package']
    new = row['target_package']
    old_object = old + '.' + old.rsplit('/', 1)[1]
    new_object = new + '.' + new.rsplit('/', 1)[1]
    # StaticLoadObject exercises CoreRedirects without deserializing the level.
    redirected = unreal.load_object(None, old_object)
    direct = unreal.load_object(None, new_object)
    ok = bool(redirected and direct and redirected == direct and redirected.get_path_name() == new_object)
    material_checks = []
    empty_slots = []
    allowed_empty = row.get('allowed_empty_material_slots', [])
    if isinstance(direct, unreal.StaticMesh):
        for index, slot in enumerate(direct.get_editor_property('static_materials')):
            bound = bool(slot.get_editor_property('material_interface'))
            if not bound:
                empty_slots.append(index)
            material_checks.append(bound or index in allowed_empty)
        material_checks.append(empty_slots == allowed_empty)
    elif isinstance(direct, unreal.MaterialInstanceConstant):
        material_checks = [bool(direct.get_editor_property('parent'))]
    else:
        ok = False
    results.append(dict(original=old_object, expected=new_object,
        loaded=redirected.get_path_name() if redirected else None,
        asset_class=direct.get_class().get_name() if direct else None,
        redirected_to_same_object=ok, material_links_valid=all(material_checks),
        empty_material_slots=empty_slots, allowed_empty_material_slots=allowed_empty,
        checked_material_links=len(material_checks)))

map_file = root / 'Content/Map/Lv_MainMap.umap'
result = dict(passed=sum(r['redirected_to_same_object'] and r['material_links_valid'] for r in results),
    total=len(results), map_sha256=hashlib.sha256(map_file.read_bytes()).hexdigest(),
    map_loaded_or_saved=False, results=results)
output = root / 'Saved/Validation/MainMapEnvironment.json'
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
print('COVERASSAULT_MAINMAP_ENVIRONMENT', result['passed'], '/', result['total'])
if result['passed'] != result['total']:
    raise RuntimeError('Main map environment redirect or material link validation failed')
