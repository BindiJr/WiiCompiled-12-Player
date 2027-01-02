# Overnight-Check.ps1: every case of Pre-Playtest-Check.ps1 on one build, and a short report (doc 118). This is the net
# under Merge-Branch's -Checks auto: a merge runs what its files need, this runs everything.
#
#   .\Launcher\Overnight-Check.ps1 -Build                    # build the main checkout's tip, then the full set
#   .\Launcher\Overnight-Check.ps1 -ExeDir <build> -Commit bf9e6b2   # a build that exists, and the commit it was made from
#   .\Launcher\Overnight-Check.ps1 -ExeDir <build> -Commit HEAD -Only M8,B8   # a part (never counts as a clean run)
#
# 1. all cases, two at a time (it takes both test slots; about 90 min); then the cases that only run by themselves;
# 2. each failure once more, alone: "fails again" is a bug to look at, "passed the second time" is still a failure;
# 3. the report: passed / failed, the merges since the last clean run, and for each failure the merges whose changed
#    files that case covers (Pick-Checks.ps1), newest first.
# The report is <OutDir>\<date>.md and latest.md; the last clean run's commit is in last-clean.json. A run counts as
# clean when every case ran and passed the first time. Recordings that end by running out of time (referenceOnly in
# check-map.json) are run and listed, and are no failure. Makes no scheduled task and changes no setting. Exit code 0 when clean.
[CmdletBinding()]
param(
    [string]$ExeDir = '',
    [string]$Commit = '',                               # what ExeDir was built from (with -Build: the main checkout's tip)
    [switch]$Build,
    [string[]]$Only = @(),
    [string]$OutDir = '',                               # default: %LOCALAPPDATA%\Programs\WiiCompiled\OvernightCheck
    [ValidateRange(1, 2)][int]$Parallel = 2,
    [string]$ResultsFrom = ''                           # tests: a results file instead of running games
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
$R = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $OutDir) { $OutDir = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\OvernightCheck' }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$started = Get-Date
$stamp = $started.ToString('yyyyMMdd-HHmm')
$utf8 = New-Object Text.UTF8Encoding $false
$map = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'check-map.json')) | ConvertFrom-Json
function Get-Flagged([string]$Flag) { return @($map.cases.PSObject.Properties | Where-Object { $_.Value.PSObject.Properties[$Flag] -and $_.Value.$Flag } | ForEach-Object { $_.Name }) }
function Git { $ErrorActionPreference = 'Continue'; $o = @(& git.exe -C $R @args 2>$null); if ($LASTEXITCODE) { return $null }; return $o }

if ($Build) {
    if ($ExeDir) { throw '-Build makes its own build: leave -ExeDir out' }
    if (@(Git status --porcelain --ignore-submodules=all --untracked-files=no).Count) { throw "$R has uncommitted changes" }
    $Commit = "$(Git rev-parse HEAD)"
    if (-not $env:COMBINED_TOOLKIT -and (Test-Path 'D:\mariokart_8_player\mkw-merge-toolkit')) { $env:COMBINED_TOOLKIT = 'D:\mariokart_8_player\mkw-merge-toolkit' }
    # one user of the merge workspace at a time (Merge-Branch.ps1's own lock)
    $lock = New-Object System.Threading.Mutex($false, 'Global\MkwMergeBranch')
    try { if (-not $lock.WaitOne([TimeSpan]::FromMinutes(120))) { throw 'a merge has held the lock for 2 hours' } } catch [System.Threading.AbandonedMutexException] { }
    try {
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Build-Playtest.ps1') -Target OvernightBuild | Select-Object -Last 2
        if ($LASTEXITCODE -ne 0) { throw 'the build failed' }
    } finally { $lock.ReleaseMutex() }
    $ExeDir = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\OvernightBuild'
}
if (-not $ExeDir -and -not $ResultsFrom) { throw 'Give -Build, or -ExeDir with -Commit' }
if (-not $Commit) { throw 'Give -Commit: the commit this build was made from (the report says what merged since the last clean run)' }
$sha = "$(Git rev-parse --verify --quiet "$Commit^{commit}")"
if (-not $sha) { throw "Unknown commit $Commit" }

# ---- run
function Invoke-Checks([string[]]$Names, [int]$AtOnce) {
    # Names empty: the whole table. Returns the check's result rows.
    if ($Names.Count -eq 0 -and $AtOnce -eq 0) { return @() }
    $file = Join-Path $OutDir "results-$stamp-$([guid]::NewGuid().ToString('N').Substring(0, 6)).json"
    $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot 'Pre-Playtest-Check.ps1'), '-ExeDir', $ExeDir, '-Parallel', $AtOnce, '-ResultFile', $file)
    if ($Names.Count) { $a += @('-Only', ($Names -join ',')) }
    & powershell @a | Out-Host
    if (-not (Test-Path -LiteralPath $file)) { return @() }
    # (assigned first: PowerShell 5.1 hands a JSON array on as one object)
    $rows = [IO.File]::ReadAllText($file) | ConvertFrom-Json
    return @($rows | ForEach-Object { $_ })
}
# Two linked games (doc 130), not in Pre-Playtest-Check's table: one race and one battle a night, on another course and arena
# each night, so every course comes by in 32 nights, with other numbers of people, every second night drivers who swerve, every third a line
# that goes bad for a while. A race that parts says what differed first. Both games must be the same at every step. About a minute each.
# LINKBACK: one of the two is killed in a cup's first race and started again; they must finish that cup together (4 minutes).
# Every third night their first race stops being the same instead (Test-Link -Leave part).
$linked = @('LINKRACE', 'LINKBATTLE', 'LINKBACK')
function Invoke-Linked([string]$Name) {
    $day = $started.DayOfYear
    if ($Name -eq 'LINKBACK') {
        $dir = Join-Path $OutDir 'linked\back'
        $began = Get-Date
        $said = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Test-Link.ps1') -ExeDir $ExeDir -OutDir $dir -Agree -Own -Call -Split '4,3' -Fast 3 -Leave $(if ($day % 3 -eq 2) { 'part' } else { 'return' }) -Leaver (1 + $day % 2))
        $line = "$($said | Where-Object { $_ -match '^RESULT' } | Select-Object -Last 1)"
        $ok = $line -match 'RESULT: game \d left \((return|part)\); game \d went on$'
        "$(if ($ok) { 'PASS' } else { 'FAIL' })  $Name  $line" | Out-Host
        return [pscustomobject]@{ Case = $Name; Ok = $ok; Why = @(if (-not $ok) { if ($line) { $line } else { 'no result' } }); Log = (Join-Path $dir "side$($day % 2).log"); Seconds = [int]((Get-Date) - $began).TotalSeconds }
    }
    $mode = if ($Name -eq 'LINKRACE') { 0 } else { 2 + $day % 2 }
    $tile = if ($mode) { [Math]::Floor($day / 2) % 10 } else { $day % 32 }
    $dir = Join-Path $OutDir 'linked'
    $began = Get-Date
    $a = @('-ExeDir', $ExeDir, '-OutDir', $dir, '-Mode', $mode, '-Tiles', $tile, '-Split', @('3,3', '5,1', '2,6', '6,4', '1,2')[$day % 5])
    if ($day % 2) { $a += '-Rough' }
    if ($day % 3 -eq 0) { $a += '-Later', '600:150' }
    $said = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Test-LinkCourses.ps1') @a)
    $ok = $LASTEXITCODE -eq 0
    $line = "$($said | Where-Object { $_ -match '^mode ' } | Select-Object -First 1)"
    "$(if ($ok) { 'PASS' } else { 'FAIL' })  $Name  $line" | Out-Host
    return [pscustomobject]@{ Case = $Name; Ok = $ok; Why = @(if (-not $ok) { if ($line) { $said | Where-Object { $_ -match '^(mode |  )' } } else { 'no result' } }); Log = (Join-Path $dir ('m{0}-{1:d2}' -f $mode, [int]$tile)); Seconds = [int]((Get-Date) - $began).TotalSeconds }
}
$alone = Get-Flagged 'alone'; $reference = Get-Flagged 'referenceOnly'
$tok = $null; $err = $null
$ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'Pre-Playtest-Check.ps1'), [ref]$tok, [ref]$err)
$table = $ast.Find({ param($x) $x -is [Management.Automation.Language.AssignmentStatementAst] -and $x.Left.Extent.Text -eq '$cases' }, $true)
$allCases = @([regex]::Matches($table.Extent.Text, "@\{ Name = '(\w+)'") | ForEach-Object { $_.Groups[1].Value })
$want = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() } | Where-Object { $_ })
$partial = $want.Count -gt 0
if (-not $partial) { $want = @($allCases) + $linked }
$unknown = @($want | Where-Object { ($allCases + $linked) -notcontains $_ })
if ($unknown.Count) { throw "No case named $($unknown -join ', ')" }
$again = @{}
if ($ResultsFrom) {
    $given = [IO.File]::ReadAllText($ResultsFrom) | ConvertFrom-Json
    $rows = @($given.first | ForEach-Object { $_ })
    foreach ($x in @($given.again | ForEach-Object { $_ })) { $again[$x.Case] = $x }
} else {
    $rows = @()
    $together = @($want | Where-Object { $alone -notcontains $_ -and $linked -notcontains $_ })
    if ($together.Count) { $rows += @(Invoke-Checks $together $Parallel) }
    foreach ($n in @($want | Where-Object { $alone -contains $_ })) { $rows += @(Invoke-Checks @($n) 1) }
    foreach ($n in @($want | Where-Object { $linked -contains $_ })) { $rows += @(Invoke-Linked $n) }
    foreach ($x in @($rows | Where-Object { -not $_.Ok -and $reference -notcontains $_.Case })) {
        $second = @(if ($linked -contains $x.Case) { Invoke-Linked $x.Case } else { Invoke-Checks @($x.Case) 1 })
        if ($second.Count) { $again[$x.Case] = $second[0] }
    }
}
$ran = @($rows | ForEach-Object { $_.Case })
$notRun = @($want | Where-Object { $ran -notcontains $_ })
$recordings = @($rows | Where-Object { $reference -contains $_.Case })
$judged = @($rows | Where-Object { $reference -notcontains $_.Case })
$failed = @($judged | Where-Object { -not $_.Ok })
$clean = -not $partial -and $failed.Count -eq 0 -and $notRun.Count -eq 0

# ---- what merged since the last clean run
$cleanFile = Join-Path $OutDir 'last-clean.json'
$last = if (Test-Path -LiteralPath $cleanFile) { [IO.File]::ReadAllText($cleanFile) | ConvertFrom-Json } else { $null }
$merges = @(); $since = 'No clean run is on record yet, so these are the last 10 merges.'
if ($last) {
    $null = Git merge-base --is-ancestor $last.commit $sha
    if ($LASTEXITCODE -ne 0) {
        $since = "The last clean run ($($last.commit.Substring(0, 8)), $($last.date)) is not part of this build's history: the last 10 merges instead."
        $last = $null
    }
}
[string[]]$span = if ($last) { $since = "Since the last clean run ($($last.commit.Substring(0, 8)), $($last.date))."; @("$($last.commit)..$sha") } else { @('-10', $sha) }
foreach ($l in @(Git log --first-parent --merges '--format=%H %s' @span)) {
    if (-not $l) { continue }
    $h, $s = $l -split ' ', 2
    $covers = $null
    if ($failed.Count) {
        # what this merge touched, as the picker sees it: the cases that cover any of it
        $j = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Pick-Checks.ps1') -Repo $R -Branch $h -AsJson 2>$null
        if ($LASTEXITCODE -eq 0) { $p = ($j -join "`n") | ConvertFrom-Json; $covers = @(@($p.needs | ForEach-Object { $_.cases } | ForEach-Object { $_ }) + @($p.changedCases) | Select-Object -Unique) }
    }
    $merges += [pscustomobject]@{ Sha = $h.Substring(0, 8); Subject = $s; Covers = $covers }
}

# ---- the report
$o = New-Object System.Collections.Generic.List[string]
$word = if ($partial) { 'part of the set' } elseif ($clean) { 'CLEAN' } else { 'NOT CLEAN' }
$o.Add("# Overnight checks, $($started.ToString('MMM d, yyyy HH:mm')): $word"); $o.Add('')
$o.Add("$($judged.Count - $failed.Count) of $($judged.Count) cases passed, $($failed.Count) failed$(if ($notRun.Count) { ", $($notRun.Count) DID NOT RUN" }). Build of $($sha.Substring(0, 8)). $([int]((Get-Date) - $started).TotalMinutes) min."); $o.Add('')
if ($notRun.Count) { $o.Add("**Did not run:** $($notRun -join ', ')"); $o.Add('') }
if ($failed.Count) {
    $o.Add('## Failures'); $o.Add('')
    foreach ($x in $failed) {
        $f = if ($map.cases.PSObject.Properties[$x.Case]) { $map.cases.($x.Case).feature } elseif ($linked -contains $x.Case) { 'two linked games, the same at every step' } else { 'not in check-map.json' }
        $second = if (-not $again.ContainsKey($x.Case)) { 'not run again' } elseif ($again[$x.Case].Ok) { 'passed the second time: a race or a slow PC, still worth a look' } else { 'fails again' }
        $o.Add("- **$($x.Case)** ($f): $($x.Why -join '; ')")
        $o.Add("  - $second. Log: ``$($x.Log)``")
        $by = @($merges | Where-Object { $_.Covers -and $_.Covers -contains $x.Case } | ForEach-Object { "$($_.Sha) $($_.Subject)" })
        $o.Add("  - Merges that touched what it covers: $(if ($by.Count) { $by -join '; ' } else { 'none that the map knows of' })")
    }
    $o.Add('')
}
$o.Add('## Merged since'); $o.Add(''); $o.Add($since); $o.Add('')
foreach ($g in $merges) { $o.Add("- $($g.Sha) $($g.Subject)") }
if ($merges.Count -eq 0) { $o.Add('- nothing') }
if ($recordings.Count) { $o.Add(''); $o.Add("Recordings, not judged: $((@($recordings | ForEach-Object { $_.Case })) -join ', ').") }
$slow = @($judged | Where-Object { $_.Ok -and $map.cases.PSObject.Properties[$_.Case] -and $map.cases.($_.Case).secs -and $_.Seconds -gt 1.4 * $map.cases.($_.Case).secs + 10 })
if ($slow.Count) { $o.Add(''); $o.Add("Much slower than usual: $((@($slow | ForEach-Object { "$($_.Case) ($($_.Seconds) s, usually $($map.cases.($_.Case).secs))" })) -join ', ').") }
$text = ($o -join "`n") + "`n"
$report = Join-Path $OutDir "$stamp.md"
[IO.File]::WriteAllText($report, $text, $utf8)
[IO.File]::WriteAllText((Join-Path $OutDir 'latest.md'), $text, $utf8)
if ($clean) { [IO.File]::WriteAllText($cleanFile, (@{ commit = $sha; date = $started.ToString('MMM d, yyyy HH:mm') } | ConvertTo-Json), $utf8) }
$text
"RESULT: $word, $($failed.Count) failed ($report)"
exit $(if ($clean -or ($partial -and $failed.Count -eq 0 -and $notRun.Count -eq 0)) { 0 } else { 1 })
