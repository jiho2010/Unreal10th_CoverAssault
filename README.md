# CoverAssault

**Unreal Engine 5.8로 만든 Windows PC 싱글플레이 생존형 엄폐 슈팅 게임**입니다. 직접 제작한 Blueprint 원본을 AI를 활용해 C++로 재구현하고, 드론 비행과 미사일 공격을 추가했습니다.

플레이어는 좌우로 이동하면서 드론을 상대합니다. 탄약이 부족하면 엄폐물 뒤에서 장전하고, 엄폐물이 파괴되면 다른 위치로 이동해야 합니다. 처치한 드론은 계속 보충되며, 플레이어가 사망하면 최종 처치 수를 확인할 수 있습니다.

## 실행 방법

준비물은 **Windows PC**, **Unreal Engine 5.8**, **Visual Studio의 C++ 게임 개발 워크로드와 Windows SDK**입니다. Visual Studio Installer에서 저장소의 [`.vsconfig`](.vsconfig)를 가져오면 프로젝트에 사용한 개발 도구 구성을 확인할 수 있습니다.

1. 저장소를 내려받고 [`Unreal10th_CoverAssault.uproject`](Unreal10th_CoverAssault.uproject)를 Unreal Engine 5.8로 엽니다.
2. 처음 열 때 C++ 모듈을 빌드하라는 창이 뜨면 **예**를 선택합니다. 자동 빌드가 실패하면 `.uproject`에서 Visual Studio 프로젝트 파일을 생성하고, 솔루션을 **Development Editor / Win64** 구성으로 빌드한 뒤 다시 엽니다.
3. 에디터에서 **Play**를 누릅니다. 기본 시작 맵은 `Lv_StartMap`입니다. 다른 맵이 열려 있다면 콘텐츠 브라우저에서 **Content → Map → Lv_StartMap**을 엽니다.
4. 시작 화면에서 **게임 시작**을 누르면 `Lv_MainMap`에서 전투가 시작됩니다.

## 조작법

| 입력 | 동작 |
| --- | --- |
| A / D | 좌우 이동 |
| 마우스 이동 | 시점 조작 |
| Space | 점프 |
| 마우스 오른쪽 버튼 누르기 | 조준 |
| 조준 중 마우스 왼쪽 버튼 | 사격 |
| 엄폐물 근처에서 F | 엄폐 진입. 엄폐 중 다시 누르면 이탈 |
| 엄폐 중 R | 장전 |

## 현재 구현된 기능

- **조준 사격과 장전:** 카메라 방향을 기준으로 명중을 판정합니다. 장전은 엄폐 중에 시작할 수 있고, 장전 애니메이션이 정상적으로 끝나고 엄폐 상태를 유지하면 탄창을 채웁니다.
- **엄폐물 파괴와 복구:** 엄폐물은 체력이 소진되면 파괴되고 일정 시간이 지나면 복구됩니다. 사용 중인 엄폐물이 파괴되면 강제로 이탈하고 장전이 취소됩니다.
- **드론 비행과 보충:** 드론은 배정된 전투 지점까지 고도를 바꾸며 비행하고, 도착하면 제자리 비행 상태에서 공격합니다. 드론이 사망하면 지점 점유를 해제하고 새 드론을 보충합니다.
- **미사일 공격:** 착탄 예정 위치에 경고를 표시합니다. 폭발 범위 안에서도 엄폐물이 경로를 막으면 플레이어 피해를 막을 수 있습니다.
- **게임 흐름:** 시작 화면에서 조작법을 확인할 수 있습니다. 전투 중 체력·탄약·처치 수를 표시합니다. 사망 연출이 시작되고 기본 2초 뒤에 결과를 표시하며, **다시하기**로 새 전투를 시작하거나 **게임 종료**를 선택할 수 있습니다.

현재 게임은 드론이 계속 보충되는 생존전입니다. 웨이브 진행, 보스전, 목숨 회복은 현재 플레이에 연결되어 있지 않습니다.

## 프로젝트 구조

게임 규칙과 상태 전환은 C++에서 처리하고, Blueprint 에셋에서 외형·애니메이션·수치와 위젯 배치를 편집합니다.

| 영역 | 주요 클래스 |
| --- | --- |
| 플레이어 입력과 조준 / 무기 | `APlayerCharacter`, `AWeapon` |
| 엄폐 상태 / 엄폐물 / 공통 체력 | `UCoverComponent`, `ACoverActor`, `UHealthComponent` |
| 드론 생성·보충 / 전투 지점 | `ASpawnManager`, `AMovePoint` |
| 드론 행동 / 비행 / 미사일 | `AEnemyDrone`, `UDroneFlightComponent`, `AEnemyMissile` |
| 전투 종료 / 화면 전환과 표시 | `AMainGameMode`, `AMainPlayerController`, `UFlowWidget` |

- [C++ 소스](Source/Unreal10th_CoverAssault)
- [게임 맵](Content/Map)
- [게임 에셋](Content/CoverAssault)
- [프로젝트 설정](Config)

## 에디터에서 조정할 수 있는 항목

| 항목 | 위치 | 주요 설정 |
| --- | --- | --- |
| 드론 이동·호버 | `BP_EnemyDrone`의 `FlightComponent`, `CF_DroneHeight` | 이동 속도, 상승·하강 속도, 높이 커브, 호버 |
| 드론 공격 | `BP_EnemyDrone`의 Class Defaults | `AttackInterval`, `MissileClass` |
| 미사일 | `BP_EnemyMissile` | 비행 속도, 착탄 경고 시간, 폭발 반경, 피해, 이펙트 |
| 드론 배치 | `Lv_MainMap`의 `SpawnManager`와 `MovePoint` | 스폰 범위·간격, 전투 지점 |
| 엄폐물 | `Lv_MainMap`에 배치된 엄폐물 | 상호작용 범위, 엄폐 위치, 체력, 복구 시간 |
| 플레이어·무기 | `BP_CAPlayer`, `BP_CARifle` | 이동·카메라·체력, 탄창 크기, 발사 간격, 장전 애니메이션 |
| 화면 구성 | `WBP_Start`, `WBP_Manual`, `WBP_Gameplay`, `WBP_Result` | 위젯 배치, 문구, 이미지 |

`BP_EnemyBullet`은 이전 탄환 공격의 보존 에셋입니다. 현재 드론의 공격을 조정하려면 `BP_EnemyMissile`을 사용합니다.

## 개발용 검사

[Scripts](Scripts)는 에디터에서 실행하는 개발용 검사 도구입니다. 게임을 실행하는 데는 필요하지 않습니다. [화면 흐름 검사](Scripts/TestOriginalFlow.ps1)는 시작 화면, 전투 진입, 사망 결과와 다시하기를 확인합니다.

```powershell
.\Scripts\TestOriginalFlow.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.8" -ReportDirectory ".\Saved\Reports\OriginalFlow-01"
```

엔진 설치 경로가 다르면 `-EngineRoot`를 바꾸고, 반복 실행할 때는 새 보고서 폴더를 지정합니다. [기존 전투 검사](Scripts/TestMainMapCombat.ps1)는 이전 탄환 및 맵 설정을 전제로 작성되었습니다. 현재 미사일 전투는 에디터에서 드론 도착, 착탄 경고, 엄폐물 파괴·복구, 드론 보충을 직접 확인하는 편이 적합합니다.
