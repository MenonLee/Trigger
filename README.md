# Trigger

Unreal Engine 5.7 기반 LAN 개인전 FPS 프로토타입입니다.

## 프로젝트 열기

Git LFS 설치 후 다음 명령으로 에셋까지 내려받습니다.

```sh
git clone --branch develop https://github.com/MenonLee/Trigger.git
cd Trigger
git lfs pull
```

UE 5.7 및 Unreal C++ 빌드 도구가 설치된 Visual Studio 환경에서 `Study02.uproject`를 엽니다. 필요하면 프로젝트 파일을 생성하고 `Study02Editor`를 Development Editor / Win64로 빌드합니다. 빌드 결과물과 캐시는 저장소에 포함하지 않습니다.

## 현재 작업 상태

- 에셋을 `Content/Assets`, 게임 기능을 `Content/Game`으로 정리
- `Content/Game/Maps/PostApo_LAN_Test`: 임시 LAN 테스트 맵
- `Content/Game/Maps/PostApo_Rifle_Test`: 1인칭 소총 테스트 맵
- 소총 데모 기반 이동·점프·정조준·재장전·연발 사격
- 정조준 카메라 전환 0.5초, FOV 90 → 65, 정조준 시 감도 감소
- 점프 시작·공중·착지 상태의 정조준 전환 추가

- 1인칭/3인칭 전환, 전신 애니메이션, 전투 HUD
- 서버 판정 사격·탄약·재장전, 체력 100 / 소총 피해 25 / 사망 후 3초 리스폰
- 서버 킬 집계, 실제 킬 수/순위 HUD, 최근 처치 킬로그 동기화

에디터의 호스트+클라이언트 2인 환경에서 양방향 피격, 체력 동기화, 벽에 의한 차단, 사망 및 리스폰 후 입력 복구를 확인했습니다. 상세 동작과 재검사 절차는 [체력·피해·리스폰](Docs/Combat.md)을 참고하세요. 경기 진행·로비·봇은 후속 구현 대상이며, 전체 패키징과 별도 PC LAN 통합 테스트는 아직 완료하지 않았습니다.

## 협업

- 기획과 역할별 작업 순서: [3인 작업계획](Docs/LAN_FPS_개인전_기획안_및_3인_작업계획.md)
- 에셋 경로와 관리 규칙: [에셋 구조](Docs/AssetStructure.md)
- `.uasset`·`.umap`은 Git LFS로 관리하며, 동일 블루프린트와 맵의 동시 편집은 팀 내에서 조율합니다.
- `Saved`, `Intermediate`, `DerivedDataCache`, `Binaries`, 로컬 백업은 공유하지 않습니다.
- `Tools/Start-LANTest.ps1` 사용 전 본인 PC의 Unreal Editor 설치 경로를 설정합니다.
