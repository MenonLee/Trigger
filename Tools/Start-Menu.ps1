param([int]$Width=1280, [int]$Height=720, [switch]$EOS)
$project=Join-Path (Split-Path $PSScriptRoot -Parent) 'Trigger.uproject'
$editor='D:/UnrealEngine/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$launchArgs = @($project,'/Game/Game/Maps/Trigger_Menu','-game','-windowed',"-ResX=$Width","-ResY=$Height",'-log')
if ($EOS) { $launchArgs += '-CustomConfig=EOS' }
Start-Process -FilePath $editor -ArgumentList $launchArgs -WindowStyle Hidden
