# Overnight-Task.ps1: what the scheduled task "MKW Overnight Checks" runs (4 AM, doc 118): Overnight-Check.ps1 -Build,
# unless someone is playing. Every night leaves a latest.md, also when it was skipped or stopped early.
#   .\Launcher\Overnight-Task.ps1 -WhatWouldRun      # says whether it would start; runs and writes nothing
param([switch]$WhatWouldRun)
$ErrorActionPreference = 'Stop'
$out = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\OvernightCheck'
$tests = (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\TestRuns') + '\'
# a game that isn't a test copy is someone playing (a path that can't be read counts as one too)
$playing = @(Get-Process -Name 'WiiCompiled' -ErrorAction SilentlyContinue | Where-Object { -not $_.Path -or -not $_.Path.StartsWith($tests, [StringComparison]::OrdinalIgnoreCase) })
if ($WhatWouldRun) { if ($playing.Count) { 'SKIP: the game is open' } else { 'RUN' }; exit 0 }
New-Item -ItemType Directory -Force $out | Out-Null
$start = Get-Date
$log = Join-Path $out ("task-{0:yyyyMMdd-HHmm}.log" -f $start)
function Write-Note([string]$Text) {
    $t = "# Overnight checks, $($start.ToString('MMM d, yyyy HH:mm')): DID NOT FINISH`n`n$Text`n"
    [IO.File]::WriteAllText((Join-Path $out 'latest.md'), $t, (New-Object Text.UTF8Encoding $false))
}
if ($playing.Count) { Write-Note 'Skipped: the game was open, so nothing was built or tested.'; exit 0 }
Write-Note "Started and not finished yet. Log: $log"
$ErrorActionPreference = 'Continue'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Overnight-Check.ps1') -Build *> $log
$code = $LASTEXITCODE
$latest = [IO.File]::ReadAllText((Join-Path $out 'latest.md'))
if ($latest -match 'Started and not finished yet') { Write-Note "Stopped before the report (exit $code). Log: $log" }
exit $code
