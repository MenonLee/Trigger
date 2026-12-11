# 전투 구역과 스폰

대상 맵: `/Game/Game/Maps/PostApo_Rifle_Test`

## 구역 규칙

- 중앙 마을의 육지에 8개 꼭짓점으로 전투 경계를 구성한다. XY 면적은 약 21,290㎡이며, 호수 수면 메시와 경계 사이에는 최소 17.7m의 여유가 있다.
- `Gameplay/CombatArea/CombatArea`의 `Boundary` 스플라인을 편집하면 경계를 조정할 수 있다. 선분은 Linear로 유지한다.
- 충돌벽 없음. 서버가 플레이어 위치의 XY 다각형 포함 여부와 높이(-1200~6000cm)를 검사한다.
- 전투 중 이탈하면 **전투 구역으로 복귀하세요**와 4→3→2→1 카운트다운을 본인 HUD에 표시한다.
- 4초 안에 복귀하면 취소. 다시 나가면 새 4초가 시작된다.
- 기한까지 밖이면 서버에서 환경 피해로 사망. 데스는 증가하고 다른 플레이어의 킬은 증가하지 않는다.
- 기존 래그돌·3초 리스폰 흐름을 사용한다. 대기 카운트다운/결과 화면에서는 이탈 사망을 적용하지 않는다.

## 스폰

- 임시 `LAN_Test_SpawnPlatform`과 기존 `LAN_Spawn_A/B` 제거.
- 지형 위에 `Arena_Spawn_01`~`12` 배치. 폴더 `Gameplay/Spawns`, 태그 `ArenaSpawn`.
- 경계 안, 평탄한 지면, 물 위가 아닌 위치를 선정하고 캐릭터 캡슐 여유 공간을 검사한다.
- 서버가 현재 비어 있는 스폰 중 적과의 거리 및 적에게 보이는지 여부를 점수화해 선택한다. 완전히 막힌 경우 리스폰은 1초 후 재시도한다.
- 최초 입장과 봇도 같은 스폰 선택을 사용한다.

## 재현 / 검증

`Tools/SetupCombatArea.py`는 이 배치를 재생성하고 맵을 저장한다. 기존 ArenaSpawn 및 경계 편집을 덮어쓰므로 수동 편집 후에는 재실행하지 않는다. 첫 실행 전 맵은 `Saved/PostApo_Rifle_Test.before-arena.umap`에 백업한다.

에디터에서 이 맵을 열고 Number of Players=2, Net Mode=Play As Listen Server로 새 PIE를 시작한 뒤 콘솔에서 실행:

```text
py D:/UnrealWorkspace/Study02/Tools/TestCombatArea.py
```

테스트 중 캐릭터를 이동시키므로 직접 조작하지 않고, 완료 후 Stop으로 테스트 위치를 버린다. 결과는 `Saved/arena_test.json`에 기록한다.

2026-11-23: Development Editor 빌드 성공. `Trigger.Match.CombatArea` 자동 테스트 통과(내부/외부/경계선/오목한 경계/잘못된 다각형). 2인 PIE에서 스폰 12곳의 실제 지면 착지, 서버·클라이언트 경고 마감 시각 동기화, 복귀 취소, 재이탈, 4초 전 생존/이후 사망, 데스 집계, 구역 내 리스폰까지 25개 검사 통과. 별도 PC, 패키징, 실전 인원에서의 스폰 밸런스는 미검증.
