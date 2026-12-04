# Unreal10th_CoverAssault

UE 5.8에서 원본 Blueprint 생존 사격 게임을 C++로 재현한 Windows 프로젝트다.

## 실행

Unreal10th_CoverAssault.uproject를 UE 5.8로 열고 기본 시작 맵 /Game/Map/Lv_StartMap에서 Play한다. 게임 시작 버튼이 /Game/Map/Lv_MainMap을 연다.

A/D 이동, Space 점프, 마우스 오른쪽 버튼을 누르는 동안 조준, 조준 중 왼쪽 버튼 사격, F 엄폐 진입/이탈, 엄폐 중 R 장전. 체력은100, 탄창은50이며 사망 몽타주 뒤2초 후 결과가 표시된다. 다시하기는 새 전투를 시작한다.

현재는 드론을 계속 보충하는 원본 구조다. 페이지·보스·목숨 회복은 이후 추가 기능이다. 보존된 PlayerLifeComponent는 현재 플레이에 연결하지 않았다.

## 구조와 검증

클래스 이름에서 CA 접두사를 제거했다. 기존 블루프린트/맵 호환을 위해 Config/DefaultEngine.ini의 클래스·열거형 리다이렉트를 유지한다. 게임 규칙은 C++, 애니메이션은 ABP_Rifle과 원본 몽타주/시퀀스를 사용한다. UI 값 갱신과 버튼 동작은 C++, 화면 배치는 편집용 위젯 블루프린트를 사용한다.

- 현재 클래스별 설명: C:/Users/user2/Desktop/CoverAssault/Validation/OriginalParity/FINAL-03/ClassStructure.md
- 최종 검증/실행 산출물: C:/Users/user2/Desktop/CoverAssault/Validation/OriginalParity/FINAL-03
- 개발 기록: C:/Users/user2/Desktop/CoverAssault/ImplementationLog.md
- 계획/범위: C:/Users/user2/Desktop/CoverAssault/DevelopmentPlan.md

현재 맵 기준 권장 검사: Scripts/TestOriginalFlow.ps1과 Scripts/TestMainMapCombat.ps1의 ReportDirectory에 새 기록 폴더를 지정한다. 자동 검사 프로세스는 엔진 자체의 언어 의존 SmokeTest를 피하도록 영어 문화권으로 실행하며 사용자의 에디터 언어 설정은 바꾸지 않는다.

Scripts는 개발/검사용이며 배포 게임의 실행 의존성이 아니다. 최종 검증 폴더의 ArchivedTools에도 보관했다. 이전 실험/중간 단계용 검사 스크립트는 그 단계의 장면을 전제로 할 수 있다. Source는 실제 C++ 코드이므로 유지한다.


## 에디터에서 수정하기 — EDITABILITY-01

동작 로직은 C++에 있고, 수치·외형·커브·UI 배치는 에디터 에셋에 저장한다. 아래 경로는 콘텐츠 브라우저의 Content 기준이다. 플레이하기 전에 에셋을 열어 수정하고 저장하면 다음 실행부터 적용된다. 이 설정 변경에는 C++ 빌드가 필요하지 않다.

| 수정 내용 | 열 위치 | 조절 항목 |
|---|---|---|
| 드론 이동·상승·하강·호버 | CoverAssault/Blueprints/BP_EnemyDrone → FlightComponent | MaxSpeed, MaxDescentSpeed, MaxVerticalSpeed, HoverAmplitude 등 |
| 드론 높이 곡선 | CoverAssault/Curves/CF_DroneHeight | 가로축 진행률0~1, 세로축 높이 비율0=시작/1=목표. 음수는 하강 출발의 작은 상승 |
| 드론 체력 | BP_EnemyDrone → HealthComponent | MaximumHealth |
| 드론 공격 | BP_EnemyDrone → Class Defaults | AttackInterval, BurstShotInterval, ShotsPerBurst, BulletClass, MuzzleSocketName |
| 드론 외형·애니메이션 | BP_EnemyDrone → Mesh | Skeletal Mesh, Materials, Anim Class, 상대 위치/크기 |
| 적 탄환 | CoverAssault/Blueprints/BP_EnemyBullet | Damage, ProjectileMovement의 InitialSpeed/MaxSpeed, Cylinder/Cone의 외형 |
| 스폰 범위·간격·종류 | Lv_MainMap → 아웃라이너에서 SpawnManager 선택 | Spawn X Radius, Spawn Y Radius(기존 SpawnRadius), SpawnHeightRange, MinSpawnDistance, SpawnInterval, DroneClass |
| 전투 지점·벽 | Lv_MainMap → MovePoint/Wall 액터 선택 | 위치, 회전, 크기와 충돌 컴포넌트 |
| 현재 맵의 엄폐물 | Lv_MainMap → Cover 액터의 컴포넌트/Details | CoverMesh/BaseMesh, InteractionArea, CoverAnchor, HealthComponent, RespawnDelay, HealthBarColor |
| 플레이어 이동·점프·카메라·체력 | CoverAssault/Blueprints/BP_CAPlayer | CharacterMovement, CameraBoom/FollowCamera, HealthComponent, 카메라 설정, DeathResultDelay |
| 무기·장전·데미지 | CoverAssault/Blueprints/BP_CARifle | WeaponMesh/Muzzle, MagazineCapacity, FireInterval, Damage, ReloadMontage, ReloadPlayRate |
| 시작·조작법·전투·결과 화면 | CoverAssault/UI/WBP_Start, WBP_Manual, WBP_Gameplay, WBP_Result | Designer에서 위치·크기·색·폰트·이미지·문구 |
| 월드 체력바 모양 | CoverAssault/UI/WBP_HealthBar | Designer의 ProgressBar. 드론/엄폐물 색은 해당 액터의 HealthBarColor |
| UI 종류·입력·화면 이동 | CoverAssault/Blueprints/BP_CAPlayerController | UI의 네 WidgetClass, Input의 MappingContext, Flow의 MenuLevelName/GameplayLevelName |
| 플레이어·컨트롤러·게임모드 연결 | CoverAssault/Blueprints/BP_CAGameMode, BP_MenuGameMode | Class Defaults의 클래스 선택. 메뉴 맵과 전투 맵은 각각 해당 BP를 사용 |

블루프린트가 간단한 데이터 화면으로 열리면 **전체 블루프린트 에디터 열기(Open Full Blueprint Editor)**를 선택한다. 왼쪽 Components에서 FlightComponent나 HealthComponent를 선택한 뒤 오른쪽 Details를 수정한다. 실행 중 생성된 드론의 Details를 수정하는 대신 BP_EnemyDrone의 기본값을 수정해야 계속 저장된다.

CF_DroneHeight는 실제 BP_EnemyDrone의 HeightCurve.ExternalCurve에 연결돼 있다. 커브 모양은 이 에셋에서 수정한다. 높이 상승량의 상한은 InitialRiseHeight, 높이 미리보기 거리는 HeightLookAheadDistance다. 시작과 끝의 커브 값은 내부에서 정규화하며 목표 높이는 MovePoint.Z+FlightHeight다.

현재 맵의 Cover·Wall·MovePoint·SpawnManager는 배치된 액터에서 직접 수정한다. BP_CACover는 기존 기본형이며 현재 메인 맵 엄폐물 전체의 공통 원본은 아니다. 배치된 액터의 개별 설정은 맵 저장으로 보관된다.

### UI 자동 갱신에 사용하는 이름

디자이너에서 배치·스타일·문구는 편집할 수 있다. 아래 이름은 C++ 자동 갱신/버튼 연결에 쓰므로 해당 기능을 유지하려면 그대로 둔다.

- 시작: StartGame, Manual / 조작법: Back
- 전투: PlayerHealth, MaxPlayerHealth, PlayerBullet, MaxPlayerBullet, killCount, Aim, WBP_PlayerHealthBar(ProgressBar)
- 결과: KillCount, Continue, GameOver / 월드 체력바: ProgressBar

새 UI는 기존 WBP를 복제해 편집하면 C++ 부모와 갱신 기능을 유지할 수 있다. 새 버튼을 추가할 때는 Owning Player를 MainPlayerController로 변환한 뒤 StartGame/ShowManual/ShowStart/Restart/Quit 호출을 연결할 수 있다. 기존 버튼은 C++에서 자동 연결하므로 중복 바인딩하지 않는다.

BP_CARifle의 OnWeaponFired/OnReloadStarted, BP_EnemyDrone의 OnProjectileFired 이벤트로 소리·이펙트 연출을 덧붙일 수 있다. 사격 판정·탄약·장전·체력·스폰·이동 규칙은 계속 C++가 담당한다. 새로운 규칙·상태나 계산 방식을 추가할 때는 C++를 수정한다.

현재 설정용 BP와 위젯에는 게임 규칙을 중복 구현하지 않았다. 편집용 UI 에셋은 기존 C++ 위젯 배치를 복사한 것이고, C++는 값 갱신과 버튼 동작을 계속 처리한다.

이번 작업은 DebugGame/Development 빌드와 저장 에셋 재열기 연결 확인까지 진행했다. 사용자 방침에 따라 플레이·전투 자동 검사와 패키징은 실행하지 않았다.
