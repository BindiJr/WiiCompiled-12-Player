# Watch-Status.ps1: one screen showing what is building and testing right now, on this PC and on Mark (the second
# PC), refreshed every few seconds. Read-only: it starts, stops and locks nothing.
#
#   .\Launcher\Watch-Status.ps1                 # refresh every 5 s until Ctrl+C
#   .\Launcher\Watch-Status.ps1 -Once           # print once and exit
#   .\Launcher\Watch-Status.ps1 -NoMark         # this PC only
#
# Shows, for each PC:
#   - Launcher scripts running (Merge-Branch, Remote-Build, Pre-Playtest-Check, Time-Builds, ...) with their main
#     arguments and how long they have run;
#   - builds (ninja / cmake / clang / lld) and test games (WiiCompiled.exe) running;
#   - on Mark: the two check slots (MkwCheck1/2), which build and cases each is on, and the live PASS/FAIL lines.
param(
    [int]$Interval = 5,
    [switch]$Once,
    [switch]$NoMark,
    [string]$HostAddr = 'mason@Mark',
    [string]$Key = (Join-Path $env:USERPROFILE '.ssh\id_ed25519_testpc')
)
$ErrorActionPreference = 'SilentlyContinue'

# The same probe runs here and on Mark; it returns JSON so both sides print the same way.
$probe = {
    $now = Get-Date
    $procs = Get-CimInstance Win32_Process
    $byId = @{}; foreach ($p in $procs) { $byId[[int]$p.ProcessId] = $p }
    function Age($p) { if ($p.CreationDate) { [int]($now - $p.CreationDate).TotalSeconds } else { 0 } }
    $scripts = foreach ($p in $procs) {
        if ($p.Name -notmatch '^(powershell|pwsh)\.exe$' -or -not $p.CommandLine) { continue }
        if ($p.CommandLine -notmatch '([A-Za-z0-9]+(?:-[A-Za-z0-9]+)+)\.ps1') { continue }
        $name = $Matches[1]
        if ($name -match '^(Watch-Status|watch-status-probe)$' -or $name -match '-\d+-[0-9a-f]{8}$') { continue }  # skip the viewer and Remote-Build's temporary wrapper scripts
        $rest = ''
        if ($p.CommandLine -match '\.ps1[''"]?\s+(.*)$') { $rest = $Matches[1] }
        [pscustomobject]@{ Name = $name; Args = ($rest -replace '\s+', ' ').Trim(); Secs = (Age $p); Pid = [int]$p.ProcessId }
    }
    # A script started twice through nested PowerShell shows up twice: keep the oldest per name + args.
    $scripts = @($scripts | Sort-Object Secs -Descending | Group-Object Name, Args | ForEach-Object { $_.Group[0] })
    $build = @($procs | Where-Object { $_.Name -match '^(ninja|cmake|clang|clang\+\+|clang-cl|lld-link|ld\.lld|ccache|cl|link|dotnet)\.exe$' })
    $buildSummary = @($build | Group-Object Name | ForEach-Object { "$($_.Name -replace '\.exe$','') x$($_.Count)" })
    $buildSecs = if ($build) { ($build | ForEach-Object { Age $_ } | Measure-Object -Maximum).Maximum } else { 0 }
    # Work another PC started here over SSH (Remote-Build / Remote-Check run inline scripts, so no .ps1 name shows):
    # PowerShell sessions whose parent is sshd, other than this probe.
    $remote = @($procs | Where-Object { $_.Name -match '^(powershell|pwsh)\.exe$' -and $byId[[int]$_.ParentProcessId].Name -eq 'sshd.exe' -and "$($_.CommandLine)" -notmatch 'watch-status-probe' })
    $remoteSecs = if ($remote) { ($remote | ForEach-Object { Age $_ } | Measure-Object -Maximum).Maximum } else { 0 }
    $sync = @($procs | Where-Object { $_.Name -match '^(git|robocopy|tar|7z|scp)\.exe$' } | Group-Object Name | ForEach-Object { "$($_.Name -replace '\.exe$','') x$($_.Count)" })
    $games = @($procs | Where-Object { $_.Name -eq 'WiiCompiled.exe' } | ForEach-Object {
        $dir = if ($_.ExecutablePath) { Split-Path (Split-Path $_.ExecutablePath -Parent) -Leaf } else { '?' }
        $cl = "$($_.CommandLine)"
        [pscustomobject]@{ Folder = $dir; Secs = (Age $_); Headless = ($cl -match '--headless'); Pid = [int]$_.ProcessId }
    })
    $slots = @()
    if (Test-Path 'C:\mkw\test') {
        foreach ($s in 1, 2) {
            $state = (Get-ScheduledTask -TaskName "MkwCheck$s").State
            $job = $null; $jf = "C:\mkw\test\job$s.json"
            $jobSecs = 0
            if (Test-Path $jf) { $job = Get-Content $jf -Raw | ConvertFrom-Json; $jobSecs = [int]($now - (Get-Item $jf).LastWriteTime).TotalSeconds }
            $lines = @(); $done = $false; $since = 0
            if ($job -and $job.out -and (Test-Path $job.out)) {
                $all = @(Get-Content $job.out | ForEach-Object { [string]$_ })
                $lines = @($all | Where-Object { $_ -match '^(PASS|FAIL|SKIP)\b|passed|RESULT|^EXIT' } | Select-Object -Last 30)
                $done = [bool]($all | Where-Object { $_ -match '^EXIT' })
                $since = [int]($now - (Get-Item $job.out).LastWriteTime).TotalSeconds
            }
            $slots += [pscustomobject]@{
                Slot = $s; State = "$state"
                Build = if ($job) { Split-Path $job.exe -Leaf } else { '' }
                Script = if ($job) { "$($job.script)" } else { '' }
                Cases = if ($job) { "$($job.only)" } else { '' }
                Lines = $lines; Done = $done; Since = $since; JobSecs = $jobSecs
            }
        }
    }
    [pscustomobject]@{
        Host = $env:COMPUTERNAME; Remote = $remote.Count; RemoteSecs = $remoteSecs; Sync = $sync; Scripts = $scripts; Build = $buildSummary; BuildSecs = $buildSecs; Games = $games; Slots = $slots
    } | ConvertTo-Json -Depth 5 -Compress
}

function Format-Age([int]$s) {
    if ($s -ge 3600) { '{0}h{1:00}m' -f [int][math]::Floor($s / 3600), [int][math]::Floor(($s % 3600) / 60) }
    elseif ($s -ge 60) { '{0}m{1:00}s' -f [int][math]::Floor($s / 60), ($s % 60) }
    else { "${s}s" }
}

$W = 73
function Bar([double]$frac, [int]$width = 30) {
    $frac = [math]::Max(0.0, [math]::Min(1.0, $frac)); $n = [int][math]::Round($frac * $width)
    '[' + ('#' * $n) + ('.' * ($width - $n)) + ']'
}
function Clock([int]$s) { if ($s -ge 3600) { '{0}h {1:00}m' -f [int][math]::Floor($s / 3600), [int][math]::Floor(($s % 3600) / 60) } else { '{0:00}m {1:00}s' -f [int][math]::Floor($s / 60), ($s % 60) } }
function Rule([string]$ch = '=') { Write-Host ('  ' + ($ch * ($W - 2))) -ForegroundColor DarkCyan }

# One check job (a Mark slot): overall bar, current case bar, lineup chips, results table.
function Show-Suite($sl, $games, [string]$where) {
    $cases = @($sl.Cases -split ',' | Where-Object { $_ })
    $results = @{}; $order = @()
    foreach ($l in $sl.Lines) {
        if ($l -match '^(PASS|FAIL|SKIP)\s+(\S+)\s+\((\d+)\s*s\)') { $results[$Matches[2]] = @{ R = $Matches[1]; S = [int]$Matches[3] }; $order += $Matches[2] }
        elseif ($l -match '^(PASS|FAIL|SKIP)\s+(\S+)') { $results[$Matches[2]] = @{ R = $Matches[1]; S = 0 }; $order += $Matches[2] }
    }
    $running = @($games | Where-Object { $cases -contains $_.Folder -and -not $results.ContainsKey($_.Folder) })
    $total = [math]::Max(1, $cases.Count); $done = $results.Count
    $times = @($results.Values | Where-Object { $_.S -gt 0 } | ForEach-Object { $_.S })
    $avg = if ($times) { ($times | Measure-Object -Average).Average } else { 45 }
    $runFrac = 0.0; foreach ($g in $running) { $runFrac += [math]::Min(0.95, $g.Secs / [math]::Max(1.0, $avg)) }
    $left = [math]::Max(0, $total - $done - $running.Count)
    $eta = [int](($left * $avg + ($running | ForEach-Object { [math]::Max(0, $avg - $_.Secs) } | Measure-Object -Sum).Sum) / [math]::Max(1, [math]::Max(1, $running.Count)))
    $fails = @($results.Values | Where-Object { $_.R -eq 'FAIL' }).Count
    $what = if ($sl.Script) { "$($sl.Script) on $($sl.Build)" } else { $sl.Build }
    $live = if ($sl.State -eq 'Running') { '[LIVE]' } else { '[DONE]' }
    Write-Host ("  Job:     {0}  {1}  ({2}, slot {3})" -f $what, $live, $where, $sl.Slot) -ForegroundColor White
    $col = if ($fails) { 'Red' } else { 'Green' }
    Write-Host ("  OVERALL  {0}  {1,5:N1}%  ({2}/{3} done, {4} failed, elapsed {5}, ETA ~{6})" -f (Bar (($done + $runFrac) / $total)), (100.0 * ($done + $runFrac) / $total), $done, $cases.Count, $fails, (Clock $sl.JobSecs), (Clock $eta)) -ForegroundColor $col
    Write-Host ''
    foreach ($g in $running) {
        $f = [math]::Min(0.99, $g.Secs / [math]::Max(1.0, $avg))
        Write-Host ("  Case:    {0}  |  test game {1}" -f $g.Folder, $(if ($g.Headless) { 'headless' } else { 'in a window' }))
        Write-Host ("  CURRENT  {0}  {1,5:N1}%  (elapsed {2}, ~{3} left)" -f (Bar $f), (100 * $f), (Clock $g.Secs), (Clock ([math]::Max(0, [int]($avg - $g.Secs))))) -ForegroundColor Yellow
    }
    if ($order) { $last = $order[-1]; Write-Host ("  Last:    {0} {1} (output {2} ago)" -f $results[$last].R, $last, (Clock $sl.Since)) }
    Write-Host ''
    Write-Host -NoNewline '  Lineup:  '
    $x = 11
    foreach ($c in $cases) {
        if ($results.ContainsKey($c)) { $chip = "[$(if ($results[$c].R -eq 'PASS') { 'OK' } else { $results[$c].R }) $c]"; $cc = if ($results[$c].R -eq 'PASS') { 'Green' } else { 'Red' } }
        elseif ($running | Where-Object { $_.Folder -eq $c }) { $chip = "[>> $c]"; $cc = 'Yellow' }
        else { $chip = "[.. $c]"; $cc = 'DarkGray' }
        if ($x + $chip.Length + 1 -gt $W) { Write-Host ''; Write-Host -NoNewline '           '; $x = 11 }
        Write-Host -NoNewline "$chip " -ForegroundColor $cc; $x += $chip.Length + 1
    }
    Write-Host ''
    if ($order) {
        Write-Host ''
        Write-Host ('    {0,-14} {1,-7} {2,9}' -f 'CASE', 'RESULT', 'TIME') -ForegroundColor DarkCyan
        foreach ($c in $order) {
            $r = $results[$c]; $cc = if ($r.R -eq 'PASS') { 'Gray' } else { 'Red' }
            Write-Host ('    {0,-14} {1,-7} {2,9}' -f $c, $r.R, $(if ($r.S) { Clock $r.S } else { '-' })) -ForegroundColor $cc
        }
    }
    $other = @($sl.Lines | Where-Object { $_ -match 'RESULT|FAILED' -and $_ -notmatch '^(PASS|FAIL|SKIP)\b' } | Select-Object -Last 2)
    foreach ($l in $other) { Write-Host "    $l" -ForegroundColor $(if ($l -match 'FAIL') { 'Red' } else { 'Gray' }) }
}

# Everything else a PC is doing: scripts, builds, games that no check job owns.
function Show-Activity($st, [string]$where, $ownedGames) {
    Write-Host ("  {0}" -f $where) -ForegroundColor Cyan
    if (-not $st) { Write-Host '    (no answer)' -ForegroundColor DarkYellow; return }
    $any = $false
    foreach ($s in $st.Scripts) {
        if ($s.Name -match '^(run-check|Pre-Playtest-Check)$' -and $ownedGames) { continue }  # shown in the job panel
        $a = if ($s.Args.Length -gt 44) { $s.Args.Substring(0, 41) + '...' } else { $s.Args }
        Write-Host ('    {0,-20} {1,8}  {2}' -f $s.Name, (Clock $s.Secs), $a); $any = $true
    }
    if ($st.Remote) { Write-Host ('    {0,-20} {1,8}  {2} session(s) started from another PC over SSH' -f 'remote job', (Clock $st.RemoteSecs), $st.Remote) -ForegroundColor Yellow; $any = $true }
    if ($st.Sync) { Write-Host ('    {0,-20} {1,8}  {2}' -f 'copying / syncing', '', ($st.Sync -join ', ')) -ForegroundColor Yellow; $any = $true }
    if ($st.Build) { Write-Host ('    {0,-20} {1,8}  {2}' -f 'building', (Clock $st.BuildSecs), ($st.Build -join ', ')) -ForegroundColor Yellow; $any = $true }
    foreach ($g in $st.Games) {
        if ($ownedGames -contains $g.Folder) { continue }
        Write-Host ('    {0,-20} {1,8}  {2}' -f $(if ($g.Headless) { 'test game' } else { 'game (window)' }), (Clock $g.Secs), $g.Folder) -ForegroundColor Yellow; $any = $true
    }
    if (-not $any) { Write-Host '    idle' -ForegroundColor DarkGray }
}

$taglines = @('counting every frame so you do not have to', 'twelve players, zero excuses', 'green is good, red is homework',
              'Mark is doing the heavy lifting', 'checking the checks')
$sshArgs = @('-i', $Key, '-o', 'ConnectTimeout=5', '-o', 'BatchMode=yes', '-o', 'LogLevel=ERROR', $HostAddr)
# The probe goes to Mark once as a file (piping a multi-line script into ssh runs it line by line).
$markReady = $false
if (-not $NoMark) {
    $tmp = Join-Path $env:TEMP 'watch-status-probe.ps1'
    [IO.File]::WriteAllText($tmp, "$probe", (New-Object Text.UTF8Encoding $true))
    & scp -q -i $Key -o ConnectTimeout=5 -o BatchMode=yes -o LogLevel=ERROR $tmp "${HostAddr}:C:/mkw/sync/watch-status-probe.ps1" 2>$null
    $markReady = ($LASTEXITCODE -eq 0)
}

$spin = '|/-\'; $tick = 0
while ($true) {
    $local = (& $probe) | ConvertFrom-Json
    $mark = $null
    if ($markReady) {
        $raw = & ssh @sshArgs 'powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File C:\mkw\sync\watch-status-probe.ps1' 2>$null
        if ($raw) { $mark = ($raw | Select-Object -Last 1) | ConvertFrom-Json }
    }
    if (-not $Once) { Clear-Host }
    Rule
    Write-Host ('  [{0}] WIICOMPILED BUILD + CHECK TRACKER (read-only)  |  {1}' -f $spin[$tick % 4], (Get-Date -Format 'HH:mm:ss')) -ForegroundColor White
    Write-Host ('      ' + $taglines[[int][math]::Floor($tick / 12) % $taglines.Count]) -ForegroundColor DarkGray
    Rule
    $jobs = @()
    foreach ($pc in @(@{ St = $local; Name = 'this PC' }, @{ St = $mark; Name = 'Mark' })) {
        if (-not $pc.St) { continue }
        foreach ($sl in $pc.St.Slots) { # A finished job stays up 5 min; an old job file that shares a result file with a newer run does not.
        if ($sl.State -eq 'Running' -or ($sl.Done -and $sl.Since -lt 300 -and $sl.JobSecs -lt 3600)) { $jobs += @{ Sl = $sl; St = $pc.St; Name = $pc.Name } } }
    }
    if (-not $jobs) { Write-Host '  No check job running.' -ForegroundColor DarkGray }
    foreach ($j in $jobs) { Show-Suite $j.Sl $j.St.Games $j.Name; Rule '-' }
    $markOwned = @(foreach ($j in $jobs) { if ($j.Name -eq 'Mark') { $j.Sl.Cases -split ',' } })
    Write-Host ''
    Show-Activity $local "This PC ($($local.Host))" @()
    if (-not $NoMark) { Show-Activity $mark 'Mark' $markOwned }
    Write-Host ''
    Write-Host ("  Refreshes every {0} s. Ctrl+C to exit." -f $Interval) -ForegroundColor DarkGray
    if ($Once) { break }
    $tick++
    Start-Sleep -Seconds $Interval
}
