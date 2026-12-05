# TRIGGER 멀티플레이 테스트

UE 5.7의 같은 Trigger 프로젝트 빌드를 사용한다. ZIP으로 전달받았다면 `Trigger.uproject`가 있는 폴더에 압축을 푼다. 각 PC에서 프로젝트를 한 번 열어 TriggerEditor 모듈이 빌드되어 있어야 한다.

## 만남 테스트 맵을 에디터에서 실행

콘텐츠 브라우저에서 `/Game/Game/Maps/Multiplayer_Meetup`을 연다. Play 옵션에서 플레이어 수를 3, Net Mode를 **Play As Listen Server**, 플레이 방식을 **New Editor Window (PIE)**로 설정하고 실행한다. 흰 바닥 중앙에 플레이어가 약 5m 간격으로 모인다. 한 창에서 이동하거나 점프하면 다른 창에서 상대 캐릭터의 움직임을 확인할 수 있다.

## 팀원 PC로 접속

같은 버전의 맵과 모듈을 각 PC에 준비한다. 다음 명령은 프로젝트 폴더의 PowerShell에서 실행한다.

**방장**은 다음 명령으로 게임 창을 연다.

```powershell
.\Tools\Start-Meetup.ps1 -Mode Host
```

맵이 로드된 후 방장의 접속 가능한 IPv4 주소와 포트(기본 UDP 7777)를 팀원에게 알려준다.

**참가자**는 아래 예시 주소를 방장 주소로 바꾸어 실행한다.

```powershell
.\Tools\Start-Meetup.ps1 -Mode Join -Address 192.168.0.10
```

같은 PC에서 별도 창을 띄울 때는 `127.0.0.1`을 쓴다. 같은 공유기에서는 방장의 내부 주소, 각자 집에서는 서로 통신 가능한 VPN 주소 또는 외부에서 도달 가능한 서버 주소를 사용한다. 공유기 뒤의 공인 주소로 직접 접속하려면 해당 UDP 포트가 호스트 PC까지 전달되어야 한다. 이 테스트는 IP 직접 접속 방식이다.

포트가 사용 중이면 방장과 참가자 모두 같은 `-Port 17777` 옵션을 붙인다. 엔진을 자동으로 찾지 못하면 `-EditorPath 'E:\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'`처럼 설치 경로를 지정한다.

## 확인할 것

1. 세 창에서 방장 한 명과 참가자 두 명이 같은 바닥과 번호 표식을 본다.
2. 한 명씩 중앙으로 걸어오거나 점프하고, 나머지 두 명이 서로의 위치 변화를 확인한다.
3. 한 참가자가 게임 창을 닫고 같은 주소로 다시 접속해 주변에 나타나는지 확인한다.

방장 창을 닫으면 세션이 종료된다. 실행별 로그는 `Saved/Logs/Meetup`에 남는다. 일반 전투 맵 대신 이 테스트 맵을 열 때만 모임용 시작 지점이 적용된다.

## 실제 전투 맵에서 3인 테스트

`-Map Combat`을 붙이면 방장이 `PostApo_Rifle_Test`에서 일반 경기 규칙으로 방을 연다. 봇은 0명으로 설정하며, 플레이어는 전투 맵의 분산 스폰 지점에서 시작한다.

같은 PC에서 세 창을 띄우려면 먼저 방장 명령을 실행한다. 전투 맵이 보이면 두 번째 명령을 두 번 실행해 참가자 두 명을 접속시킨다.

```powershell
.\Tools\Start-Meetup.ps1 -Mode Host -Map Combat -Port 17777 -LowGraphics
.\Tools\Start-Meetup.ps1 -Mode Join -Map Combat -Address 127.0.0.1 -Port 17777 -LowGraphics
```

각자 PC에서 접속할 때는 위 접속 안내대로 방장 주소를 사용한다. `-LowGraphics`는 한 PC에서 여러 창을 띄울 때 렌더링 부하를 줄이는 옵션이다.
