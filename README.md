# Cover Assault

UE 5.8에서 기존 블루프린트 게임을 C++ 중심으로 재구현하는 프로젝트입니다.

## 현재 상태

단계 1 기반 구현과 헤드리스 실행 검사 완료:
- A/D 좌우 이동, Space 점프, 마우스 시점, 우클릭 조준.
- 편집 가능한 목숨/피격 무적/회복 정책.
- 최소 HUD, 게임오버, Enter로 현재 테스트 맵 재시작.
- 테스트 맵: /Game/CoverAssault/Maps/L_CAPrototype.

무기·엄폐·드론·페이지·보스는 아직 구현되지 않았습니다.
목숨 5개와 보스 회복 2개는 초기 테스트 값입니다. 실제 페이지/보스 이벤트는 이후 단계에서 연결합니다.
최종 화면 디자인과 원본 조작감 비교는 아직 검증하지 않았습니다.

## 실행

Unreal10th_CoverAssault.uproject를 UE 5.8로 열고 L_CAPrototype에서 Play 합니다.
개발 콘솔의 CAHit로 피격을 확인할 수 있습니다. 짧은 간격의 피격은 무적 시간 동안 무시됩니다.
목숨을 모두 잃으면 Enter로 현재 맵을 다시 시작합니다.

## 검증

PowerShell에서 Scripts/TestFoundation.ps1을 실행합니다.
EngineRoot 옵션으로 엔진 설치 경로, SkipBuild 옵션으로 빌드 생략을 지정할 수 있습니다.
결과는 Saved/Validation과 Saved/Automation/Foundation에 기록됩니다.

현재 검사는 NullRHI를 사용하므로 화면 렌더링/애니메이션 외관 확인을 대체하지 않습니다.
프로젝트 MCP 설정은 유지하며 검사 프로세스에서만 에디터 도구 플러그인을 제외합니다.

개발 순서/원본 기준: C:/Users/user2/Desktop/CoverAssault/DevelopmentPlan.md
실제 구현 순서/클래스 책임/검증과 문제 이력: C:/Users/user2/Desktop/CoverAssault/ImplementationLog.md

문서와 평가 기록의 기준 위치는 C:/Users/user2/Desktop/CoverAssault입니다.
