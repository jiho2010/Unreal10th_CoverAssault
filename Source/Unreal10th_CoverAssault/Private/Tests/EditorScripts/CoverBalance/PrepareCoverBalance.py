from pathlib import Path
import json,shutil
P=Path(r'C:\ChoeJiho\UnrealProjects\Unreal10th_CoverAssault');B=Path(r'C:\Users\user2\Desktop\CoverAssault');S=B/'Validation/Balance/COVER-HP-HALF-01';S.mkdir(parents=True,exist_ok=False)
for rel in ['Source/Unreal10th_CoverAssault/Private/Cover/CoverActor.cpp','Content/CoverAssault/Blueprints/BP_CACover.uasset','Content/Map/Lv_MainMap.umap']:
    out=S/'Before'/rel;out.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(P/rel,out)
source=max(Path(r'C:\Users\user2\.codex\sessions').rglob('*01a2163f-027b-7d63-aad8-5c154a7401fe*.jsonl'),key=lambda p:p.stat().st_mtime);rows=[]
for i,line in enumerate(source.open(encoding='utf-8'),1):
    try:x=json.loads(line)
    except ValueError:continue
    if x['type']=='token_usage_record':rows.append((i,x))
root=rows[-1][1]['payload']['root_turn_id'];i,x=next((i,x) for i,x in rows if x['payload']['root_turn_id']==root);v=x['payload']
(S/'StageStart.json').write_text(json.dumps(dict(stage_id='COVER-HP-HALF-01',category='Balance',stage_name='장애물 HP 절반·반동 설정 확인',source_file=str(source),start_line=i,turn_id=root,approval_request='장애물 HP 절반, 반동 조절법 확인, 프로젝트 Tests 하위 스크립트 구분',approval_timestamp_utc=x['timestamp'],before_usage={k:n-v['usage'].get(k,0) for k,n in v['thread_token_usage'].items() if isinstance(n,(float,int))},status='InProgress'),ensure_ascii=False,indent=2),encoding='utf-8')
print('Pre-change source, BP and map backed up')

