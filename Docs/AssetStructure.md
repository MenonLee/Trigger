# TRIGGER 에셋 구성

| Content 하위 경로 | 용도 |
|---|---|
| Game/Maps | 메뉴 Trigger_Menu와 황무지 PostApo_Rifle_Test |
| Game/Characters, Game/Input | 캐릭터 블루프린트와 앉기 애니메이션, 입력 |
| Game/Audio, Game/UI | 게임 효과음, 무전, 전투 HUD와 지도 |
| Game/Equipment, Game/Weapons | 드론 조종 패드와 전투 연출 |
| Assets/Environment/PostApo | 황무지와 메뉴에서 사용하는 마을 배경 |
| Assets/Characters/Quantum, Assets/Weapons/Rifle | 전신·1인칭 모델, 애니메이션과 입력 |
| Templates/Mannequins | 캐릭터에 연결된 스켈레톤, 리그와 이동 애니메이션 |
| AdvancedCompanionDroneSystem, MuzzleFlash | 드론 모델, 음향과 시각 효과 |
| Slate, Credits | 메뉴 이미지·글꼴과 외부 자료 출처 |

## 관리 기준

- 새 맵을 추가하면 Config/DefaultGame.ini의 Arenas와 MapsToCook을 함께 확인한다.
- C++에서 경로로 불러오는 애니메이션, Demo 폴더의 입력 에셋과 Slate 원본 이미지·폰트는 참조 뷰어만으로 사용 여부를 판단하기 어렵다. 삭제 전 코드 경로와 Windows 쿠킹 결과를 함께 확인한다.
- 정리 전 추적 에셋은 Git 커밋 72d3a1d에서 확인할 수 있다. 과거 기획 문서와 측정 기록의 맵 이름은 작성 당시 기준이다.
