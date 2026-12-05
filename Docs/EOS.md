# EOS 인터넷 개인전 테스트

방장이 리슨 서버를 열고, 참가자는 Epic 계정으로 로그인해 EOS 로비를 검색한 뒤 EOS P2P 주소로 접속한다. 기존 LAN 실행과 같은 대기실·개인전 맵을 사용한다.

## 첫 설정

1. [Epic Developer Portal](https://dev.epicgames.com/portal/)에서 팀 조직을 선택하거나 생성하고, 게임 Product를 만든다. Product Settings에서 Product ID와 테스트용 Sandbox ID, Deployment ID를 확인한다.
2. Product Settings → Clients에서 사용자 인증을 요구하는 게임 클라이언트 정책을 만들고 Lobby와 P2P 기능을 허용한다. 플레이어용 Client에 정책을 연결하고 Client ID와 Client Secret을 확인한다.
3. Epic Account Services에서 애플리케이션을 설정하고 Basic Profile 권한 및 위 Client를 연결한다. 개발 단계에는 두 테스트 계정 모두 해당 조직·배포 환경에 접근할 수 있어야 한다.
4. 각 개발 PC에서 프로젝트의 `Config/UserEngine.ini`에 아래 섹션을 추가한다. 이 파일은 Git에서 제외된다. 같은 배포 환경을 사용하고 ClientEncryptionKey는 프로젝트용으로 만든 동일한 64자리 16진수 값을 사용한다.

```ini
[/Script/OnlineSubsystemEOS.EOSSettings]
+Artifacts=(ArtifactName="TriggerDev",ClientId="<Client ID>",ClientSecret="<게임 Client Secret>",ProductId="<Product ID>",SandboxId="<Sandbox ID>",DeploymentId="<Deployment ID>",ClientEncryptionKey="<64자리 hex>")
```

## 두 PC에서 접속

프로젝트 루트에서 두 PC 모두 같은 버전으로 실행한다.

```powershell
.\Tools\Start-Menu.ps1 -EOS
```

- 멀티플레이 → 인터넷 방 목록에 들어가 각자 다른 Epic 계정으로 로그인한다.
- 방장은 방을 만든다. 참가자는 다른 인터넷 회선에서 새로고침 후 같은 방을 골라 참가한다.
- 준비 → 시작 → 서로 이동·사격 → 점수 확인 → 종료 후 대기실 복귀까지 확인한다. 방장이 방을 나간 뒤 다시 검색해 방이 사라지는지도 확인한다.
- LAN으로 실행하려면 같은 스크립트에서 `-EOS`를 생략한다. 두 방 목록은 별개다.
- 이 실행 방법은 Windows UE 5.7 개발 환경용이다. 배포 빌드는 EOS 프로필과 Artifact 설정이 포함되도록 패키징한 뒤 별도로 검증한다.

[Unreal Online Subsystem EOS 공식 문서](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine?application_version=5.7)
