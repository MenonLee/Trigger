[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('Host','Join')]
    [string]$Mode,
    [string]$Address,
    [ValidateRange(1,65535)]
    [int]$Port = 7777,
    [string]$EditorPath,
    [switch]$Headless
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$project = Join-Path $projectRoot 'Study02.uproject'
$mapPath = Join-Path $projectRoot 'Content\Game\Maps\Multiplayer_Meetup.umap'
if (!(Test-Path -LiteralPath $project) -or !(Test-Path -LiteralPath $mapPath)) {
    throw 'Extract the meetup files into your Trigger project first.'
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
    $destination = '/Game/Game/Maps/Multiplayer_Meetup?listen?Bots=0?MatchSeconds=3600'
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
$launchArgs += @($destination, '-game', '-nosplash', '-NoLiveCoding', ('-abslog="' + $logPath + '"'))
if ($Mode -eq 'Host') { $launchArgs += "-port=$Port" }
if ($Headless) {
    $launchArgs += @('-nullrhi','-nosound','-unattended','-ExecCmds="t.MaxFPS 25"','-LogCmds="LogGameMode Verbose"')
    $proc = Start-Process -FilePath $EditorPath -ArgumentList $launchArgs -WindowStyle Hidden -PassThru
} else {
    $launchArgs += @('-windowed','-ResX=1024','-ResY=576')
    $proc = Start-Process -FilePath $EditorPath -ArgumentList $launchArgs -PassThru
}
[pscustomobject]@{ Mode=$Mode; ProcessId=$proc.Id; Destination=$destination; Port=$Port; Log=$logPath }
