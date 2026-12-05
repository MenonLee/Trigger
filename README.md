# Trigger

Unreal Engine 5.7 기반 LAN 개인전 FPS 프로토타입입니다.

## 프로젝트 열기

Git LFS 설치 후 다음 명령으로 에셋까지 내려받습니다.

```sh
git clone --branch develop https://github.com/MenonLee/Trigger.git
cd Trigger
git lfs pull
```

UE 5.7 및 Unreal C++ 빌드 도구가 설치된 Visual Studio 환경에서 `Trigger.uproject`를 엽니다. 필요하면 프로젝트 파일을 생성하고 `TriggerEditor`를 Development Editor / Win64로 빌드합니다. 빌드 결과물과 캐시는 저장소에 포함하지 않습니다.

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
- `Content/Game/Maps/Trigger_Menu`: 전경/창문/캐릭터 카메라를 사용하는 메인 메뉴·LAN 방 목록·대기실
- 방 생성·검색·IP 직접 연결, 참가자 준비 동기화, 봇 추가/제거, 전투 맵 이동 및 나가기

에디터의 호스트+클라이언트 2인 환경에서 양방향 피격, 체력 동기화, 벽에 의한 차단, 사망 및 리스폰 후 입력 복구를 확인했습니다. 상세 동작과 재검사 절차는 [체력·피해·리스폰](Docs/Combat.md)을 참고하세요. 별도 게임 프로세스 2개로 메뉴의 LAN 검색·참가·준비·전투 이동·방 종료 복귀도 확인했습니다. 메뉴 실행은 `Tools/Start-Menu.ps1`, 상세 내용은 [메뉴와 대기실](Docs/Menu.md)을 참고하세요. 승리 조건/경기 종료, 봇 전술 및 NavMesh 정비, 전체 패키징과 별도 PC LAN 통합 테스트는 후속 작업입니다.

팀원 PC에서 방장에게 접속하려면 [팀원용 EOS 실행·참가 안내](Docs/EOS-Team-Join.md)를 따라가세요.

Windows에서 EOS 인터넷 방을 테스트하려면 [Epic 제품 설정 및 실행 방법](Docs/EOS.md)을 참고하세요.

## 협업

- 기획과 역할별 작업 순서: [3인 작업계획](Docs/LAN_FPS_개인전_기획안_및_3인_작업계획.md)
- 에셋 경로와 관리 규칙: [에셋 구조](Docs/AssetStructure.md)
- `.uasset`·`.umap`은 Git LFS로 관리하며, 동일 블루프린트와 맵의 동시 편집은 팀 내에서 조율합니다.
- `Saved`, `Intermediate`, `DerivedDataCache`, `Binaries`, 로컬 백업은 공유하지 않습니다.
- `Tools/Start-LANTest.ps1` 사용 전 본인 PC의 Unreal Editor 설치 경로를 설정합니다.
