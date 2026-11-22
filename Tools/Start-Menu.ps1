param([int]$Width=1280, [int]$Height=720)
$project=Join-Path (Split-Path $PSScriptRoot -Parent) 'Study02.uproject'
$editor='D:/UnrealEngine/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
Start-Process -FilePath $editor -ArgumentList @($project,'/Game/Game/Maps/Trigger_Menu','-game','-windowed',"-ResX=$Width","-ResY=$Height",'-log') -WindowStyle Hidden
