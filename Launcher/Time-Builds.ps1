# Time-Builds.ps1: one build against another on this PC, the way doc 97 times (Bench-Race.ps1, alternating runs inside
# one job, a second copy of the base build for the noise, every executable identified by its SHA1), at 8 and 12 screens.
# Made for Mark's job runner (Remote-Build.ps1 / Remote-Check.ps1 -Script Time-Builds.ps1): -ExeDir is the new build,
# the base folder comes from -BaseDir or the job's TIME_BASE_DIR. Run it alone: one timing run at a time.
#
#   .\Launcher\Remote-Build.ps1 -Name w-mytask -Script Time-Builds.ps1 -Env @{ TIME_BASE_DIR = 'C:\mkw\test\main' } -TimeoutMinutes 120
# More builds in the same alternating runs: TIME_EXTRA_DIRS = 'name=C:\mkw\test\a;name2=C:\mkw\test\b' (or -ExtraDirs),
# each timed as its own configuration between new and base2.
# TIME_GAME_ARGS (or -GameArgs) replaces the game's arguments, e.g. '--race-players=4 --race-cpu' for a shown window:
# since aurora ded04df a --headless window skips acquire, blit and present, so builds on both sides of it only
# compare fairly with the window shown.
param(
    [Parameter(Mandatory = $true)][string]$ExeDir,
    [string]$BaseDir = $env:TIME_BASE_DIR,
    [string]$ExtraDirs = $env:TIME_EXTRA_DIRS,
    [string]$GameArgs = $env:TIME_GAME_ARGS,
    # which screen counts to time: '8,12' (default), '12' or '8' (TIME_SCREENS)
    [string]$Screens = $(if ($env:TIME_SCREENS) { $env:TIME_SCREENS } else { '8,12' }),
    [int]$Runs = $(if ($env:TIME_RUNS) { [int]$env:TIME_RUNS } else { 3 }),   # alternating runs per build (TIME_RUNS)
    [int]$Seconds = 80,
    [string]$OutRoot = ''
)
$ErrorActionPreference = 'Stop'
if (-not $BaseDir -or -not (Test-Path (Join-Path $BaseDir 'WiiCompiled.exe'))) { throw "No base build (TIME_BASE_DIR or -BaseDir): '$BaseDir'" }
$name = Split-Path $ExeDir -Leaf
if (-not $OutRoot) { $OutRoot = Join-Path (Split-Path $ExeDir -Parent) "$name-timing" }
New-Item -ItemType Directory -Force $OutRoot | Out-Null
# The second copy of the base build: the same bytes in another folder, timed as its own configuration.
$base2 = "$BaseDir-copy2"
robocopy $BaseDir $base2 /MIR /XD UserData /NFL /NDL /NJH /NJS /NP | Out-Null
$exes = [ordered]@{ base = (Join-Path $BaseDir 'WiiCompiled.exe'); new = (Join-Path $ExeDir 'WiiCompiled.exe') }
foreach ($pair in @("$ExtraDirs" -split ';' | Where-Object { $_ })) {
    $k, $v = $pair -split '=', 2
    if (-not (Test-Path (Join-Path $v 'WiiCompiled.exe'))) { throw "No build for '$k': $v" }
    $exes[$k] = Join-Path $v 'WiiCompiled.exe'
}
$exes['base2'] = Join-Path $base2 'WiiCompiled.exe'
foreach ($k in $exes.Keys) { '{0,-6} {1} {2}' -f $k, (Get-FileHash $exes[$k] -Algorithm SHA1).Hash.Substring(0, 12), $exes[$k] }
$configs = [ordered]@{}
foreach ($k in $exes.Keys) { $configs[$k] = if ($k -eq 'base') { @{} } else { @{ EXE = $exes[$k] } } }
$eight = @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1'; MKW_FRAMERATE = '60'; MKW_BOOT_SECTION = '27' }
# Outside --headless the game ignores test switches (the screen counts, the boot section) unless allowed.
if ($GameArgs -and $GameArgs -notmatch '--headless') { $eight.MKW_ALLOW_TEST_SWITCHES = '1' }
$twelve = $eight.Clone(); $twelve.MKW_TWELVE_VIEW = '1'
$wanted = @($Screens -split '[,; ]+' | Where-Object { $_ })
foreach ($job in @(@{ Name = '8'; Env = $eight }, @{ Name = '12'; Env = $twelve } | Where-Object { $wanted -contains $_.Name })) {
    $dir = Join-Path $OutRoot $job.Name
    $bench = @{ Exe = $exes.base; Configs = $configs; BaseEnv = $job.Env; Runs = $Runs; Seconds = $Seconds; OutDir = $dir }
    if ($GameArgs) { $bench.GameArgs = @($GameArgs -split '\s+' | Where-Object { $_ }) }
    & (Join-Path $PSScriptRoot 'Bench-Race.ps1') @bench
    "== $($job.Name) screens: runs.csv"
    if (Test-Path (Join-Path $dir 'runs.csv')) { Get-Content (Join-Path $dir 'runs.csv') }
    "== $($job.Name) screens: summary.csv"
    if (Test-Path (Join-Path $dir 'summary.csv')) { Get-Content (Join-Path $dir 'summary.csv') }
}
