"""Repoints Blueprint class defaults that still referenced the pre-rename (BP_CA*) packages.

BP_MainGameMode: DefaultPawnClass -> BP_Player, PlayerControllerClass -> BP_MainPlayerController
BP_Player: WeaponClass -> BP_Rifle
Idempotent. Report: -FixClassRefsReport=<file>.
"""
import json
import unreal

REPORT_ARG = '-FixClassRefsReport='
BP = '/Game/CoverAssault/Blueprints/'
FIXES = [
    ('BP_MainGameMode', 'default_pawn_class', 'BP_Player'),
    ('BP_MainGameMode', 'player_controller_class', 'BP_MainPlayerController'),
    ('BP_Player', 'weapon_class', 'BP_Rifle'),
]
report = {'success': False, 'fixes': [], 'errors': []}


def bp_class(name):
    bp = unreal.load_asset(BP + name)
    if bp is None:
        raise RuntimeError('Missing ' + BP + name)
    return bp, bp.generated_class()


try:
    touched = {}
    for owner, prop, value in FIXES:
        bp, cls = bp_class(owner)
        cdo = unreal.get_default_object(cls)
        before = cdo.get_editor_property(prop)
        _, target = bp_class(value)
        bp.modify()
        cdo.set_editor_property(prop, target)
        after = cdo.get_editor_property(prop)
        report['fixes'].append({'asset': owner, 'property': prop,
                                'before': before.get_path_name() if before else None,
                                'after': after.get_path_name() if after else None})
        touched[owner] = bp
    for name, bp in touched.items():
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        if not unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False):
            raise RuntimeError('Save failed ' + name)
    report['success'] = all(f['after'] and value in f['after'] for f, (_, _, value) in zip(report['fixes'], FIXES))
except Exception as error:
    report['errors'].append(repr(error))
    unreal.log_error('COVERASSAULT_FIX_CLASS_REFS ERROR ' + repr(error))
finally:
    for token in unreal.SystemLibrary.get_command_line().split():
        if token.startswith(REPORT_ARG):
            with open(token[len(REPORT_ARG):].strip('"'), 'w', encoding='utf-8') as f:
                json.dump(report, f, indent=2)
