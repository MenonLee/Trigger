param([int]$Width=1280, [int]$Height=720, [switch]$EOS, [switch]$LAN)
$project=Join-Path (Split-Path $PSScriptRoot -Parent) 'Trigger.uproject'
$editor='D:/UnrealEngine/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$launchArgs = @('"' + $project + '"','/Game/Game/Maps/Trigger_Menu','-game','-windowed',"-ResX=$Width","-ResY=$Height",'-log')
if ($EOS -and $LAN) { throw 'Choose either EOS or LAN.' }
if ($LAN) { $launchArgs += '-CustomConfig=LAN' }
Start-Process -FilePath $editor -ArgumentList $launchArgs -WindowStyle Hidden
