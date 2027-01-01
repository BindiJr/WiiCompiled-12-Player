# Two games on this PC play one race over a (simulated) connection (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK).
#   .\Launcher\Test-Link.ps1 -ExeDir <build> [-Delay 3] [-Guess 7] [-Lag 40] [-Jitter 10] [-Loss 3] [-Course 08] [-Ticks 9999]
# Each game drives six of the 12 racers with its own scripted pads and gets the other six over the connection. -Lag is one
# way, in ms; -Guess 0 is input delay alone. Then every settled step of both games is compared: inputs, places, positions
# and a checksum of the race. -Fast 3 runs quicker than real time (divide the lag by as much); a whole race takes the scripted
# drivers about 13,000 steps, two and a half minutes that way.
param([Parameter(Mandatory = $true)][string]$ExeDir, [int]$Delay = 3, [int]$Guess = 7, [int]$Lag = 0, [int]$Jitter = 0, [int]$Loss = 0,
    [string]$Course = '08', [int]$Players = 12, [int]$Ticks = 999999, [int]$Mode = 0, [int]$Fast = 0, [int]$RunTimeout = 240, [int]$Port = 47110,
    [string]$OutDir = (Join-Path $env:TEMP 'mkw-link'), [int]$Side = -1, [string]$Set = '')
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $OutDir | Out-Null
if ($Side -lt 0) {
    $jobs = foreach ($s in 0, 1) {
        $a = @{} + $PSBoundParameters
        $a.Side = $s; $a.OutDir = $OutDir
        Start-Job -ScriptBlock { param($file, $a) & $file @a } -ArgumentList $PSCommandPath, $a
        Start-Sleep -Seconds 3 # (two runs starting at the same moment can trip Test-Slot)
    }
    $said = @($jobs | Wait-Job | Receive-Job)
    $said
    $jobs | Remove-Job
    foreach ($s in 0, 1) {
        Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern '\[race-link\]|whole rollback between|NOT KEPT|GIVEN TWICE|TOOK MEMORY' -ErrorAction SilentlyContinue |
            ForEach-Object Line | Where-Object { $_ -match 'DIFFERENT RACES|the start is|CANNOT|NOT KEPT|GIVEN|TOOK|waiting for' } | Select-Object -First 6 | ForEach-Object { "side ${s}: $_" }
        Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'settled;|whole rollback between' -ErrorAction SilentlyContinue | ForEach-Object Line | Select-Object -Last 2 | ForEach-Object { "side ${s}: $_" }
    }
    $x = @([IO.File]::ReadAllLines((Join-Path $OutDir 'side0.trace'))); $y = @([IO.File]::ReadAllLines((Join-Path $OutDir 'side1.trace')))
    $n = [Math]::Min($x.Count, $y.Count)
    $whole = $n -gt 0 -and $x[-1] -like 'over*' -and $y[-1] -like 'over*'
    if (-not $whole) { --$n } # (the last line may be cut short)
    for ($i = 0; $i -lt $n; ++$i) {
        if ($x[$i] -cne $y[$i]) {
            Write-Host "RESULT: the two games part at step $i" -ForegroundColor Red
            $p = $x[$i] -split ' '; $q = $y[$i] -split ' '
            for ($k = 0; $k -lt $p.Count; ++$k) { if ($p[$k] -cne $q[$k]) { "  field ${k}: $($p[$k])  other $($q[$k])" } }
            exit 1
        }
    }
    if ($said -match 'ended by itself|timed out') { Write-Host "RESULT: a game crashed or got stuck (the $n settled steps before it are the same)" -ForegroundColor Red; exit 1 }
    if ($n -lt 60) { Write-Host "RESULT: only $n steps" -ForegroundColor Red; exit 1 }
    Write-Host "RESULT: all $n settled steps the same in both games$(if ($whole) { ', to the end of the race' })" -ForegroundColor Green
    return
}
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
$trace = Join-Path $OutDir "side$Side.trace"
Remove-Item -LiteralPath $trace, (Join-Path $OutDir "side$Side.log"), (Join-Path $OutDir "side$Side.stats.jsonl") -ErrorAction SilentlyContinue
$vars = @{
    MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
    MKW_FRONT_END_PLAYERS = "$Players"; MKW_FRONT_END_TVS = '1'; MKW_FRONT_END_COURSE = "$([Convert]::ToInt32($Course, 16))"
    MKW_TEST_FRONT_END_MODE = "$Mode"; MKW_TEST_PADS = '9999999:1:A'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SKIP_INTRO = '1'
    MKW_RACE_DETERMINISTIC = '1'; MKW_RACE_SEEDS = '74A1B095,1234567'; MKW_CUP_TWIST = 'bounty'
    MKW_TEST_DRIVE = "$(7 + 14 * $Side),$Players" # other drivers on each side: what the other game's racers do can only come over the line
    MKW_ROLLBACK_LINK = "side=$Side,port=$($Port + $Side),peer=$($Port + 1 - $Side),delay=$Delay,guess=$Guess,lag=$Lag,jitter=$Jitter,loss=$Loss,trace=$trace"
}
if ($Fast -gt 1) { $vars['MKW_TEST_FAST'] = "$Fast" }
foreach ($pair in @($Set -split ';' | Where-Object { $_ })) { $at = $pair.IndexOf('='); $vars[$pair.Substring(0, $at)] = $pair.Substring($at + 1) }
$slot = Enter-TestSlot -Kind PassFail
$proc = $null; $dir = $null; $why = 'timed out'
try {
    $dir = New-TestCopy -ExeDir $ExeDir -Name "link-$Side" -ShaderCacheFrom (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay')
    $began = Get-Date
    $proc = Start-TestGame -Dir $dir -Arguments @('--headless', "--race=0x$Course") -Env $vars
    while (((Get-Date) - $began).TotalSeconds -lt $RunTimeout) {
        if ($proc.HasExited) { $why = "the game ended by itself (exit code $($proc.ExitCode))"; break }
        Start-Sleep -Seconds 1
        $tail = @(Get-Content -LiteralPath $trace -Tail 2 -ErrorAction SilentlyContinue)
        if ($tail.Count -lt 2) { continue }
        if ($tail[1] -like 'over*') { # its statistics are written a moment later, and the other game may still need our last inputs
            $why = ''
            for ($i = 0; $i -lt 25 -and -not (Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue); ++$i) { Start-Sleep -Seconds 1 }
            Start-Sleep -Seconds 4
            break
        }
        if ($tail[0] -match '^(\d+) ' -and [int]$Matches[1] -ge $Ticks) { $why = ''; Start-Sleep -Seconds 2; break }
    }
} finally {
    Stop-TestGame $proc | Out-Null
    if ($dir) {
        $log = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1
        Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue | Select-Object -First 1 | ForEach-Object { Copy-Item $_.FullName (Join-Path $OutDir "side$Side.stats.jsonl") -Force }
        if ($log) { Copy-Item -LiteralPath $log.FullName -Destination (Join-Path $OutDir "side$Side.log") -Force }
    }
    Exit-TestSlot $slot | Out-Null
    if ($dir) { Remove-TestCopyFiles $dir | Out-Null }
}
"side ${Side}: $(if ($why) { $why } else { 'ran to its last step' }) ($([int]((Get-Date) - $began).TotalSeconds) s)"
