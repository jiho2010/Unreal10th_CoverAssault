"""Read-only: lists project packages that depend on /Game packages which no longer exist on disk.
Report: -MissingDepsReport=<file>. Third-party /Game/As packs are skipped as referencers."""
import json
import os
import unreal

REPORT_ARG = '-MissingDepsReport='
out = {'broken': {}, 'errors': []}
content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())


def exists(package):
    base = os.path.join(content, package[len('/Game/'):])
    return os.path.exists(base + '.uasset') or os.path.exists(base + '.umap')


try:
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    registry.wait_for_completion()
    opts = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
    packages = {str(d.package_name) for d in registry.get_assets_by_path('/Game', recursive=True)}
    for package in sorted(packages):
        if package.startswith('/Game/As/') or package.startswith('/Game/__ExternalActors__'):
            continue
        missing = [str(dep) for dep in (registry.get_dependencies(package, opts) or [])
                   if str(dep).startswith('/Game/') and not exists(str(dep))]
        if missing:
            out['broken'][package] = missing
except Exception as error:
    out['errors'].append(repr(error))
for token in unreal.SystemLibrary.get_command_line().split():
    if token.startswith(REPORT_ARG):
        with open(token[len(REPORT_ARG):].strip('"'), 'w', encoding='utf-8') as f:
            json.dump(out, f, indent=2)
