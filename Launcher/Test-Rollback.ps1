# Rollback inside a real race (docs/8-player/130-rollback.md, MKW_ROLLBACK_TEST).
#   .\Launcher\Test-Rollback.ps1 -ExeDir <build> [-Steps 6] [-Every 60] [-Course 02] [-Ticks 3000]
# Runs the same 12-player race with scripted pads twice, side by side: once as it is, and once going back <Steps> steps
# every <Every> steps, with wrong inputs first, then the right ones, and carrying on from the rerun. Then compares every
# tick of the two races (places, inputs, positions, random numbers). -Fast saves and goes back as a real rollback would. -Timing runs the second one alone, for its times.
# -More late: the guesses are really played and put right later; play back recorded inputs in both runs (doc 130 section 6).
# -More same: no wrong guess first, so the rerun must need no new sound. -More oldsound: the sounds go back too (for comparison).
# -Sound: plain.pcm and rollback.pcm, what each would be heard as (compare-sound.py).
param([Parameter(Mandatory = $true)][string]$ExeDir, [int]$Steps = 6, [int]$Every = 60, [string]$Course = '02', [int]$Players = 12,
    [int]$Ticks = 3000, [int]$Mode = 0, [int]$Seed = 7, [int]$RunTimeout = 200, [switch]$Timing, [switch]$Back, [switch]$Fast,
    [string]$OutDir = (Join-Path $env:TEMP 'mkw-rollback'), [string]$Run = '', [string]$Set = '', [string]$More = '', [switch]$Sound)
$ErrorActionPreference = 'Stop'
if (-not $Run) {
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $runs = if ($Timing) { @('rollback') } else { @('plain', 'rollback') }
    $jobs = foreach ($r in $runs) {
        $a = @{ ExeDir = $ExeDir; Steps = $Steps; Every = $Every; Course = $Course; Players = $Players; Ticks = $Ticks; Mode = $Mode; Seed = $Seed; RunTimeout = $RunTimeout; Back = $Back; Fast = $Fast; OutDir = $OutDir; Run = $r; Set = $Set; More = $More; Sound = $Sound }
        Start-Job -ScriptBlock { param($file, $a) & $file @a } -ArgumentList $PSCommandPath, $a
        Start-Sleep -Seconds 3 # (two runs starting at the same moment can trip Test-Slot)
    }
    $jobs | Wait-Job | Receive-Job
    $jobs | Remove-Job
    if (Test-Path (Join-Path $OutDir 'rollback.log')) {
        $lines = @(Select-String -LiteralPath (Join-Path $OutDir 'rollback.log') -Pattern '\[rollback\]' | ForEach-Object Line)
        $lines | Where-Object { $_ -match 'DIFFERS' } | Select-Object -First 5
        $lines | Where-Object { $_ -match 'rounds the same|median|missed$|tracking on' } | Select-Object -Last 9
    }
    if ($Timing) { return }
    $x = [IO.File]::ReadAllLines((Join-Path $OutDir 'plain.trace')); $y = [IO.File]::ReadAllLines((Join-Path $OutDir 'rollback.trace'))
    $n = [Math]::Min($x.Count, $y.Count) - 1
    for ($i = 0; $i -lt $n; ++$i) {
        if ($x[$i] -cne $y[$i]) {
            $p = $x[$i] -split ' '; $q = $y[$i] -split ' '
            Write-Host "RESULT: the races part at line $i (tick $($p[1]) stage $($p[2]))" -ForegroundColor Red
            for ($k = 0; $k -lt [Math]::Max($p.Count, $q.Count); ++$k) { if ($p[$k] -cne $q[$k]) { "  field ${k}: plain $($p[$k])  rollback $($q[$k])" } }
            exit 1
        }
    }
    Write-Host "RESULT: all $n ticks the same" -ForegroundColor Green
    return
}
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
New-Item -ItemType Directory -Force $OutDir | Out-Null
$trace = Join-Path $OutDir "$Run.trace"
Remove-Item -LiteralPath $trace, (Join-Path $OutDir "$Run.log") -ErrorAction SilentlyContinue
$vars = @{
    MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
    MKW_FRONT_END_PLAYERS = "$Players"; MKW_FRONT_END_TVS = '1'; MKW_FRONT_END_COURSE = "$([Convert]::ToInt32($Course, 16))"
    MKW_TEST_FRONT_END_MODE = "$Mode"; MKW_TEST_PADS = '9999999:1:A'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SKIP_INTRO = '1'
    MKW_RACE_DETERMINISTIC = '1'; MKW_RACE_SEEDS = '74A1B095,1234567'; MKW_TEST_DRIVE = "$Seed,$Players"; MKW_RACE_STATE_TRACE = $trace
}
if ($Run -eq 'rollback') { $vars['MKW_ROLLBACK_TEST'] = "$Steps,$Every$(if (-not $Back) { ',stay' })$(if ($Fast) { ',fast' })$(if ($More) { ",$More" })" }
foreach ($pair in @($Set -split ';' | Where-Object { $_ })) { $at = $pair.IndexOf('='); $vars[$pair.Substring(0, $at)] = $pair.Substring($at + 1) }
if ($Sound) { $vars['MKW_RECORD_SOUND'] = Join-Path $OutDir "$Run.pcm" }
$slot = Enter-TestSlot -Kind PassFail
$proc = $null; $dir = $null; $why = 'timed out'
try {
    $dir = New-TestCopy -ExeDir $ExeDir -Name "rollback-$Run" -ShaderCacheFrom (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay')
    $began = Get-Date
    $proc = Start-TestGame -Dir $dir -Arguments @('--headless', "--race=0x$Course") -Env $vars
    while (((Get-Date) - $began).TotalSeconds -lt $RunTimeout) {
        if ($proc.HasExited) { $why = "the game ended by itself (exit code $($proc.ExitCode))"; break }
        Start-Sleep -Seconds 1
        if (Test-Path -LiteralPath $trace) {
            $tail = @(Get-Content -LiteralPath $trace -Tail 2)
            if ($tail.Count -gt 0 -and $tail[0] -match '^(\d+) (\d+) (\d) ' -and ([int]$Matches[2] -ge $Ticks -or [int]$Matches[3] -ge 4)) {
                $why = ''
                if ([int]$Matches[3] -ge 4) { # the race is over: its statistics are written a moment later
                    for ($i = 0; $i -lt 25 -and -not (Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue); ++$i) { Start-Sleep -Seconds 1 }
                }
                break
            }
        }
    }
} finally {
    Stop-TestGame $proc | Out-Null
    if ($dir) {
        $log = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1
        Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue | Select-Object -First 1 | ForEach-Object { Copy-Item $_.FullName (Join-Path $OutDir "$Run.stats.jsonl") -Force }
        if ($log) { Copy-Item -LiteralPath $log.FullName -Destination (Join-Path $OutDir "$Run.log") -Force }
    }
    Exit-TestSlot $slot | Out-Null
    if ($dir) { Remove-TestCopyFiles $dir | Out-Null }
}
"${Run}: $(if ($why) { $why } else { 'ran to its last tick' }) ($([int]((Get-Date) - $began).TotalSeconds) s)"
