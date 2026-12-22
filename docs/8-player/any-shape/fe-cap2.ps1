param([string]$Name, [string]$Out, [int]$W = 2560, [int]$H = 1417, [string]$Scale = '4', [string]$Frames = '', [int]$Seconds = 150,
      [string]$ExeDir = (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\TitleScreen'), [string[]]$Extra = @(), [string]$Msaa = '4', [string]$Wide = 'true')
$ErrorActionPreference = 'Stop'
$repo = 'D:\mariokart_8_player\Wiicompiled\.claude\worktrees\title-screen-c02eaf'
. (Join-Path $repo 'Launcher\Test-Slot.ps1')
New-Item -ItemType Directory -Force $Out | Out-Null
$envs = @{ MKW_ALLOW_TEST_SWITCHES = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '240'
           MKW_TEST_FRONT_END_HOLD = '600'; MKW_TEST_RESOLUTION = $Scale; MKW_CAPTURE_DIR = $Out
           MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1'; MKW_TEST_END_RACE = '8' }
if ($Frames) { $envs['MKW_CAPTURE_FRAMES'] = $Frames }
foreach ($e in $Extra) { $k, $v = $e -split '=', 2; $envs[$k] = $v }
$slot = Enter-TestSlot -Kind PassFail
$proc = $null; $runDir = $null
try {
    $dir = New-TestCopy -ExeDir $ExeDir -Name $Name -ShaderCacheFrom (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay')
    Add-Content -LiteralPath (Join-Path $dir 'UserData\Config.toml') -Value "`n[video]`nwindow_width = $W`nwindow_height = $H`nmsaa = $Msaa`nwidescreen = $Wide`ndisplay_mode = `"windowed`"`n" -Encoding UTF8
    $logRoots = @(Join-Path $dir 'UserData\Logs')
    $t0 = Get-Date
    $proc = Start-TestGame -Dir $dir -Arguments @('--headless', '--race-players=4', '--race=0x08') -Env $envs
    while (((Get-Date) - $t0).TotalSeconds -lt $Seconds -and -not $proc.HasExited) {
        Start-Sleep -Seconds 2
        if (-not $runDir) { $runDir = Find-TestRunFolder $logRoots $proc.Id $t0 }
        if ($runDir -and (Select-String -LiteralPath (Join-Path $runDir 'console.log') -Pattern 'front end: start: ' -Quiet)) { Start-Sleep 2; break }
    }
    Stop-TestGame $proc
    Start-Sleep -Seconds 2
} finally { Stop-TestGame $proc; Exit-TestSlot $slot }
if (-not $runDir) { $runDir = Find-TestRunFolder $logRoots $proc.Id $t0 }
if ($runDir) { Copy-Item (Join-Path $runDir 'console.log') (Join-Path $Out "$Name.log") -Force }
Remove-TestCopyFiles $dir
"done $Name"

