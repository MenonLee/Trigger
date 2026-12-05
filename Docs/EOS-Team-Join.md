# 팀원용 · Windows에서 Trigger 인터넷 방에 참가하기

처음 접속할 때는 1단계부터 진행하세요. 한 번 접속한 뒤에는 방장과 같은 버전으로 업데이트하고 4단계부터 시작하면 됩니다.

## 1. 계정과 개발 도구 준비

- 방장에게 본인의 Epic 계정 이메일을 알려주고 **MenonUnreal 조직 초대**를 수락하세요. 게임 로그인에도 이 계정을 사용합니다.
- PC에 **Unreal Engine 5.7**, **Visual Studio의 C++를 사용한 게임 개발 워크로드와 Windows SDK**, **Git 및 Git LFS**를 설치하세요.

## 2. 방장과 같은 프로젝트 받기

이미 저장소가 있다면 프로젝트 폴더에서 PowerShell을 열고 실행하세요.

```powershell
git switch develop
git pull --ff-only origin develop
git lfs pull
```

처음 받는 PC라면 아래 명령을 사용하세요.

```powershell
git lfs install
git clone --branch develop https://github.com/MenonLee/Trigger.git
cd Trigger
git lfs pull
```

## 3. EOS 설정 복사와 첫 빌드

1. 방장에게 로그인 테스트에 사용한 **UserEngine.ini**를 비공개로 받으세요. `Trigger.uproject`가 보이는 폴더를 기준으로 **`Config\UserEngine.ini`**에 넣으세요. 이 파일에는 게임 클라이언트 인증값이 들어 있어 Git에서 제외됩니다.
2. **`Trigger.uproject`**를 열고 모듈 빌드 안내가 뜨면 **예**를 누르세요. 에디터에 프로젝트가 열리면 첫 빌드가 끝난 겁니다.
3. 수동 빌드가 필요하면 `Trigger.uproject` 우클릭 → **Generate Visual Studio project files** → 생성된 `Trigger.sln` 열기 → **Development Editor / Win64**를 선택하고 프로젝트를 빌드하세요.

## 4. EOS 모드로 게임 실행

`Trigger.uproject`가 있는 폴더의 PowerShell에서 실행하세요.

```powershell
.\Tools\Start-Menu.ps1 -EOS
```

스크립트는 기본적으로 `D:\UnrealEngine\UE_5.7`에서 엔진을 찾습니다. 팀원 PC에서 실행 파일을 찾을 수 없으면 아래처럼 **설치된 UnrealEditor.exe의 실제 경로**로 직접 실행하세요. 아래는 C 드라이브 설치 예시입니다.

```powershell
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$project = (Resolve-Path '.\Trigger.uproject').Path
& $editor $project '/Game/Game/Maps/Trigger_Menu' -game -CustomConfig=EOS -windowed
```

## 5. 방장의 방에 참가

1. **두 사람 모두** 게임 타이틀에서 **멀티플레이**를 누르세요. Epic 브라우저 창이 뜨면 각자 본인 계정으로 로그인하고 Trigger의 기본 프로필 접근을 허용하세요.
2. **방장**이 **인터넷 방 목록 → 방 만들기**로 방을 생성하고 대기실에서 기다립니다. 팀원에게 방 이름을 알려주세요.
3. **팀원**은 **인터넷 방 목록 → 새로고침 → 해당 방 선택 → 참가**를 누르세요.
4. 두 사람의 대기실에 양쪽 닉네임이 함께 표시되면 접속 성공입니다. **팀원은 준비**, **방장은 게임 시작**을 눌러 같은 전투 맵으로 이동하는지 확인하세요.

## 막힐 때 먼저 볼 곳

| 증상 | 확인할 것 |
|---|---|
| 목록 제목이 그냥 ‘방 목록’ | 게임을 닫고 4단계 명령으로 다시 실행하세요. EOS 모드의 제목은 ‘인터넷 방 목록’입니다. |
| EOS 초기화 실패 | `Config\UserEngine.ini`가 있는지, 파일명이 `UserEngine.ini.txt`로 저장되지 않았는지 확인하세요. |
| Epic 로그인 거절 | 브라우저에 로그인한 계정이 조직 초대를 수락한 계정인지 확인하세요. |
| 인터넷 방 목록이 비어 있음 | 방장이 대기실에 있는 동안 새로고침하세요. 계속 비어 있으면 두 PC의 `git rev-parse --short HEAD` 결과와 방장에게 받은 EOS 설정 파일이 같은지 확인하세요. |
