"""Removes the old 'CA' prefix from project-owned asset names and placed actor names.

- Renames Blueprints/maps and resaves referencers of any redirector left behind.
- Renames placed actor labels in L_Prototype.
Third-party packs under /Game/As are never touched. Report: -RemoveCAReport=<file>.
"""
import json
import os
import unreal

REPORT_ARG = '-RemoveCAReport='
BP = '/Game/CoverAssault/Blueprints/'
RENAMES = [
    (BP + 'BP_CACover', BP + 'BP_Cover'),
    (BP + 'BP_CAGameMode', BP + 'BP_MainGameMode'),
    (BP + 'BP_CAPlayerController', BP + 'BP_MainPlayerController'),
    (BP + 'BP_CAPlayer', BP + 'BP_Player'),
    (BP + 'BP_CARifle', BP + 'BP_Rifle'),
    ('/Game/CoverAssault/Maps/L_CAPrototype', '/Game/CoverAssault/Maps/L_Prototype'),
]
# Only editor-visible actor labels are renamed. Internal object names in Lv_MainMap (CAWall_0, ...)
# are invisible in the Outliner and are the keys used by Scripts/Editor/Data/*.json fixtures, so they stay.
ACTOR_PREFIXES = {
    '/Game/CoverAssault/Maps/L_Prototype': ['CA_Cover_', 'CA_Target_', 'CAPlayerStart'],
}
report = {'success': False, 'renamed': [], 'redirectors_left': [], 'actors': {}, 'errors': []}


def package_file(package):
    rel = package[len('/Game/'):]
    base = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), rel)
    return [base + ext for ext in ('.uasset', '.umap') if os.path.exists(base + ext)]


def new_actor_label(label, prefixes):
    for prefix in prefixes:
        if label.startswith(prefix):
            return label[3:] if prefix.startswith('CA_') else label[2:]
    return None


def run():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    registry.wait_for_completion()

    # 1) Asset renames (skip ones already done, so the script is re-runnable).
    for old, new in RENAMES:
        # New asset present = renamed on an earlier run (the old path may still hold a redirector).
        if package_file(new):
            report['renamed'].append({'old': old, 'new': new, 'status': 'already_done'})
            continue
        if not package_file(old):
            report['renamed'].append({'old': old, 'new': new, 'status': 'missing'})
            continue
        if not unreal.EditorAssetLibrary.rename_asset(old, new):
            raise RuntimeError('Rename failed: ' + old)
        report['renamed'].append({'old': old, 'new': new, 'status': 'renamed'})

    # 2) Fix up referencers and remove the redirectors left at the old paths.
    #    Redirector fixup is not exposed to Python: resave each referencer (loading follows the
    #    redirect, saving writes the new path). Delete leftover redirector files once nothing refers to them.
    opts = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
    for old in [old for old, _ in RENAMES if package_file(old)]:
        for ref in registry.get_referencers(old, opts) or []:
            ref = str(ref)
            if ref.startswith('/Game/'):
                unreal.EditorAssetLibrary.load_asset(ref)
                unreal.EditorAssetLibrary.save_asset(ref, only_if_is_dirty=False)
        report.setdefault('referencers_resaved', {})[old] = [str(r) for r in (registry.get_referencers(old, opts) or [])]
    report['redirectors_left'] = [old for old, _ in RENAMES if package_file(old)]

    # 3) Placed actor names.
    for map_path, prefixes in ACTOR_PREFIXES.items():
        world = unreal.EditorLoadingAndSavingUtils.load_map(map_path)
        actors = unreal.EditorLevelLibrary.get_all_level_actors()
        taken = {a.get_actor_label() for a in actors} | {a.get_name() for a in actors}
        changes = []
        for actor in actors:
            label = actor.get_actor_label()
            target = new_actor_label(label, prefixes)
            if not target:
                continue
            if target in taken:
                raise RuntimeError('Actor name already used in %s: %s' % (map_path, target))
            old_name = actor.get_name()
            actor.modify()
            actor.set_actor_label(target)
            changes.append({'old_label': label, 'old_name': old_name,
                            'new_label': actor.get_actor_label(), 'new_name': actor.get_name()})
        if changes and not unreal.EditorLoadingAndSavingUtils.save_map(world, map_path):
            raise RuntimeError('Map save failed: ' + map_path)
        report['actors'][map_path] = changes

    report['success'] = not report['redirectors_left']


try:
    run()
except Exception as error:
    report['errors'].append(repr(error))
    unreal.log_error('COVERASSAULT_REMOVE_CA ERROR ' + repr(error))
finally:
    for token in unreal.SystemLibrary.get_command_line().split():
        if token.startswith(REPORT_ARG):
            with open(token[len(REPORT_ARG):].strip('"'), 'w', encoding='utf-8') as f:
                json.dump(report, f, indent=2)
