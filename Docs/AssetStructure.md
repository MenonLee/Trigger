# 에셋 폴더 사용 안내

정리일: 2026-11-02. Unreal Engine의 참조 갱신 기능으로 이동하고, World Partition 맵은 전용 Rename/Duplicate Builder로 외부 액터를 함께 이동했다.

## Content 구조

```text
Content/
├─ Assets/                         외부에서 받은 제작용 에셋
│  ├─ Environment/PostApo/          사막 정착지 배경, 원본 레벨·메시·머티리얼
│  ├─ Characters/Quantum/           전신 캐릭터·의상·기본 이동·시연 맵
│  └─ Weapons/Rifle/                1인칭 팔·소총·애니메이션·시연 구성
├─ Game/                           프로젝트에서 사용하는 게임 기능
│  ├─ Characters/Prototype/         현재 기본 캐릭터·컨트롤러·GameMode
│  └─ Input/                       기본 입력 액션·매핑
├─ Templates/                      현재 참조 중인 언리얼 템플릿
│  ├─ Mannequins/                  매니퀸·애니메이션·리그
│  ├─ ThirdPerson/                  기본 테스트 맵
│  └─ LevelPrototyping/             프로토타입 블록·재질·예제
├─ Sandbox/                        기존 연습 작업 보존
│  ├─ Maps/                        Level_01 연습 맵
│  ├─ Vehicle/Assets/              Sketchfab 차량
│  ├─ Fab/                         기존 Fab 농가·Megascans 자료
│  └─ Materials/                   연습 맵 재질
├─ __ExternalActors__/             엔진 관리 파일: 직접 이동·삭제 금지
└─ __ExternalObjects__/            엔진 관리 파일: 직접 이동·삭제 금지
```

`Game`의 기존 BP는 기본 ThirdPerson 프로토타입이다. 아직 개인전·LAN·봇 기능이 구현되었다는 뜻은 아니다. 추후 제작한 맵·UI·AI는 `Game` 아래 역할별 폴더에 둔다.

## 주요 경로

- PostApo: `/Game/Assets/Environment/PostApo/Levels/PostApo`
- Rifle 데모: `/Game/Assets/Weapons/Rifle/Maps/LV_Demonstration`
- Quantum 시연: `/Game/Assets/Characters/Quantum/Map/Map`
- 기존 기본 맵: `/Game/Templates/ThirdPerson/Lvl_ThirdPerson`
- 기존 기본 GameMode: `/Game/Game/Characters/Prototype/BP_ThirdPersonGameMode`
- 기존 차량 연습 맵: `/Game/Sandbox/Maps/Level_01`

기본 실행 맵과 GameMode는 기존 동작을 유지하면서 새 경로로 설정을 갱신한다. 게임 에셋의 원본 이름은 가능한 유지했다.

## 프로젝트 밖 보관 자료

백업 위치: `D:\UnrealWorkspace\Study02_Backup_20261102_BeforeAssetCleanup`

- `Content/`, `Config/`, `Source/`, `Study02.uproject`: 정리 전 전체 백업
- `PostApo_WithPreservedEditorEdits.umap`: 정리 전 에디터의 미저장 변경을 저장한 PostApo 추가 사본
- `ArchivedUnused/StylizedBridge/`: 다른 보존 에셋에서 참조하지 않는 별도 다리 환경 패키지
- `ArchivedUnused/__ExternalActors__/NewMap/`: 원본 `/Game/NewMap`이 없는 외부 액터 자료
- `ArchivedUnused/PostApoBrokenExample/Untitled.umap`: 기존 AR 클래스 의존성 경고가 있는 예제 맵의 정리 전 원본

보관한 에셋은 영구 삭제하지 않았다. 복원이 필요하면 에디터를 닫고 백업 상태 및 경로를 확인한 뒤 복원한다. 정리 전 백업 전체를 현재 Content에 단순 병합하면 중복 경로가 생길 수 있으므로 피한다.

## 유지한 자료와 주의점

- 기본 맵은 ThirdPerson BP·Input·Mannequins·LevelPrototyping을 참조하므로 템플릿을 통째로 삭제하지 않았다.
- 기존 차량 연습 맵이 3DAssets·Fab·Materials를 참조하므로 Sandbox로 함께 보존했다.
- Quantum·Rifle의 의상 변형·Voxel·데모도 아직 사용할 수 있어 보존했다.
- 차량 에셋 일부는 이동 전 검사에서 빈 MeshDescription·충돌 경고가 있었다. 이 정리는 해당 모델의 수리 작업을 포함하지 않는다.
- PostApo의 `Untitled` 예제 맵은 기존 AugmentedReality 클래스 참조 경고와 저장 문제가 있어 활성 Content에서 제외하고 정리 전 원본을 보관했다. 주 PostApo 맵·Overview는 유지한다.
- 폴더 변경만으로 실제 플레이 FPS가 개선되는 것은 아니다.

## 다음 작업 규칙

1. 탐색기에서 `.uasset`·`.umap`을 직접 이동하지 않는다.
2. 에디터에서 이동하고 참조와 설정을 갱신한다.
3. World Partition 맵은 외부 액터를 포함해 엔진의 전용 도구로 처리한다.
4. 기본 맵·GameMode·코드·설정 파일의 문자열 경로도 확인한다.
5. 파일을 정리하기 전에 참조 검사와 프로젝트 밖 백업을 수행한다.

정리 과정의 원본 감사·이동 목록·검증 기록은 `Saved/AssetOrganization/`에 저장한다. 최종 검증 결과는 해당 폴더의 보고서를 기준으로 확인한다.

## 완료한 검증

- World Partition 맵 두 개의 전용 이동 도구 실행 성공
- 새 경로의 핵심 에셋 14개 로드 성공
- 기본 ThirdPerson·Quantum 시연·Rifle 시연·PostApo 맵 로드 성공
- PostApo의 로드된 액터 2,691개: 정리 전 보존 기록과 일치
- 이전 주요 폴더의 등록 에셋 0개
- 새로 누락된 의존 대상 0개: 남은 누락 대상은 정리 전 감사에도 없던 경로만 해당
- 이전 중복 에셋 20개 통합, 리다이렉터 참조 갱신, 빈 폴더 정리

기존에 누락된 경로를 참조하는 메타데이터/에셋 기록은 남아 있다. 전체 패키징·쿠킹·LAN 플레이와 기존 차량 메시 수리는 이번 정리의 검증 범위에 포함하지 않았다. 자세한 수치는 `Saved/AssetOrganization/final_validation.json`을 참고한다.
