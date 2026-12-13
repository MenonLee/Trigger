# 황무지 LAN 접속 테스트

프로젝트 루트에서 실행한다. 기본값은 `-Map Combat`이다. 방장이 `PostApo_Rifle_Test`에서 일반 경기 규칙으로 방을 연다. 봇은 0명으로 설정하며, 플레이어는 전투 맵의 분산 스폰 지점에서 시작한다.

같은 PC에서 세 창을 띄우려면 먼저 방장 명령을 실행한다. 전투 맵이 보이면 두 번째 명령을 두 번 실행해 참가자 두 명을 접속시킨다.

```powershell
.\Tools\Start-Meetup.ps1 -Mode Host -Map Combat -Port 17777 -LowGraphics
.\Tools\Start-Meetup.ps1 -Mode Join -Map Combat -Address 127.0.0.1 -Port 17777 -LowGraphics
```

각자 PC에서 접속할 때는 127.0.0.1 대신 방장 PC의 LAN IPv4 주소를 사용한다. `-LowGraphics`는 한 PC에서 여러 창을 띄울 때 렌더링 부하를 줄이는 옵션이다.
