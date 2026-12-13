# Profile-Race.ps1: where the time goes in a headless boot race, with the sampling profiler (doc 17, MKW_PERF_SAMPLE):
# the game thread, the GX worker and the Aurora FIFO thread, one run per build, alternating with an optional base build.
# Prints each run's sampler report (inclusive and self lists). Made for Mark's job runner, like Time-Builds.ps1:
#
#   .\Launcher\Remote-Build.ps1 -Name w-mytask -Script Profile-Race.ps1 -Env @{ PROFILE_BASE_DIR = 'C:\mkw\test\main'; PROFILE_SCREENS = '12' } -TimeoutMinutes 60
#
# Sampling costs about 0.3 ms of game-thread time a frame, so these runs are for proportions, not for timing.
param(
    [Parameter(Mandatory = $true)][string]$ExeDir,
    [string]$BaseDir = $env:PROFILE_BASE_DIR,
    [string]$Screens = $(if ($env:PROFILE_SCREENS) { $env:PROFILE_SCREENS } else { '12' }),
    [int]$Seconds = 80,
    [int]$Top = 200,
    [string]$OutRoot = ''
)
$ErrorActionPreference = 'Stop'
$name = Split-Path $ExeDir -Leaf
if (-not $OutRoot) { $OutRoot = Join-Path (Split-Path $ExeDir -Parent) "$name-profile" }
New-Item -ItemType Directory -Force $OutRoot | Out-Null
$sample = @{ MKW_PERF_SAMPLE = '1'; MKW_PERF_SAMPLE_TOP = "$Top"; MKW_PERF_SAMPLE_THREAD = 'Aurora FIFO' }
$configs = [ordered]@{}
$exe = Join-Path $ExeDir 'WiiCompiled.exe'
if ($BaseDir -and (Test-Path (Join-Path $BaseDir 'WiiCompiled.exe'))) {
    $configs.base = $sample.Clone(); $configs.base.EXE = (Join-Path $BaseDir 'WiiCompiled.exe')
}
$configs.new = $sample.Clone(); $configs.new.EXE = $exe
foreach ($k in $configs.Keys) { '{0,-5} {1} {2}' -f $k, (Get-FileHash $configs[$k].EXE -Algorithm SHA1).Hash.Substring(0, 12), $configs[$k].EXE }
$env8 = @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1'; MKW_FRAMERATE = '60'; MKW_BOOT_SECTION = '27' }
if ($Screens -eq '12') { $env8.MKW_TWELVE_VIEW = '1' }
& (Join-Path $PSScriptRoot 'Bench-Race.ps1') -Exe $exe -Configs $configs -BaseEnv $env8 -Runs 1 -Seconds $Seconds -OutDir $OutRoot
$runs = Join-Path $OutRoot 'runs.csv'
if (-not (Test-Path $runs)) { 'no runs.csv'; exit 1 }
foreach ($r in Import-Csv $runs) {
    "===== $($r.config) run $($r.run) (disturbed $($r.disturbed)): $($r.log)"
    if ($r.log -and (Test-Path $r.log)) { Get-Content $r.log | Where-Object { $_ -like '*`[perf`]*sampler*' -or $_ -like '*`[perf`]  *' } }
}
