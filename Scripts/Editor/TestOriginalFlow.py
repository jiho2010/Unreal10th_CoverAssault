import unreal,json,re,time,traceback,hashlib
from pathlib import Path
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
m=re.search(r'-CAOriginalFlowReport="?([^"\s]+)',unreal.SystemLibrary.get_command_line());out=Path(m[1])
r=dict(checks=[],errors=[],trace=[]);s=dict(phase='menu',started=time.monotonic());handle=None
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
def check(ok,name):
    r['checks'].append(dict(name=name,passed=bool(ok)));unreal.log('CA_FLOW '+('PASS ' if ok else 'FAIL ')+name)
    if not ok:raise AssertionError(name)
def phase(name,t):s.update(phase=name,at=t);r['trace'].append(dict(phase=name,time=t))
def finish():
    global handle
    if s.get('finishing'):return
    s['finishing']=True
    if handle is not None:unreal.unregister_slate_post_tick_callback(handle);handle=None
    r.update(success=not r['errors'] and all(c['passed'] for c in r['checks']) and s['phase']=='done',passed=sum(c['passed'] for c in r['checks']),failed=sum(not c['passed'] for c in r['checks']))
    out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    if level.is_in_play_in_editor():level.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False);unreal.SystemLibrary.quit_editor()
def tick(delta):
    try:
        if time.monotonic()-s['started']>100:raise TimeoutError(s['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        t=unreal.GameplayStatics.get_time_seconds(w);pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not isinstance(pc,unreal.CAPlayerController):return
        ui=pc.get_flow_widget()
        if not ui:return
        name=s['phase'];age=t-s.get('at',0)
        if name=='menu':
            if t<.3:return
            check(ui.get_screen()==unreal.CAUIScreen.START and pc.is_ui_only() and pc.get_editor_property('show_mouse_cursor'),'Default start map shows start menu with UIOnly and cursor')
            check(unreal.GameplayStatics.get_player_character(w,0) is None,'Menu creates no gameplay character')
            check(len(unreal.GameplayStatics.get_all_actors_of_class(w,unreal.CASpawnManager))==0,'Menu has no enemy spawning')
            check(ui.get_displayed_text('TextBlock_2')=='Cover Assault','Original title text')
            check(ui.get_displayed_text('TextBlock_0')=='게임시작' and ui.get_displayed_text('TextBlock_1')=='조작법','Original start labels')
            ui.call_method('ManualClicked');phase('manual',t)
        elif name=='manual':
            if age<.1:return
            check(ui.get_screen()==unreal.CAUIScreen.MANUAL and pc.is_ui_only(),'Manual callback switches to native manual screen')
            check(ui.get_displayed_text('TextBlock_0')=='돌아가기','Original manual return label')
            ui.call_method('BackClicked');phase('back',t)
        elif name=='back':
            if age<.1:return
            check(ui.get_screen()==unreal.CAUIScreen.START,'Manual back callback restores start menu')
            ui.call_method('StartClicked');phase('travel',t)
        elif name=='travel':
            if unreal.GameplayStatics.get_current_level_name(w,True)!='Lv_MainMap':return
            p=unreal.GameplayStatics.get_player_character(w,0)
            if not isinstance(p,unreal.CAPlayerCharacter):return
            p.set_editor_property('can_be_damaged',False)
            check(ui.get_screen()==unreal.CAUIScreen.GAMEPLAY and not pc.is_ui_only() and not pc.get_editor_property('show_mouse_cursor'),'Start callback travels to actual MainMap with gameplay input and hidden cursor')
            s.update(player=p,mode=unreal.GameplayStatics.get_game_mode(w));phase('hud',t)
        elif name=='hud':
            if age<.3:return
            p=s['player'];r['initial_hud']=dict(health=ui.get_displayed_text('PlayerHealth'),ammo=ui.get_displayed_text('PlayerBullet'),actual_health=p.get_health_component().get_current_health(),actual_ammo=p.get_weapon().get_ammo());check(ui.get_displayed_text('PlayerHealth')=='100' and ui.get_displayed_text('PlayerBullet')=='50','Original HUD starts with health100 and ammo50')
            check(not ui.is_aim_visible(),'Original Aim image hidden before aiming')
            p.set_aiming(True);phase('aim',t)
        elif name=='aim':
            if age<.2:return
            p=s['player'];check(ui.is_aim_visible(),'Aiming reveals original Aim image')
            check(p.get_weapon().try_fire(),'Real weapon fires with original HUD active');phase('ammo',t)
        elif name=='ammo':
            if age<.1:return
            p=s['player'];check(ui.get_displayed_text('PlayerBullet')=='49','HUD reflects real ammo decrement')
            p.set_editor_property('can_be_damaged',True);unreal.GameplayStatics.apply_damage(p,20,None,None,unreal.DamageType);p.set_editor_property('can_be_damaged',False);phase('health',t)
        elif name=='health':
            if age<.1:return
            p=s['player'];check(ui.get_displayed_text('PlayerHealth')=='80','HUD reflects damage to health80')
            for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.CASpawnManager):a.destroy_actor()
            drones=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.CAEnemyDrone);check(len(drones)>0,'Actual map generated native drones')
            for d in drones:d.stop_attacking()
            unreal.GameplayStatics.apply_damage(drones[0],100,None,None,unreal.DamageType);phase('count',t)
        elif name=='count':
            if age<.1:return
            p=s['player'];check(ui.get_displayed_text('killCount')=='1','Original HUD displays actual defeat count')
            p.set_editor_property('can_be_damaged',True);unreal.GameplayStatics.apply_damage(p,1000,None,None,unreal.DamageType);phase('death',t)
        elif name=='death':
            if age<1.8:return
            check(ui.get_screen()==unreal.CAUIScreen.GAMEPLAY and not pc.is_ui_only(),'HUD remains gameplay during original death delay')
            phase('result',t)
        elif name=='result':
            if ui.get_screen()!=unreal.CAUIScreen.RESULT:
                if age>1:raise TimeoutError('Result screen missing')
                return
            check(pc.is_ui_only() and pc.get_editor_property('show_mouse_cursor'),'Result enables UIOnly and cursor')
            check(ui.get_displayed_text('TextBlock_2')=='GAME OVER' and ui.get_displayed_text('KillCount')=='1','Original result title and frozen count')
            check(ui.get_displayed_text('TextBlock_0')=='다시하기' and ui.get_displayed_text('TextBlock_1')=='게임종료','Original result button labels')
            ui.call_method('RestartClicked');phase('restart',t)
        elif name=='restart':
            p=unreal.GameplayStatics.get_player_character(w,0)
            if not p or p==s['player'] or t>.5:return
            check(unreal.GameplayStatics.get_current_level_name(w,True)=='Lv_MainMap','Restart fixes original invalid MainMap request to actual Lv_MainMap')
            check(p.is_alive() and p.get_defeated_enemy_count()==0 and not unreal.GameplayStatics.get_game_mode(w).is_run_over(),'Restart resets health, count and run state')
            check(ui.get_screen()==unreal.CAUIScreen.GAMEPLAY and not pc.is_ui_only(),'Restart removes result and restores gameplay input')
            check(all(hashlib.sha256(f.read_bytes()).hexdigest()==h for f,h in s['hashes'].items()),'UI tests did not save maps')
            phase('done',t);finish()
    except Exception:r['errors'].append(traceback.format_exc());finish()
try:
    s['hashes']={f:hashlib.sha256(f.read_bytes()).hexdigest() for f in (Path(unreal.Paths.project_dir())/'Content/Map').glob('*.umap')}
    unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0');unreal.SystemLibrary.execute_console_command(None,'t.MaxFPS 120')
    check(bool(unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Lv_StartMap')),'Saved native start map loads')
    handle=unreal.register_slate_post_tick_callback(tick);level.editor_request_begin_play()
except Exception:r['errors'].append(traceback.format_exc());finish()
