[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('Host','Join')]
    [string]$Mode,
    [string]$Address,
    [ValidateRange(1,65535)]
    [int]$Port = 7777,
    [string]$EditorPath,
    [switch]$Headless,
    [ValidateSet('Meetup','Combat')]
    [string]$Map = 'Meetup',
    [switch]$LowGraphics
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$project = Join-Path $projectRoot 'Trigger.uproject'
if (!(Test-Path -LiteralPath $project -PathType Leaf)) {
    throw 'Place this script in the Tools folder of the Trigger project.'
}
$mapName = if ($Map -eq 'Combat') { 'PostApo_Rifle_Test' } else { 'Multiplayer_Meetup' }
$mapPath = Join-Path $projectRoot "Content\Game\Maps\$mapName.umap"
if (!(Test-Path -LiteralPath $mapPath -PathType Leaf)) {
    throw "Map $mapName is missing. Sync the project and its Git LFS assets."
}
if (!$EditorPath) {
    $installs = @('D:\UE_5.7', 'D:\UnrealEngine\UE_5.7', (Join-Path $env:ProgramFiles 'Epic Games\UE_5.7'))
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $manifest) {
        $installed = (Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json).InstallationList
        $installs += @($installed | Where-Object AppName -eq 'UE_5.7' | ForEach-Object InstallLocation)
    }
    $EditorPath = $installs | ForEach-Object { Join-Path $_ 'Engine\Binaries\Win64\UnrealEditor.exe' } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
}
if (!$EditorPath -or !(Test-Path -LiteralPath $EditorPath -PathType Leaf)) {
    throw 'Unreal Editor 5.7 not found. Specify -EditorPath with the full path to UnrealEditor.exe.'
}
if ($Mode -eq 'Host') {
    if ($Address) { throw 'Use -Address with Join only.' }
    $destination = if ($Map -eq 'Combat') {
        "/Game/Game/Maps/${mapName}?game=/Script/Study02.TriggerCombatMode?listen?Bots=0"
    } else {
        "/Game/Game/Maps/${mapName}?listen?Bots=0?MatchSeconds=3600"
    }
} else {
    $ip = $null
    if (!$Address -or ![System.Net.IPAddress]::TryParse($Address, [ref]$ip) -or
        $ip.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork -or $ip.ToString() -ne $Address) {
        throw 'Join needs a host IPv4 address, e.g. -Address 192.168.0.10. Specify the port separately with -Port.'
    }
    $destination = "${Address}:$Port"
}
$logDir = Join-Path $projectRoot 'Saved\Logs\Meetup'
[void][System.IO.Directory]::CreateDirectory($logDir)
$logPath = Join-Path $logDir ("{0}-{1}.log" -f $Mode, [Guid]::NewGuid().ToString('N').Substring(0,10))
$launchArgs = @('"' + $project + '"')
$launchArgs += @($destination, '-game','-CustomConfig=LAN', '-nosplash', '-NoLiveCoding', ('-abslog="' + $logPath + '"'))
if ($Mode -eq 'Host') { $launchArgs += "-port=$Port" }
if ($Headless) {
    $launchArgs += @('-nullrhi','-nosound','-unattended','-ExecCmds="t.MaxFPS 25"','-LogCmds="LogGameMode Verbose"')
    $proc = Start-Process -FilePath $EditorPath -ArgumentList $launchArgs -WindowStyle Hidden -PassThru
} else {
    if ($LowGraphics) {
        $graphics = 'sg.ViewDistanceQuality 1,sg.ShadowQuality 0,sg.GlobalIlluminationQuality 0,sg.ReflectionQuality 0,sg.PostProcessQuality 0,sg.TextureQuality 0,sg.EffectsQuality 0,r.ScreenPercentage 75,t.MaxFPS 30'
        $launchArgs += @('-windowed','-ResX=800','-ResY=450',('-ExecCmds="' + $graphics + '"'))
    } else {
        $launchArgs += @('-windowed','-ResX=1024','-ResY=576')
    }
    $proc = Start-Process -FilePath $EditorPath -ArgumentList $launchArgs -PassThru
}
[pscustomobject]@{ Mode=$Mode; ProcessId=$proc.Id; Destination=$destination; Port=$Port; Log=$logPath }
