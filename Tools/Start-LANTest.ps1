# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
param([string]$ServerAddress)
$project=Join-Path (Split-Path $PSScriptRoot -Parent) 'Trigger.uproject'
$editor='D:/UnrealEngine/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
if (!(Test-Path -LiteralPath $editor)) { throw 'Set the installed UnrealEditor.exe path in this script.' }
$destination='/Game/Game/Maps/PostApo_Rifle_Test?game=/Script/Study02.TriggerCombatMode?listen'
if ($ServerAddress) { $destination=$ServerAddress }
Start-Process -FilePath $editor -ArgumentList @($project,$destination,'-game','-CustomConfig=LAN','-windowed','-ResX=1280','-ResY=720','-log') -WindowStyle Hidden
# [AI] 끝
