# TRIGGER

Unreal Engine 5.7과 C++로 개발한 Windows 온라인 개인전 FPS입니다. 사람과 봇을 합쳐 2~6명이 황무지에서 경쟁합니다. 3연속 처치로 무전 정찰을, 5연속 처치로 드론 조종을 사용할 수 있습니다.

## 프로젝트 실행

Git LFS를 설치하고 프로젝트를 내려받습니다.

```sh
git clone --branch main https://github.com/MenonLee/Trigger.git
cd Trigger
git lfs pull
```

1. UE 5.7과 Visual Studio의 C++ 게임 개발 도구를 설치합니다. 필요한 경우 Trigger.uproject에서 프로젝트 파일을 생성하고 TriggerEditor를 Development Editor / Win64로 빌드합니다.
2. [EOS 접속 안내](Docs/EOS-Team-Join.md)에 따라 로컬 인증 설정을 준비합니다. LAN 테스트는 `Tools/Start-Menu.ps1 -LAN`으로 실행합니다.
3. 에디터에서 전체 메뉴를 확인하려면 Standalone으로 실행합니다. 멀티플레이에서 방을 만들고 참가자를 기다리거나 봇을 추가한 뒤 시작합니다.

## 맵과 패키징

| 경로 | 용도 |
|---|---|
| Content/Game/Maps/Trigger_Menu.umap | 시작 화면, 방 목록, 대기실 |
| Content/Game/Maps/PostApo_Rifle_Test.umap | 황무지 실전 맵, 전투와 경기 결과 |

Windows 쿠킹 대상은 Config/DefaultGame.ini에 등록되어 있습니다. 황무지 맵의 내부 이름은 코드와 도구에서 공통으로 사용합니다.

## 개발 자료

- [에셋 구성](Docs/AssetStructure.md) · [메뉴와 대기실](Docs/Menu.md) · [전투 맵 접속 테스트](Docs/Meetup-Test.md)
- [EOS 설정](Docs/EOS.md) · [성능 측정 기록](Docs/MapOptimization.md) · [초기 기획](Docs/LAN_FPS_개인전_기획안_및_3인_작업계획.md)
- 외부 리소스 출처는 Content/Credits에 기록했습니다. .uasset과 .umap은 Git LFS로 관리합니다.
