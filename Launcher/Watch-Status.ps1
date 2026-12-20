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
            if (Test-Path $jf) { $job = Get-Content $jf -Raw | ConvertFrom-Json }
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
                Lines = $lines; Done = $done; Since = $since
            }
        }
    }
    [pscustomobject]@{
        Host = $env:COMPUTERNAME; Scripts = $scripts; Build = $buildSummary; BuildSecs = $buildSecs; Games = $games; Slots = $slots
    } | ConvertTo-Json -Depth 5 -Compress
}

function Format-Age([int]$s) {
    if ($s -ge 3600) { '{0}h{1:00}m' -f [int][math]::Floor($s / 3600), [int][math]::Floor(($s % 3600) / 60) }
    elseif ($s -ge 60) { '{0}m{1:00}s' -f [int][math]::Floor($s / 60), ($s % 60) }
    else { "${s}s" }
}

function Show-Side($title, $st) {
    Write-Host ''
    Write-Host ("== $title " + ('=' * [math]::Max(0, 60 - $title.Length))) -ForegroundColor Cyan
    if (-not $st) { Write-Host '  (no answer)' -ForegroundColor DarkYellow; return }
    if ($st.Scripts) {
        foreach ($s in $st.Scripts) {
            $a = if ($s.Args.Length -gt 90) { $s.Args.Substring(0, 87) + '...' } else { $s.Args }
            Write-Host ('  {0,-20} {1,7}  {2}' -f $s.Name, (Format-Age $s.Secs), $a)
        }
    } else { Write-Host '  no Launcher scripts running' -ForegroundColor DarkGray }
    if ($st.Build) { Write-Host ('  building: {0}  ({1})' -f ($st.Build -join ', '), (Format-Age $st.BuildSecs)) -ForegroundColor Yellow }
    foreach ($g in $st.Games) {
        $kind = if ($g.Headless) { 'test game (headless)' } else { 'game (window)' }
        Write-Host ('  {0}: {1}  ({2})' -f $kind, $g.Folder, (Format-Age $g.Secs)) -ForegroundColor Yellow
    }
    foreach ($sl in $st.Slots) {
        if ($sl.State -ne 'Running') {
            $last = if ($sl.Build) { "  (last job: $($sl.Build))" } else { '' }
            Write-Host "  check slot $($sl.Slot): idle$last" -ForegroundColor DarkGray; continue
        }
        $what = if ($sl.Script) { $sl.Script } else { $sl.Cases }
        $tag = 'running'
        Write-Host ("  check slot $($sl.Slot): $tag  $($sl.Build)  [$what]  last output $(Format-Age $sl.Since) ago") -ForegroundColor $(if ($sl.State -eq 'Running') { 'Yellow' } else { 'Gray' })
        $show = if ($sl.State -eq 'Running') { $sl.Lines } else { @($sl.Lines | Select-Object -Last 3) }
        if ($sl.State -eq 'Running' -and $sl.Cases) {
            $total = @($sl.Cases -split ',' | Where-Object { $_ }).Count
            $doneN = @($sl.Lines | Where-Object { $_ -match '^(PASS|FAIL|SKIP)\b' }).Count
            if ($total) { Write-Host ("    {0} of {1} cases done" -f $doneN, $total) }
        }
        foreach ($l in $show) {
            $c = if ($l -match '^FAIL|FAILED') { 'Red' } elseif ($l -match '^PASS|pass') { 'Green' } else { 'Gray' }
            Write-Host "    $l" -ForegroundColor $c
        }
    }
}

$sshArgs = @('-i', $Key, '-o', 'ConnectTimeout=5', '-o', 'BatchMode=yes', '-o', 'LogLevel=ERROR', $HostAddr)
# The probe goes to Mark once as a file (piping a multi-line script into ssh runs it line by line).
$markReady = $false
if (-not $NoMark) {
    $tmp = Join-Path $env:TEMP 'watch-status-probe.ps1'
    [IO.File]::WriteAllText($tmp, "$probe", (New-Object Text.UTF8Encoding $true))
    & scp -q -i $Key -o ConnectTimeout=5 -o BatchMode=yes -o LogLevel=ERROR $tmp "${HostAddr}:C:/mkw/sync/watch-status-probe.ps1" 2>$null
    $markReady = ($LASTEXITCODE -eq 0)
}

while ($true) {
    $local = (& $probe) | ConvertFrom-Json
    $mark = $null
    if ($markReady) {
        $raw = & ssh @sshArgs 'powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File C:\mkw\sync\watch-status-probe.ps1' 2>$null
        if ($raw) { $mark = ($raw | Select-Object -Last 1) | ConvertFrom-Json }
    }
    if (-not $Once) { Clear-Host }
    Write-Host ("WiiCompiled status  {0}   (refresh every {1} s, Ctrl+C to stop)" -f (Get-Date -Format 'HH:mm:ss'), $Interval)
    Show-Side "This PC ($($local.Host))" $local
    if (-not $NoMark) { Show-Side 'Mark' $mark }
    if ($Once) { break }
    Start-Sleep -Seconds $Interval
}
