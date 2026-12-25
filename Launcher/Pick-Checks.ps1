# Pick-Checks.ps1: the game checks a branch needs (doc 118). Reads Launcher/check-map.json (what each case covers, how
# long it takes, which log lines prove it ran which code), looks at the files and functions the branch changed, and
# prints the cheapest set of Pre-Playtest-Check cases that covers them, plus M8, B8 and M12.
#
#   .\Launcher\Pick-Checks.ps1 -Branch w/my-task                    # against eight-player-split-screen
#   .\Launcher\Pick-Checks.ps1 -Branch w/my-task -Add CUP8,GV12     # and these
#   .\Launcher\Pick-Checks.ps1 -Branch bf9e6b2                      # a merge already made: against its first parent
#   .\Launcher\Pick-Checks.ps1 -Branch w/my-task -NamesOnly         # one line: M8,B8,...
#   .\Launcher\Pick-Checks.ps1 -Branch w/my-task -AsJson            # everything, for scripts
#
# What has to be covered, most important first:
#   1. cases the branch itself added or changed;
#   2. each changed file, by the first rule in check-map.json that matches it: one case of each of the rule's groups.
#      A rule's "first" cases are taken before everything else (a crash that has really happened there).
#      "wide" files (shared by everything) ask for the wide set. A file with no rule goes by the log lines its cases
#      printed, else by the files that include it, else it is UNMAPPED: the wide set runs and the file is named;
#   3. each changed function's own log lines: a case that is known to have printed them.
# Cases are taken cheapest-per-need first, up to -MaxMinutes. What doesn't fit is listed as LEFT FOR THE OVERNIGHT RUN,
# never dropped quietly. Time left under -TargetMinutes goes to a second case for the needs that have only one.
# -Add's cases come on top of all that: they never take a picked case's place, and the time is printed with and without.
[CmdletBinding()]
param(
    [string]$Branch = 'HEAD',
    [string]$Base = '',                                 # default: eight-player-split-screen
    [string[]]$Add = @(),                               # cases to run on top of the picked ones
    [double]$TargetMinutes = 11,                        # 0 = no second look
    [double]$MaxMinutes = 15,                           # 0 = no limit
    [ValidateRange(1, 2)][int]$Parallel = 2,
    [string]$Map = '',                                  # default: check-map.json beside this script
    [string]$Repo = '',                                 # default: this script's checkout
    [string[]]$ChangedFiles = @(),                      # instead of the branch's own (tests; no functions, no new cases)
    [switch]$NamesOnly,
    [switch]$AsJson
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
$mapGiven = [bool]$Map
if (-not $Map) { $Map = Join-Path $PSScriptRoot 'check-map.json' }
if (-not $Repo) { $Repo = Join-Path $PSScriptRoot '..' }
$CheckScript = 'Launcher/Pre-Playtest-Check.ps1'
$Overhead = 5.0      # seconds between two cases in a slot: the copy of the build (measured: 36.1 and 49.5 min runs, Dec 24, 2026)
$UnknownSecs = 120.0 # a case nobody has timed yet

function Invoke-Git([string[]]$GitArgs, [switch]$MayFail) {
    # (UTF-8 both ways: Windows PowerShell would read git's output in the console's code page)
    $old = [Console]::OutputEncoding
    $eap = $ErrorActionPreference
    try {
        [Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
        $ErrorActionPreference = 'Continue'
        $out = @(& git -C $Repo @GitArgs 2>$null)
        $code = $LASTEXITCODE
    } finally { [Console]::OutputEncoding = $old; $ErrorActionPreference = $eap }
    if ($code -ne 0) { if ($MayFail) { return $null }; throw "git $($GitArgs -join ' ') failed ($code)" }
    return $out
}

# The cases a version of Pre-Playtest-Check.ps1 defines (name -> its text), and the rest of the script (the runner).
function Get-CheckCases([string]$Text) {
    $tok = $null; $err = $null
    $ast = [Management.Automation.Language.Parser]::ParseInput($Text, [ref]$tok, [ref]$err)
    $assign = $ast.Find({ param($n) $n -is [Management.Automation.Language.AssignmentStatementAst] -and $n.Left.Extent.Text -eq '$cases' -and $n.Right.Extent.Text.StartsWith('@(') }, $true)
    if (-not $assign) { throw "No `$cases table in $CheckScript" }
    $cases = [ordered]@{}
    foreach ($h in $assign.Right.FindAll({ param($n) $n -is [Management.Automation.Language.HashtableAst] }, $true)) {
        $name = $h.KeyValuePairs | Where-Object { $_.Item1.Extent.Text -eq 'Name' } | Select-Object -First 1
        if ($name) { $cases[$name.Item2.Extent.Text.Trim("'")] = ($h.Extent.Text -replace '\s+', ' ') }
    }
    $a = $assign.Extent
    # The runner: its code without comments, so a reworded comment is no change.
    $code = @($tok | Where-Object { $_.Kind -notin 'Comment', 'NewLine', 'LineContinuation' -and ($_.Extent.EndOffset -le $a.StartOffset -or $_.Extent.StartOffset -ge $a.EndOffset) } | ForEach-Object { $_.Text }) -join ' '
    return @{ Cases = $cases; Runner = $code }
}

# The text of the functions a diff touched, from the file as it is on the branch: from the last line that starts in
# column 1 and opens something, to the next closing brace in column 1.
function Get-ChangedFunctions([string[]]$Lines, [string[]]$Diff) {
    $ranges = New-Object System.Collections.ArrayList
    foreach ($d in $Diff) {
        if ($d -notmatch '^@@ -\S+ \+(\d+)(?:,(\d+))? @@') { continue }
        $from = [Math]::Max([int]$Matches[1] - 1, 0)
        $count = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
        $to = [Math]::Min($from + [Math]::Max($count, 1) - 1, $Lines.Count - 1)
        $from = [Math]::Min($from, $to)
        while ($from -gt 0 -and $Lines[$from] -notmatch '^[A-Za-z_].*\(') { $from-- }
        while ($to -lt $Lines.Count - 1 -and $Lines[$to] -notmatch '^\}') { $to++ }
        if ($to -ge $from -and $to -ge 0) { [void]$ranges.Add(@($from, $to)) }
    }
    return (@($ranges | ForEach-Object { $Lines[$_[0]..$_[1]] }) -join "`n")
}

# Minutes a list of cases takes: started in the check's own order, each in the first slot that is free.
function Get-CheckMinutes([string[]]$Names) {
    $slots = @(0.0) * $Parallel
    foreach ($n in $script:Order) {
        if ($Names -notcontains $n) { continue }
        $i = [array]::IndexOf($slots, ($slots | Measure-Object -Minimum).Minimum)
        $slots[$i] += (Get-CaseSeconds $n) + $Overhead
    }
    return ($slots | Measure-Object -Maximum).Maximum / 60
}
function Get-CaseSeconds([string]$Name) {
    if ($script:Known.ContainsKey($Name) -and $script:Known[$Name].PSObject.Properties['secs'] -and $script:Known[$Name].secs) { return [double]$script:Known[$Name].secs }
    return $UnknownSecs
}
function Test-Flag($Case, [string]$Flag) { return [bool]($Case.PSObject.Properties[$Flag] -and $Case.$Flag) }

$needs = New-Object System.Collections.ArrayList   # Rank, What, Cases (any one of them will do)
$notes = New-Object System.Collections.Generic.List[string]
$unmapped = New-Object System.Collections.Generic.List[string]
$wideFor = New-Object System.Collections.Generic.List[string]
function Add-Need([int]$Rank, [string]$What, [string[]]$Cases) {
    # A case that can't run beside others, or never passes by design, is no cover.
    $can = @($Cases | Where-Object { $script:Order -contains $_ -and -not ($script:Known.ContainsKey($_) -and ((Test-Flag $script:Known[$_] 'alone') -or (Test-Flag $script:Known[$_] 'referenceOnly'))) } | Select-Object -Unique)
    if ($can.Count -eq 0) { $script:notes.Add("no case that can run here covers: $What ($($Cases -join ', '))"); return }
    [void]$script:needs.Add([pscustomobject]@{ Rank = $Rank; What = $What; Cases = $can })
}

# ---- what changed
$range = $null; $merged = $false
if ($ChangedFiles.Count -gt 0) { $files = @($ChangedFiles | ForEach-Object { $_ -split ',' } | Where-Object { $_ }) }
else {
    $tip = Invoke-Git @('rev-parse', '--verify', '--quiet', "$Branch^{commit}") -MayFail
    if (-not $tip) { throw "Unknown branch or commit $Branch" }
    $tip = "$(@($tip)[0])"
    if (-not $Base) { $Base = 'eight-player-split-screen' }
    $baseSha = Invoke-Git @('rev-parse', '--verify', '--quiet', "$Base^{commit}") -MayFail
    if (-not $baseSha) { throw "Unknown base $Base" }
    $from = "$(Invoke-Git @('merge-base', "$(@($baseSha)[0])", $tip))"
    if ($from -eq $tip) {
        # Merged already: a merge commit is judged by what it brought in.
        $merged = $true
        if (Invoke-Git @('rev-parse', '--verify', '--quiet', "$tip^2") -MayFail) { $from = "$(Invoke-Git @('rev-parse', "$tip^1"))" }
        else { throw "$Branch has nothing that $Base doesn't have (and is not a merge commit)" }
    }
    $range = "$from..$tip"
    # (no renames: the old and the new path both count)
    $files = @(Invoke-Git @('diff', '--name-only', '--no-renames', $from, $tip) | Where-Object { $_ })
}

# ---- the map: the branch's own when it changed it (a new file and its rule come together)
$mapText = $null
if ($range -and -not $mapGiven -and -not $merged -and $files -contains 'Launcher/check-map.json') { $mapText = (Invoke-Git @('show', "${tip}:Launcher/check-map.json") -MayFail) -join "`n" }
if (-not $mapText) { $mapText = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $Map).Path) }
$m = $mapText | ConvertFrom-Json
$Known = @{}; foreach ($p in $m.cases.PSObject.Properties) { $Known[$p.Name] = $p.Value }
$Order = @($m.cases.PSObject.Properties | ForEach-Object { $_.Name })

# ---- the cases that can run, and the check script's own changes
$changedCases = @()
if ($range) {
    $new = Get-CheckCases ((Invoke-Git @('show', "${tip}:$CheckScript")) -join "`n")
    # The merged tree's cases: the base's own and the branch's new ones. A merge already made has its own tree.
    $Order = @($new.Cases.Keys)
    if (-not $merged) {
        $now = @((Get-CheckCases ((Invoke-Git @('show', "$(@($baseSha)[0]):$CheckScript")) -join "`n")).Cases.Keys)
        $Order = $now + @($Order | Where-Object { $now -notcontains $_ })
    }
}
if ($files -contains $CheckScript) {
    if (-not $range) { $wideFor.Add($CheckScript) }
    else {
        $was = Get-CheckCases ((Invoke-Git @('show', "${from}:$CheckScript")) -join "`n")
        $changedCases = @($new.Cases.Keys | Where-Object { -not $was.Cases.Contains($_) -or $was.Cases[$_] -cne $new.Cases[$_] })
        foreach ($c in $changedCases) {
            if ($Known.ContainsKey($c) -and (Test-Flag $Known[$c] 'alone')) { $notes.Add("$c changed on this branch and runs only by itself: run it after ($($Known[$c].note))") }
            elseif ($Known.ContainsKey($c) -and (Test-Flag $Known[$c] 'referenceOnly')) { $notes.Add("$c changed on this branch; $($Known[$c].note)") }
            else { Add-Need 1 "case $c is new or changed" @($c) }
        }
        foreach ($c in @($was.Cases.Keys | Where-Object { -not $new.Cases.Contains($_) })) { $notes.Add("CASE REMOVED on this branch: $c") }
        if ($new.Runner -cne $was.Runner) { $wideFor.Add("$CheckScript (the part that runs the cases)") }
    }
}

# ---- each file
$ruleOf = {
    param($f)
    foreach ($r in $m.rules) { foreach ($g in $r.files) { if ($f -like $g) { return $r } } }
    return $null
}
$reachOf = @{}
foreach ($r in $m.reach) { if (-not $reachOf.ContainsKey($r.file)) { $reachOf[$r.file] = New-Object System.Collections.ArrayList }; [void]$reachOf[$r.file].Add($r) }
$rows = New-Object System.Collections.ArrayList
function Resolve-File([string]$f, [string]$what, [int]$depth) {
    # How a file is covered: adds its needs, returns the words for the table.
    $rule = & $script:ruleOf $f
    if ($rule) {
        $note = if ($rule.PSObject.Properties['note']) { $rule.note } else { '' }
        if ($note -like 'NO CASE COVERS*') { $script:notes.Add("${f}: $note") }
        if ($rule.PSObject.Properties['first']) { foreach ($c in $rule.first) { Add-Need 0 $what @($c) } }
        if ($rule.PSObject.Properties['need']) { foreach ($g in $rule.need) { Add-Need 2 $what @($g) }; return "rule: $(if ($rule.PSObject.Properties['first']) { "$($rule.first -join ' + ') first + " })$((@($rule.need) | ForEach-Object { $_ -join '/' }) -join ' + ')" }
        if ($rule.use -eq 'wide') { $script:wideFor.Add($f); return "wide ($note)" }
        if ($rule.use -eq 'always') { return "always set ($note)" }
        return "no game check ($note)"
    }
    if ($script:reachOf.ContainsKey($f)) {
        $by = @($script:reachOf[$f] | ForEach-Object { $script:m.sets.($_.set) } | Select-Object -Unique)
        Add-Need 2 $what $by
        return "log lines: any of $($by.Count) cases"
    }
    if ($depth -eq 0 -and $f -match '\.(h|inc)$' -and $script:range) {
        $users = Invoke-Git @('grep', '-l', '-E', "#include.*[^A-Za-z0-9_]$([regex]::Escape((Split-Path $f -Leaf)))", $script:tip, '--', 'runtime/src', 'runtime/include') -MayFail
        $users = @($users | Where-Object { $_ } | ForEach-Object { $_ -replace '^[0-9a-f]+:', '' } | Where-Object { $_ -ne $f })
        if ($users.Count -gt 0 -and $users.Count -le 6) {
            foreach ($u in $users) { $null = Resolve-File $u "$what (used by $(Split-Path $u -Leaf))" 1 }
            return "by its users: $((@($users | ForEach-Object { Split-Path $_ -Leaf })) -join ', ')"
        }
    }
    $script:unmapped.Add($f)
    return 'UNMAPPED: wide set'
}
foreach ($f in $files) {
    if ($f -eq $CheckScript) { [void]$rows.Add([pscustomobject]@{ File = $f; How = $(if ($changedCases) { "cases changed: $($changedCases -join ', ')" } elseif ($wideFor.Count) { 'wide' } else { 'comments only' }) }); continue }
    $how = Resolve-File $f $f 0
    if ($range -and $reachOf.ContainsKey($f)) {
        $lines = @(Invoke-Git @('show', "${tip}:$f") -MayFail)
        if ($lines.Count) {
            $fn = Get-ChangedFunctions $lines @(Invoke-Git @('diff', '-U0', '--no-renames', $from, $tip, '--', $f))
            $hit = @($reachOf[$f] | Where-Object { $fn.Contains($_.text) })
            foreach ($h in $hit) { Add-Need 3 "$(Split-Path $f -Leaf): `"$($h.text)`"" @($m.sets.($h.set)) }
            if ($hit.Count) { $how += "; $($hit.Count) log lines in what changed" }
        }
    }
    [void]$rows.Add([pscustomobject]@{ File = $f; How = $how })
}
if ($unmapped.Count -or $wideFor.Count) {
    $because = if ($unmapped.Count) { "unmapped: $($unmapped -join ', ')" } else { "shared: $(@($wideFor)[0])" }
    foreach ($c in $m.wide) { if ($Order -contains $c) { Add-Need 2 "wide set ($because)" @($c) } }
}

# ---- choose
$always = @($m.always | Where-Object { $Order -contains $_ })
$added = @($Add | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() } | Where-Object { $_ } | Select-Object -Unique)
foreach ($a in $added) { if ($Order -notcontains $a) { throw "No case named $a (-Add)" } }
$chosen = New-Object System.Collections.Generic.List[string]
foreach ($c in $always) { if (-not $chosen.Contains($c)) { $chosen.Add($c) } }
function Test-Covered($need) { foreach ($c in $need.Cases) { if ($script:chosen.Contains($c)) { return $true } }; return $false }
function Test-Fits([string]$Name, [double]$Limit) { return $Limit -le 0 -or (Get-CheckMinutes (@($script:chosen) + $Name)) -le $Limit }
$left = New-Object System.Collections.ArrayList
# The branch's own new cases take at most 60% of the time first (its worker has just run them), so a branch with many
# long ones still gets its files covered; whatever of them is left comes back at the end.
foreach ($pass in @(0, 1), @(1, 0.6), @(2, 1), @(3, 1), @(1, 1)) {
    $rank = $pass[0]; $cap = $MaxMinutes * $pass[1]
    $open = @($needs | Where-Object { $_.Rank -eq $rank -and -not (Test-Covered $_) })
    while ($open.Count) {
        $gain = @{}
        foreach ($n in $open) { foreach ($c in $n.Cases) { $gain[$c] = 1 + $(if ($gain.ContainsKey($c)) { $gain[$c] } else { 0 }) } }
        # most needs per second first; the name settles a tie, so the same branch always gets the same set
        $best = @($gain.Keys | Sort-Object @{ e = { - $gain[$_] / ((Get-CaseSeconds $_) + $Overhead) } }, { $_ }) | Where-Object { Test-Fits $_ $cap } | Select-Object -First 1
        if (-not $best) { foreach ($n in $open) { [void]$left.Add($n) }; break }
        $chosen.Add($best)
        $open = @($open | Where-Object { $_.Cases -notcontains $best })
    }
}
# A case picked early can be made needless by later ones: drop it if every need it covers has another, longest first.
$leftSet = @($left)
foreach ($c in @($chosen | Where-Object { $always -notcontains $_ } | Sort-Object { - (Get-CaseSeconds $_) })) {
    $null = $chosen.Remove($c)
    if (@($needs | Where-Object { $leftSet -notcontains $_ -and $_.Cases -contains $c -and -not (Test-Covered $_) }).Count) { $chosen.Add($c) }
}
$left = @($left | Where-Object { -not (Test-Covered $_) } | Select-Object -Unique Rank, What, Cases)
# Time left: a second case for the needs that have one only.
$second = New-Object System.Collections.Generic.List[string]
$limit = if ($MaxMinutes -gt 0) { [Math]::Min($TargetMinutes, $MaxMinutes) } else { $TargetMinutes }
while ($limit -gt 0) {
    $gain = @{}
    foreach ($n in $needs) {
        if ($n.Rank -eq 1 -or @($n.Cases | Where-Object { $chosen.Contains($_) }).Count -ne 1) { continue }
        foreach ($c in $n.Cases) { if (-not $chosen.Contains($c)) { $gain[$c] = 1 + $(if ($gain.ContainsKey($c)) { $gain[$c] } else { 0 }) } }
    }
    $best = @($gain.Keys | Sort-Object @{ e = { - $gain[$_] / ((Get-CaseSeconds $_) + $Overhead) } }, { $_ }) | Where-Object { Test-Fits $_ $limit } | Select-Object -First 1
    if (-not $best) { break }
    $chosen.Add($best); $second.Add($best)
}

# The added ones last, so the picked set is the same with and without them.
$picked = @($Order | Where-Object { $chosen.Contains($_) })
$pickedMinutes = [Math]::Round((Get-CheckMinutes $picked), 1)
foreach ($a in $added) { if (-not $chosen.Contains($a)) { $chosen.Add($a) } }
$onTop = @($added | Where-Object { $picked -notcontains $_ })
$left = @($left | Where-Object { -not (Test-Covered $_) })
$names = @($Order | Where-Object { $chosen.Contains($_) })
$minutes = [Math]::Round((Get-CheckMinutes $names), 1)
$untimed = @($names | Where-Object { -not $Known.ContainsKey($_) -or -not $Known[$_].PSObject.Properties['secs'] -or -not $Known[$_].secs })

if ($NamesOnly) { $names -join ','; exit 0 }
if ($AsJson) {
    [pscustomobject]@{ range = $range; checks = $names; minutes = $minutes; picked = $picked; pickedMinutes = $pickedMinutes; always = $always; added = $added; second = @($second); changedCases = @($changedCases)
        unmapped = @($unmapped); wideFor = @($wideFor); untimed = $untimed; notes = @($notes); files = @($rows)
        left = @($left | ForEach-Object { [pscustomobject]@{ what = $_.What; cases = $_.Cases } })
        needs = @($needs | ForEach-Object { [pscustomobject]@{ rank = $_.Rank; what = $_.What; cases = $_.Cases } }) } | ConvertTo-Json -Depth 5
    exit 0
}
"$(@($files).Count) files changed$(if ($range) { " ($($from.Substring(0, 8))..$($tip.Substring(0, 8)))" })"
foreach ($r in $rows) { "  {0}  <- {1}" -f $r.File, $r.How }
foreach ($u in $unmapped) { "WARNING: UNMAPPED FILE $u - no rule, log line or user of it is known, so the wide set runs. Add a rule to Launcher/check-map.json." }
foreach ($n in @($notes | Select-Object -Unique)) { "NOTE: $n" }
foreach ($n in $names) {
    $why = if ($always -contains $n) { 'always' } elseif ($onTop -contains $n) { 'added by hand' } elseif ($second.Contains($n)) { 'second look' }
        else { "$(@($needs | Where-Object { $_.Cases -contains $n } | ForEach-Object { $_.What } | Select-Object -Unique -First 1))" }
    $feature = if ($Known.ContainsKey($n)) { $Known[$n].feature } else { 'new, not in the map yet' }
    "  {0,-13} {1,4} s  {2}  [{3}]" -f $n, [int](Get-CaseSeconds $n), $feature, $why
}
if ($untimed.Count) { "NOTE: no measured time for $($untimed -join ', ') (counted as $([int]$UnknownSecs) s)" }
if ($left.Count) {
    "LEFT FOR THE OVERNIGHT RUN (no room in $MaxMinutes min):"
    foreach ($g in @($left | Group-Object { $_.Cases -join '/' })) {
        "    $($g.Name): $($g.Group[0].What)$(if ($g.Count -gt 1) { " and $($g.Count - 1) more" })"
    }
}
"CHECKS: $($names -join ',')"
if ($added.Count) { "$($picked.Count) picked, about $pickedMinutes min; with the $($onTop.Count) added on top $($names.Count) cases, about $minutes min with $Parallel at once" }
else { "$($names.Count) cases, about $minutes min with $Parallel at once" }
