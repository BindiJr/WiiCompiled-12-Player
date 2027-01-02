# Test-CheckPicker.ps1: Pick-Checks.ps1 and check-map.json (doc 118). No game, no build; about 20 s.
#   .\Launcher\Test-CheckPicker.ps1
# The picker's rules on a small map of its own, on a small git repository of its own (new cases, changed functions,
# merges), then the real map against the real case table and source tree. Exit code 1 when anything fails.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
$picker = Join-Path $PSScriptRoot 'Pick-Checks.ps1'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$tmp = Join-Path ([IO.Path]::GetTempPath()) "check-picker-test-$PID"
New-Item -ItemType Directory -Force $tmp | Out-Null
$script:failed = 0; $script:passed = 0
function Assert([string]$What, [bool]$Ok, $Got = '') {
    if ($Ok) { $script:passed++; "PASS $What" } else { $script:failed++; "FAIL $What$(if ("$Got") { ": got $Got" })" }
}
function Same($A, $B) { return (@($A) -join ',') -ceq (@($B) -join ',') }
$utf8 = New-Object Text.UTF8Encoding $false

try {
    # ---- a small map: A, B, C always; the rest cover x, y, z
    $cases = [ordered]@{ A = 60; B = 60; C = 60; CHEAP = 40; DEAR = 200; BOTH = 60; LONG = 1000; W1 = 40; W2 = 40; ALONE = 10; NEVER = 10; NEW = $null }
    $caseMap = [ordered]@{}
    foreach ($k in $cases.Keys) { $caseMap[$k] = @{ feature = "case $k"; secs = $cases[$k] } }
    $caseMap['ALONE'].alone = $true; $caseMap['ALONE'].note = 'by itself'; $caseMap['NEVER'].referenceOnly = $true; $caseMap['NEVER'].note = 'a recording'
    $small = @{
        always = @('A', 'B', 'C'); wide = @('W1', 'W2', 'CHEAP'); cases = $caseMap
        sets = @{ s1 = @('CHEAP', 'DEAR'); s2 = @('DEAR') }
        reach = @(@{ file = 'src/logged.cpp'; text = 'first thing done'; set = 's1' }, @{ file = 'src/logged.cpp'; text = 'second thing done'; set = 's2' })
        rules = @(
            @{ files = @('docs/*'); use = 'none'; note = 'docs' }, @{ files = @('src/shared.cpp', 'aurora-main'); use = 'wide'; note = 'shared' }
            @{ files = @('src/table.cpp'); use = 'always'; note = 'every case' }, @{ files = @('src/settings.cpp'); use = 'always'; note = 'NO CASE COVERS THIS, here or overnight: look yourself' }
            @{ files = @('src/x.cpp'); need = @(, @('CHEAP', 'DEAR')) }, @{ files = @('src/y.cpp'); need = @(@('DEAR', 'BOTH'), @('CHEAP', 'BOTH')) }
            @{ files = @('src/z.cpp'); need = @(, @('LONG')) }, @{ files = @('src/crashed.cpp'); need = @(, @('CHEAP')); first = @('DEAR') }, @{ files = @('src/alone.cpp'); need = @(, @('ALONE', 'NEVER')) }, @{ files = @('src/new.cpp'); need = @(, @('NEW')) })
    }
    $map = Join-Path $tmp 'map.json'
    [IO.File]::WriteAllText($map, ($small | ConvertTo-Json -Depth 8), $utf8)
    function Pick([string[]]$Files, [hashtable]$More = @{}) { if (-not $More.ContainsKey('TargetMinutes')) { $More = $More + @{ TargetMinutes = 0 } }; return (& $picker -ChangedFiles $Files -Map $map -AsJson @More) -join "`n" | ConvertFrom-Json }

    $r = Pick 'docs/a.md'
    Assert 'a doc needs only the three that always run' (Same $r.checks @('A', 'B', 'C')) $r.checks
    $r = Pick 'src/x.cpp'
    Assert 'the cheaper of two cases that would do' (Same $r.checks @('A', 'B', 'C', 'CHEAP')) $r.checks
    $r = Pick 'src/x.cpp', 'src/y.cpp'
    Assert 'one case that covers two needs beats two' ($r.checks -contains 'BOTH' -and $r.checks -notcontains 'DEAR') $r.checks
    $r = Pick 'src/never-heard-of.cpp'
    Assert 'an unmapped file is named' (Same $r.unmapped @('src/never-heard-of.cpp')) $r.unmapped
    Assert 'an unmapped file widens the set' (Same $r.checks @('A', 'B', 'C', 'CHEAP', 'W1', 'W2')) $r.checks
    $text = (& $picker -ChangedFiles 'docs/a.md', 'src/never-heard-of.cpp' -Map $map) -join "`n"
    Assert 'and the printed report warns about it' ($text -match 'WARNING: UNMAPPED FILE src/never-heard-of\.cpp') $text
    $r = Pick 'aurora-main'
    Assert 'a shared file gives the wide set, not "unmapped"' ((Same $r.checks @('A', 'B', 'C', 'CHEAP', 'W1', 'W2')) -and $r.unmapped.Count -eq 0 -and $r.wideFor.Count -eq 1) $r.checks
    $r = Pick 'Launcher/Pre-Playtest-Check.ps1'
    Assert 'the check script gives the wide set' ($r.checks -contains 'W1' -and $r.checks -contains 'W2') $r.checks
    $r = Pick 'src/table.cpp'
    Assert '"always" adds nothing' (Same $r.checks @('A', 'B', 'C')) $r.checks
    $r = Pick 'src/settings.cpp'
    Assert 'a file no case covers is said out loud' ("$($r.notes)" -match 'NO CASE COVERS') $r.notes
    $r = Pick 'src/logged.cpp'
    Assert 'a file without a rule goes by its log lines' ((Same $r.checks @('A', 'B', 'C', 'CHEAP')) -and $r.unmapped.Count -eq 0) $r.checks
    $r = Pick 'src/z.cpp' @{ MaxMinutes = 5 }
    Assert 'what does not fit is not run, and is listed' ($r.checks -notcontains 'LONG' -and $r.left.Count -eq 1 -and $r.left[0].cases -contains 'LONG') ($r.left | ConvertTo-Json -Compress)
    $text = (& $picker -ChangedFiles 'src/z.cpp' -Map $map -MaxMinutes 5) -join "`n"
    Assert 'and the printed report says so' ($text -match 'LEFT FOR THE OVERNIGHT RUN[\s\S]*LONG') $text
    $tight = @{ MaxMinutes = (Pick 'docs/a.md' @{ Add = 'DEAR' }).minutes + 0.1 }
    $r = Pick @('src/crashed.cpp', 'src/shared.cpp') $tight.Clone()
    Assert "a rule's first case is taken before all the others" ($r.checks -contains 'DEAR' -and $r.left.Count -gt 0) $r.checks
    $r = Pick @('src/x.cpp', 'src/shared.cpp') $tight.Clone()
    Assert 'which it would not be otherwise' ($r.checks -notcontains 'DEAR') $r.checks
    $r = Pick 'src/z.cpp' @{ MaxMinutes = 0 }
    Assert '-MaxMinutes 0 lifts the limit' ($r.checks -contains 'LONG' -and $r.left.Count -eq 0) $r.checks
    $r = Pick 'src/z.cpp' @{ MaxMinutes = 5; Add = 'long,w1' }
    Assert '-Add always runs, limit or not' ($r.checks -contains 'LONG' -and $r.checks -contains 'W1') $r.checks
    # -Add comes on top: src/x and src/y pick BOTH in 5 min; LONG and W1 must not push it out, nor count against the limit
    foreach ($limits in @{ MaxMinutes = 5; TargetMinutes = 0 }, @{ MaxMinutes = 5; TargetMinutes = 5 }, @{ MaxMinutes = 0; TargetMinutes = 11 }) {
        $without = Pick @('src/x.cpp', 'src/y.cpp', 'src/logged.cpp') $limits.Clone()
        $with = Pick @('src/x.cpp', 'src/y.cpp', 'src/logged.cpp') ($limits + @{ Add = 'long,w1,a' })
        $name = "(limit $($limits.MaxMinutes), target $($limits.TargetMinutes))"
        Assert "the picked set is the same with and without additions $name" ((Same $with.picked $without.checks) -and $with.pickedMinutes -eq $without.minutes) "$($with.picked) / $($without.checks)"
        Assert "and all of it runs, with the added ones $name" (Same $with.checks (@($without.checks) + 'LONG' + 'W1' | Select-Object -Unique)) $with.checks
    }
    $text = (& $picker -ChangedFiles 'src/x.cpp' -Map $map -TargetMinutes 0 -Add 'long,w1,a') -join "`n"
    Assert 'the picked and the total minutes are both printed' ($text -match '(?m)^4 picked, about [\d.,]+ min; with the 2 added on top 6 cases, about [\d.,]+ min') $text
    $threw = $false; try { $null = Pick 'docs/a.md' @{ Add = 'NOSUCH' } } catch { $threw = $true }
    Assert '-Add with a name that does not exist stops' $threw
    $r = Pick 'src/alone.cpp'
    Assert 'cases that run alone or never pass are no cover, and it says so' ((Same $r.checks @('A', 'B', 'C')) -and "$($r.notes)" -match 'no case that can run here covers') $r.notes
    $r = Pick 'src/new.cpp'
    Assert 'a case without a measured time is marked' (Same $r.untimed @('NEW')) $r.untimed
    # two slots in table order: A+CHEAP, B+..: A 65 B 65 C 65 CHEAP 45 -> 65+65 and 65+45
    $r = Pick 'src/x.cpp'
    Assert 'minutes are two slots in table order' ($r.minutes -eq [Math]::Round(130 / 60, 1)) $r.minutes
    $r = Pick 'src/x.cpp' @{ TargetMinutes = 10 }
    Assert 'time left goes to a second case' ($r.checks -contains 'DEAR' -and (Same $r.second @('DEAR'))) $r.checks

    # ---- a small repository: a new case, a changed case, a changed function, a merge
    $g = Join-Path $tmp 'repo'
    New-Item -ItemType Directory -Force (Join-Path $g 'Launcher'), (Join-Path $g 'src'), (Join-Path $g 'runtime\src'), (Join-Path $g 'runtime\include') | Out-Null
    function InRepo { $ErrorActionPreference = 'Continue'; $null = & git -C $g -c user.name=t -c user.email=t@example.invalid -c core.autocrlf=false -c commit.gpgsign=false @args 2>&1; if ($LASTEXITCODE) { throw "git $args" } }
    function Put([string]$Path, [string]$Text) { [IO.File]::WriteAllText((Join-Path $g $Path), $Text, $utf8) }
    $table = { param($extra, $argsOfB, $tail) "# the check`n`$cases = @(`n" + ((@('A', 'C', 'CHEAP', 'DEAR', 'BOTH', 'LONG', 'W1', 'W2') | ForEach-Object { "    @{ Name = '$_'; Args = @('x') }" }) -join "`n") + "`n    @{ Name = 'B'; Args = @('$argsOfB') }`n$extra)`n$tail`n" }
    Put 'Launcher\Pre-Playtest-Check.ps1' (& $table '' 'x' 'Start-Things')
    Put 'src\logged.cpp' "void First() {`n    log(`"first thing done`");`n    a();`n}`n`nvoid Second() {`n    log(`"second thing done`");`n    b();`n}`n"
    Put 'runtime\include\only_here.h' "int v = 1;`n"
    Put 'runtime\src\user.cpp' "#include `"only_here.h`"`n"
    InRepo init -q -b eight-player-split-screen; InRepo add -A; InRepo commit -q -m base
    $script:n = 0
    function Branch([hashtable]$Files) {
        $script:n++; InRepo checkout -q -b "b$($script:n)" eight-player-split-screen
        foreach ($k in $Files.Keys) { Put $k $Files[$k] }
        InRepo add -A; InRepo commit -q -m change
        return "b$($script:n)"
    }
    function PickIn([string]$Branch, [hashtable]$More = @{}) { return (& $picker -Repo $g -Branch $Branch -Map $map -TargetMinutes 0 -AsJson @More) -join "`n" | ConvertFrom-Json }

    $b = Branch @{ 'Launcher\Pre-Playtest-Check.ps1' = (& $table "    @{ Name = 'FRESH'; Args = @('y') }`n" 'x' 'Start-Things') }
    $r = PickIn $b
    Assert 'a new case runs, without the wide set' ((Same $r.changedCases @('FRESH')) -and $r.checks -contains 'FRESH' -and $r.checks -notcontains 'W1') $r.checks
    $r = PickIn (Branch @{ 'Launcher\Pre-Playtest-Check.ps1' = (& $table '' 'z' 'Start-Things') })
    Assert 'a changed case is seen' (Same $r.changedCases @('B')) $r.changedCases
    $r = PickIn (Branch @{ 'Launcher\Pre-Playtest-Check.ps1' = (& $table '' 'x' "# a remark`nStart-Things") })
    Assert 'a comment in the check script is no change' ($r.wideFor.Count -eq 0 -and $r.checks -notcontains 'W1') $r.checks
    $r = PickIn (Branch @{ 'Launcher\Pre-Playtest-Check.ps1' = (& $table '' 'x' 'Start-OtherThings') })
    Assert 'a change to how cases run gives the wide set' ($r.checks -contains 'W1') $r.checks
    $r = PickIn (Branch @{ 'Launcher\Pre-Playtest-Check.ps1' = ((& $table '' 'x' 'Start-Things') -replace "    @\{ Name = 'LONG'[^\n]*\n", '') })
    Assert 'a removed case is reported' ("$($r.notes)" -match 'CASE REMOVED on this branch: LONG') $r.notes
    $second = Branch @{ 'src\logged.cpp' = "void First() {`n    log(`"first thing done`");`n    a();`n}`n`nvoid Second() {`n    log(`"second thing done`");`n    c();`n}`n" }
    $r = PickIn $second
    Assert 'a changed function wants a case that ran it' ($r.checks -contains 'DEAR') $r.checks
    $r = PickIn (Branch @{ 'src\logged.cpp' = "void First() {`n    log(`"first thing done`");`n    d();`n}`n`nvoid Second() {`n    log(`"second thing done`");`n    b();`n}`n" })
    Assert 'and another function in the same file does not' ($r.checks -contains 'CHEAP' -and $r.checks -notcontains 'DEAR') $r.checks
    $r = PickIn (Branch @{ 'runtime\include\only_here.h' = "int v = 2;`n" })
    Assert 'a header whose user is unmapped widens the set' ($r.unmapped -contains 'runtime/src/user.cpp' -and $r.checks -contains 'W1') $r.unmapped
    InRepo checkout -q eight-player-split-screen; InRepo merge -q --no-ff $second -m merge
    $r = PickIn 'HEAD'
    Assert 'a merge already made is judged by what it brought in' ((Same @($r.files | ForEach-Object { $_.file }) @('src/logged.cpp')) -and $r.checks -contains 'DEAR') $r.checks
    $threw = $false; try { $null = PickIn 'HEAD~1' } catch { $threw = $true }
    Assert 'a branch with nothing new stops, instead of picking nothing' $threw

    $tok = $null; $err = $null
    $ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'Pre-Playtest-Check.ps1'), [ref]$tok, [ref]$err)
    $t = $ast.Find({ param($x) $x -is [Management.Automation.Language.AssignmentStatementAst] -and $x.Left.Extent.Text -eq '$cases' }, $true)
    $script:tableNames = @([regex]::Matches($t.Extent.Text, "@\{ Name = '(\w+)'") | ForEach-Object { $_.Groups[1].Value })

    # ---- the overnight report, from made-up results on this repository's own history
    $night = Join-Path $tmp 'night'
    $res = Join-Path $tmp 'results.json'
    $nightNames = @($script:tableNames) + 'LINKRACE', 'LINKBATTLE', 'LINKBACK' # (the night also has linked games, which are in no table)
    function Night([scriptblock]$Fail, [string]$Commit, [string]$OnlyCases = '', [string[]]$Names = $nightNames) {
        $first = @($Names | Where-Object { -not $OnlyCases -or $OnlyCases.Split(',') -contains $_ } | ForEach-Object { $bad = & $Fail $_; @{ Case = $_; Ok = (-not $bad); Seconds = 40; Log = "C:\log\$_"; Why = @($(if ($bad) { $bad })) } } )
        $a = @{ first = $first; again = @($first | Where-Object { -not $_.Ok } | ForEach-Object { @{ Case = $_.Case; Ok = ($_.Case -eq 'M9'); Seconds = 40; Log = ''; Why = @() } }) }
        [IO.File]::WriteAllText($res, ($a | ConvertTo-Json -Depth 5), $utf8)
        $o = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot 'Overnight-Check.ps1'), '-ResultsFrom', $res, '-OutDir', $night, '-Commit', $Commit)
        if ($OnlyCases) { $o += @('-Only', $OnlyCases) }
        $text = (& powershell @o) -join "`n"
        return @{ Text = $text; Code = $LASTEXITCODE }
    }
    $lastClean = Join-Path $night 'last-clean.json'
    $n1 = Night { } 'fa418fd' 'M8,B8'
    Assert 'a part of the set is never a clean run' ($n1.Code -eq 0 -and -not (Test-Path -LiteralPath $lastClean)) $n1.Text
    $n0 = Night { } 'fa418fd' '' $script:tableNames
    Assert 'a night without its linked games is not clean' ($n0.Code -eq 1 -and $n0.Text -match 'Did not run:\*\* LINKRACE, LINKBATTLE, LINKBACK' -and -not (Test-Path -LiteralPath $lastClean)) $n0.Text
    $n2 = Night { param($c) if ($c -eq 'SNDREF') { 'ran out its time' } } 'fa418fd'
    Assert 'everything passed: clean, and remembered (a recording is not judged)' ($n2.Code -eq 0 -and $n2.Text -match ': CLEAN' -and (Test-Path -LiteralPath $lastClean) -and $n2.Text -match 'Recordings, not judged: SNDREF') $n2.Text
    $n3 = Night { param($c) if ($c -in 'M9', 'CARRYTEAM') { 'crash files' } } 'bf9e6b2'
    Assert 'failures: not clean, exit code 1' ($n3.Code -eq 1 -and $n3.Text -match 'NOT CLEAN') $n3.Text
    Assert 'only the merges since the clean run are listed' ($n3.Text -match '6b3431f' -and $n3.Text -match 'bf9e6b2' -and $n3.Text -notmatch '- fa418fd') $n3.Text
    Assert 'a failure names the merge that touched it' ($n3.Text -match 'CARRYTEAM[\s\S]*Merges that touched what it covers: bf9e6b2') $n3.Text
    Assert 'a second pass is told apart from a second failure' ($n3.Text -match 'M9[\s\S]*?passed the second time' -and $n3.Text -match 'CARRYTEAM[\s\S]*?fails again') $n3.Text
    Assert 'a failed run leaves the last clean one' ([IO.File]::ReadAllText($lastClean) -match '"fa418fd') ''

    # ---- the real map
    $real = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'check-map.json')) | ConvertFrom-Json
    $names = @($real.cases.PSObject.Properties | ForEach-Object { $_.Name })
    $missing = @($tableNames | Where-Object { $names -notcontains $_ })
    Assert "every case of Pre-Playtest-Check.ps1 is in the map ($($tableNames.Count))" ($missing.Count -eq 0 -and $tableNames.Count -gt 50) ($missing -join ', ')
    $gone = @($names | Where-Object { $tableNames -notcontains $_ })
    Assert 'and the map has no others' ($gone.Count -eq 0) ($gone -join ', ')
    $asked = @(@($real.always) + @($real.wide) + @($real.rules | Where-Object { $_.PSObject.Properties['need'] } | ForEach-Object { $_.need } | ForEach-Object { $_ }) + @($real.rules | Where-Object { $_.PSObject.Properties['first'] } | ForEach-Object { $_.first }) | Select-Object -Unique)
    $bad = @($asked | Where-Object { $names -notcontains $_ })
    Assert 'every case a rule names exists' ($bad.Count -eq 0) ($bad -join ', ')
    $all = @(& git -C $repo ls-files runtime/src runtime/include runtime/game Launcher docs translator projects | Where-Object { $_ })
    $withLog = @{}; foreach ($x in $real.reach) { $withLog[$x.file] = $true }
    $globs = @($real.rules | ForEach-Object { $_.files } | ForEach-Object { $_ })
    $un = @($all | Where-Object { $f = $_; -not $withLog.ContainsKey($f) -and -not ($globs | Where-Object { $f -like $_ } | Select-Object -First 1) })
    "INFO $($all.Count) files of the repository, $($un.Count) with neither a rule nor a log line (they would widen the set): $((@($un | Select-Object -First 12)) -join ', ')"
    $dead = @($globs | Where-Object { $pat = $_; $pat -like 'runtime/*' -and $pat -notmatch '[*]' -and -not (Test-Path -LiteralPath (Join-Path $repo $pat)) })
    Assert 'no rule names a source file that is gone' ($dead.Count -eq 0) ($dead -join ', ')
    $r = (& $picker -ChangedFiles 'runtime/src/hle/eight_view_counts.h' -AsJson) -join "`n" | ConvertFrom-Json
    Assert "the wide set fits the limit ($($r.minutes) min, $($r.checks.Count) cases)" ($r.left.Count -eq 0 -and $r.minutes -le 15) $r.minutes
    # (the crash of Dec 24: someone left between cups; the late-join merge had left NIGHT10, which catches it, for the night)
    foreach ($f in 'eight_view/menu_front_end.part.h', 'eight_view/menu_front_end_models.part.h', 'eight_view/menu_front_end_cups.part.h', 'eight_view/menu_models.part.h', 'eight_view_picks.cpp') {
        $r = (& $picker -ChangedFiles "runtime/src/hle/$f", 'aurora-main' -AsJson) -join "`n" | ConvertFrom-Json
        Assert "$f picks LEAVER10, even beside the wide set" ($r.checks -contains 'LEAVER10') $r.checks
    }
} finally { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue }
"$($script:passed) passed, $($script:failed) failed"
exit $(if ($script:failed) { 1 } else { 0 })
