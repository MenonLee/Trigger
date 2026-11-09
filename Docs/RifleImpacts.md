# Rifle impacts (2026-11-09)

`PostApo_Rifle_Test`의 `BP_DemoCharacter` 발사 흐름에 `SpawnRifleImpact`를 연결했다. 유효한 발사마다 카메라 방향으로 200m Visibility 복합 충돌 검사를 하고, 맞은 머티리얼의 Physical Material을 읽는다. 호출 위치는 무기 발사 몽타주 다음, 카메라 흔들림/반동 이전이다.

## 에셋

`/Game/Game/Weapons/Impacts`:
- PM_Metal / PM_Wood: SurfaceType1 / SurfaceType2
- T_Impact_Metal / T_Impact_Wood: 다운로드한 RGBA 아틀라스 원본
- M_Impact_Metal / M_Impact_Wood: Deferred Decal, 알파 투명도, 수명 페이드

메탈은 8×8(64개), 나무는 4×4(16개) 아틀라스에서 무작위 셀을 선택한다. 회전도 무작위다. 데칼 투영 크기는 메탈 7.8cm, 나무 11.7cm, 깊이 4cm이다. 10초 유지 후 2초 동안 사라지고 데칼 컴포넌트만 제거한다.

다운로드 출처: [Bullet holes sprites, CC0 — 작성자 게시글](https://realtimevfx.com/t/share-bullet-holes-sprites/21203/3). 유리 이미지는 가져오지 않았다.

## 공유 재질 분류

환경 재질의 공용 부모 MM_Master 대신 아래 Material Instance에 Physical Material을 지정했다. 해당 재질을 쓰는 기존 배치와 이후 배치에 공통 적용된다.

메탈: MI_MetalPlates_01/02/03, MI_Pipes, MI_Metal_Trim, MI_Metal_Rust_01, MI_Barrel, MI_ElectricCabinet, MI_AirCon, MI_Rubbish_Bin, MI_Satellite, MI_WaterTank_01/02, MI_WaterTankPipes, MI_Metal_Wire_Fence, MI_Barbed_Wire.

나무: MI_Planks, MI_Wood, MI_Palette, MI_Wood_Splinters_01.

테스트 맵에서 이 재질을 사용하는 StaticMeshComponent 수는 메탈 4,776개, 나무 4,022개다. 한 액터에 여러 컴포넌트가 있으므로 액터 수와 다르다. 이 집계는 재질 사용 범위이며 모든 표면의 충돌/데칼 수신을 개별 검수했다는 뜻은 아니다.

MI_PaletteBoxes처럼 하나의 재질에 판지와 목재가 함께 든 아틀라스, 차량/트레일러/전봇대의 혼합 재질, 돌/지형 등은 분류하지 않았다. 미분류 표면에는 탄흔을 만들지 않는다. 한 머티리얼 슬롯 내부에 여러 재질이 섞여 있으면 나중에 슬롯 분리나 표면 마스크가 필요하다. 철망의 빈 부분은 원본 메시의 충돌 구성에 따라 다를 수 있다.

## 확인

- Study02Editor Win64 Development 전체 C++ 빌드 성공, BP 컴파일/저장 성공.
- PIE에서 실제 환경 공유 재질을 임시 테스트 표면에 적용해 메탈/나무 분기와 미분류 제외 확인.
- 입력 경로를 통한 30발 연발: 탄약 30 감소, 데칼 30개 생성. 빈 탄창 추가 입력: 생성 없음.
- 수명 종료 후 데칼 제거, 맞은 액터 유지 확인.

재검사: 새 PIE 세션에서 콘솔에 `py D:/UnrealWorkspace/Study02/Tools/TestRifleImpacts.py` 실행. 실행 중 입력하지 말고 약 23초 대기. 테스트는 PIE 안에서만 임시 표면을 구성하고 플레이어를 이동하므로 종료하려면 Stop을 누른다. 결과는 Saved/LANPrototype/impact_test.json에 기록된다.

## 현재 범위

로컬 시각 효과다. 데미지/서버 명중 판정/LAN 탄흔 동기화는 아직 연결하지 않았다. 패키징과 전체 맵 모든 충돌 표면 검사는 수행하지 않았다. 새 C++ 클래스가 있으므로 팀원은 프로젝트 에디터 타깃을 빌드해야 한다.
