# Two games on this PC play one race over a (simulated) connection (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK).
#   .\Launcher\Test-Link.ps1 -ExeDir <build> [-Delay 3] [-Guess 7] [-Lag 40] [-Jitter 10] [-Loss 3] [-Course 08] [-Ticks 9999]
# Two PCs: the same build and -Port on both, -PeerHost <the other PC's address> with -Side 0 on one and -Side 1 on the other, started
# within a minute of each other; then side0.* and side1.* into one folder, and -Compare -OutDir <it>. Windows asks about
# the firewall the first time (private networks: allow); every test copy is a new program to it, so only use -PeerHost with someone
# at the PC. Without -Side it is both games on this PC over that address (this PC's own). -Part <step>: game 2's race is another from there on, and both must
# say so and where. -Bend: game 2's camera angles are off by the last bit, which must not matter. -OtherFiles: game 2 has another course file: no race.
# Each game drives its own racers with its own scripted pads and gets the other game's over the connection: six each, or with
# -Agree as -Split '8,2' says (1 to 8 each; CPUs take the rest of the 12 unless game 1's rules have none; 13 or more: no race).
# -Drop: the last of game 1's people leaves while it waits for game 2, and the next one in the middle of the vote. -Lag is one
# way, in ms; -Guess 0 is input delay alone. Then every settled step of both games is compared: inputs, places, positions
# and a checksum of the race. -Fast 3 runs quicker than real time (divide the lag by as much); a whole race takes the scripted
# drivers about 13,000 steps, two and a half minutes that way. -Own: each game shows its own six players only; -Pictures
# '600,1200' saves what each shows at those race steps (pics0, pics1). -Shape1 960x720 gives game 2's window another shape as
# the race begins: what its screens show must not change the race (Coin Runners moves coins nobody sees).
# Two shapes (960x720,1280x720) change it every second for a while. -Agree: each game has its own six players and other rules
# and names in its menus, and no seeds from here: they agree on the race themselves (game 1's rules are the ones the race must
# have), and after a whole race each is back on its own page with its own six. -Races 3 (with -Agree): on through the
# pages to the third race, in cups of two: the same cup, points and table in both games; game 2 once takes its "ready" back to
# Join while it waits, and then leaves Courses while everyone votes. Everyone votes for Luigi Circuit; -Mixed: each for another course, and game 2's twelve votes and
# draw must be game 1's (don't drive far on those). -InOrder: game 1's Courses row is In order: no vote, and both must have the same course. -NightEnd: one cup of two, then game 1 ends the night: game 2 must too. -Leave kill|close|freeze|quit|menu|vote (with -Agree): game -Leaver (1 or 2) is ended, closed, frozen for 20
# seconds, quits the race, or is closed after it or while everyone votes for the next course; the other one must finish the race and go on. -Leave return: killed in the race, started again 15 seconds later; the two must meet for the next race and finish the same cup, everyone's points kept. -Leave part: game 2's first race becomes another one (-Part, 1500): both must finish it and go on with one cup. -Differ: game 2 has a mod game 1 hasn't: no race.
# -Call: as online (Play-Online.cmd): game 1 waits to be called, game 2 calls it, and both set delay and guessing by the
# connection as they measure it. Needs -Agree, and real speed (no -Fast).
# -Later '600:150': for 15 seconds from step 600 on the line is so slow (ms one way); with -Call both change their delay.
# -Deep: the trace also has what the first 4 cameras see, which coin groups, and the statistics: the first difference says where to look.
# -Seeds <hex>:<hex>:<hex>: the first race again with the seeds and counter of a log's "agreed" line (the counter in hex); -Rough: the drivers swerve, brake
# and hop several times a second.
# -Drag 20: game 2 draws slowly, a picture every 20 ms or more; -NoExtra: it doesn't run extra steps to keep up. (Real speed, no -Fast.)
# -Ease 0: the other game's karts jump when a guess is put right; -Ease test: they are drawn above the ground (is everything of them moved?).
# -Sound: side0.pcm and side1.pcm, what each game would be heard as (compare-sound.py).
param([Parameter(Mandatory = $true)][string]$ExeDir, [int]$Delay = 3, [int]$Guess = 7, [int]$Lag = 0, [int]$Jitter = 0, [int]$Loss = 0,
    [string]$Course = '08', [int]$Players = 12, [int]$Ticks = 999999, [int]$Mode = 0, [int]$Fast = 0, [int]$RunTimeout = 240, [int]$Port = 47110,
    [string]$OutDir = (Join-Path $env:TEMP 'mkw-link'), [int]$Side = -1, [string]$Set = '', [string]$Shape1 = '', [switch]$Own, [switch]$Agree, [int]$Races = 1, [switch]$Differ, [ValidateSet('', 'kill', 'close', 'freeze', 'quit', 'menu', 'vote', 'return', 'part')][string]$Leave = '', [int]$Leaver = 2, [string]$Pictures = '', [switch]$Mixed, [switch]$InOrder, [switch]$NightEnd,
    [string]$Split = '6,6', [switch]$Drop, [string]$PeerHost = '', [switch]$Compare, [int]$Part = 0, [switch]$Bend, [switch]$OtherFiles, [switch]$Call, [switch]$Sound, [string]$Later = '', [string]$Ease = '', [switch]$Deep, [int]$Drag = 0, [switch]$NoExtra, [string]$Seeds = '', [switch]$Rough)
$ErrorActionPreference = 'Stop'
if ($Leave -eq 'part' -and -not $Part) { $Part = 1500 }
$here = @($Split -split ',' | ForEach-Object { [int]$_ }); $first = $here[0]; if ($Drop) { $here[0] -= 2 }; $all = $here[0] + $here[1]
if ($Agree) { $Players = [Math]::Min($first + $here[1], 12) }
New-Item -ItemType Directory -Force $OutDir | Out-Null
if ($Side -lt 0) {
    if ($Compare) { $said = @('side 0: ran to its last step') } else {
    $jobs = foreach ($s in 0, 1) {
        $a = @{} + $PSBoundParameters
        $a.Side = $s; $a.OutDir = $OutDir
        Start-Job -ScriptBlock { param($file, $a) & $file @a } -ArgumentList $PSCommandPath, $a
        Start-Sleep -Seconds 3 # (two runs starting at the same moment can trip Test-Slot)
    }
    $said = @($jobs | Wait-Job | Receive-Job)
    $said
    $jobs | Remove-Job
    }
    foreach ($s in 0, 1) {
        Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern '\[race-link\]|whole rollback between|NOT KEPT|GIVEN TWICE|TOOK MEMORY' -ErrorAction SilentlyContinue |
            ForEach-Object Line | Where-Object { $_ -match 'DIFFERENT RACES|the races part|the start is|CANNOT|NOT KEPT|GIVEN|TOOK|waiting for' } | Select-Object -First 6 | ForEach-Object { "side ${s}: $_" }
        Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'settled;|whole rollback between' -ErrorAction SilentlyContinue | ForEach-Object Line | Select-Object -Last 2 | ForEach-Object { "side ${s}: $_" }
    }
    if ($Leave) {
        $stay = 2 - $Leaver
        $need = [ordered]@{ "side$stay.log" = @('front end: linked games: cup 1, race 1 of 2', 'our page (visit 2)') }
        if ($Leave -eq 'vote') { $need["side$stay.log"] += 'the other game left the shared pages' }
        if ($Leave -notin 'menu', 'vote') { $need["side$stay.log"] += 'the CPU drives its players from here' }
        if ($Leave -in 'kill', 'close', 'menu', 'vote') { $need["side$stay.log"] += 'the other game has gone; this one goes on alone', 'our page (visit 3)' }
        if ($Leave -eq 'freeze') { foreach ($s in 0, 1) { $need["side$s.log"] = @('the CPU drives its players from here', 'front end: linked games: cup 1, race 1 of 2', 'race 1: agreed', 'the cup goes on', 'linked games: cup 1, race 2 of 2', 'race 1: the other game is here; the start is the same', 'cup 1 won by') } }
        if ($Leave -eq 'part') { foreach ($s in 0, 1) { $need["side$s.log"] = @("the races part at step $Part by", 'the CPU drives its players from here', 'race 1: agreed', 'the cup goes on', 'linked games: cup 1, race 2 of 2', 'race 1: the other game is here; the start is the same', 'cup 1 won by') } }
        if ($Leave -eq 'return') { foreach ($s in 0, 1) { if ($s -ne $stay) { $need["side$s.log"] = @() }; $need["side$s.log"] += 'race 1: agreed', 'the cup goes on', 'linked games: cup 1, race 2 of 2', 'race 1: the other game is here; the start is the same', 'cup 1 won by' } }
        $bad = @(foreach ($f in @($need.Keys)) { foreach ($t in $need[$f]) { if (-not (Select-String -LiteralPath (Join-Path $OutDir $f) -SimpleMatch $t -Quiet)) { "${f}: no '$t'" } } })
        foreach ($s in 0, 1) { Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'race-link\] (race|the other|the race)|linked games:|CPU drives it now|races as a CPU|cup starts over|front end: cup \d|runtime\] PC=' -ErrorAction SilentlyContinue | ForEach-Object { "side ${s}: $($_.Line)" } }
        if ($Leave -in 'freeze', 'return', 'part') { # one cup again: the same people with the same points, as it goes on and at its end
            $cups = foreach ($s in 0, 1) { , @(Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'the cup goes on, .*?: (cup .*)', 'front end: (cup 1, race 2 .*|cup 1 won by.*)', 'front end: cup 1 totals:.*' | ForEach-Object { if ($_.Matches[0].Groups[1].Success) { $_.Matches[0].Groups[1].Value } else { $_.Matches[0].Value } } | Select-Object -Last 4) }
            $cups[0]
            if (@($cups[0]).Count -ne 4 -or ($cups[0] -join '|') -cne ($cups[1] -join '|')) { $bad += "the cups differ; game 2's: $($cups[1] -join ' | ')" }
            foreach ($s in 0, 1) { if (Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern "cup starts over|$(if ($Leave -eq 'part') { 'DIFFERENT, ' } else { 'DIFFERENT RACES' })|WRONG" -Quiet) { $bad += "side${s}: starts over, different or wrong" } }
        }
        $log = Get-Content -LiteralPath (Join-Path $OutDir "side$stay.log")
        # (The ceremony's cup without anybody's trophy reads a missing effect and goes on: doc 40 4o39, not the link's.)
        $known = @($log | Select-String -SimpleMatch 'Stack code refs' | Where-Object { $_ -match 'AwardCupModel::Update' }).Count
        if (@($log | Select-String -SimpleMatch 'runtime] PC=').Count -gt $known -or @($log | Select-String -SimpleMatch 'NOT KEPT').Count) { $bad += 'the game that stayed crashed, or NOT KEPT' }
        if ($bad.Count) { Write-Host "RESULT: $($bad -join '; ')" -ForegroundColor Red; exit 1 }
        Write-Host "RESULT: game $Leaver left ($Leave); game $($stay + 1) went on" -ForegroundColor Green
        return
    }
    if ($Part) { # both must notice, soon, and name the same step and parts
        $where = foreach ($s in 0, 1) { [string](Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'the races part at step (.*)' | Select-Object -First 1 | ForEach-Object { $_.Matches[0].Groups[1].Value }) }
        $files = @(Get-ChildItem -LiteralPath $OutDir -Filter 'side*-parted-race*.txt')
        "game 1: $($where[0])"; "game 2: $($where[1])"
        if ($where[0] -match "^$Part by:.*generator" -and $where[0] -ceq $where[1] -and $files.Count -ge 2) { Write-Host 'RESULT: both games say where their races part' -ForegroundColor Green; return }
        Write-Host "RESULT: the parted race wasn't found the same way in both ($($files.Count) files)" -ForegroundColor Red; exit 1
    }
    if ($Differ -or $OtherFiles -or $all -gt 12) {
        $ok = $true
        foreach ($s in 0, 1) {
            $log = Join-Path $OutDir "side$s.log"
            $no = @(Select-String -LiteralPath $log -SimpleMatch $(if ($all -gt 12) { 'it takes 12' } else { 'NO RACE' }) -ErrorAction SilentlyContinue)
            $started = @(Select-String -LiteralPath $log -SimpleMatch 'front end: start:' -ErrorAction SilentlyContinue)
            "side ${s}: $($no | Select-Object -First 1 | ForEach-Object Line)"
            if ($no.Count -lt 1 -or ($no.Count -gt 1 -and $all -le 12) -or $started.Count -ne 0) { $ok = $false }
        }
        if ($ok) { Write-Host 'RESULT: both games say they differ, and neither starts' -ForegroundColor Green; return }
        Write-Host 'RESULT: games that differ were not refused' -ForegroundColor Red; exit 1
    }
    if ($Agree -and -not ($said -match 'ran to its last step')) { Write-Host 'RESULT: a game got stuck or crashed' -ForegroundColor Red; exit 1 }
    if ($Agree) { # what each raced with: the same 12 racers and names, in the same seats, and two different halves
        $raced = foreach ($s in 0, 1) { (Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'front end: race racers: (.*)' | Select-Object -First 1).Matches.Groups[1].Value }
        $half = @($raced[0] -split ' ')
        "racers (character/vehicle): $($raced[0])"
        if ($raced[0] -cne $raced[1] -or ($here[0] -eq $here[1] -and ($half[0..($here[0] - 1)] -join ' ') -eq ($half[$here[0]..($all - 1)] -join ' '))) { Write-Host "RESULT: the games' racers differ, or game 2's are game 1's: $($raced[1])" -ForegroundColor Red; exit 1 }
        foreach ($s in 0, 1) { # (both games have an Alex: each rates its own only)
            $file = Join-Path $OutDir "side$s.stats.jsonl"
            if (-not (Test-Path -LiteralPath $file)) { continue } # (not a whole race)
            $rated = @(Get-Content -LiteralPath $file | ForEach-Object { $r = $_ | ConvertFrom-Json; if ($null -ne $r.vr) { $r.racer } } | Sort-Object -Unique)
            # (VR goes between two or more people: one alone in their game has none)
            if ($here[$s] -eq 1 -and $rated.Count -eq 0) { "side ${s}: one player, no VR"; continue }
            if (($rated -join ' ') -ne ((1..$here[$s] | ForEach-Object { $_ + $s * $here[0] }) -join ' ')) { Write-Host "RESULT: game $($s + 1) rated racers $rated" -ForegroundColor Red; exit 1 }
            "side ${s}: rated racers $rated"
        }
        foreach ($s in 0, 1) { Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'linked games:' | ForEach-Object { "side ${s}: $($_.Line)" } }
        $draws = foreach ($s in 0, 1) { , @(Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'front end: (the vote draws .*|every vote is for .*)' | ForEach-Object { $_.Matches[0].Groups[1].Value }) }
        $draws[0] | ForEach-Object { "both: $_" }
        if ((@($draws[0]).Count -lt $Races -and -not $InOrder) -or ($draws[0] -join '|') -cne ($draws[1] -join '|')) { Write-Host "RESULT: the draws differ, or nobody voted; game 2's: $($draws[1] -join '; ')" -ForegroundColor Red; exit 1 }
        if ($NightEnd) {
            $ends = foreach ($s in 0, 1) { (Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'front end: the night ends after .*' | Select-Object -First 1).Line -replace '^.*front end: ' }
            # (Each game counts its own players first.)
            if ($ends[1] -match '^(.*?:|.*won by)((?: \d+)+)(.*)$') { $ends[1] = $Matches[1] + (-join (($Matches[2].Trim() -split ' ') | ForEach-Object { " $(([int]$_ + $here[0] - 1) % $all + 1)" })) + $Matches[3] }
            "the end: $($ends[0])"
            if (-not $ends[0] -or $ends[0] -cne $ends[1]) { Write-Host "RESULT: the night's end differs; game 2's: $($ends[1])" -ForegroundColor Red; exit 1 }
        }
        if ($Races -gt 1) { # the cups as each game has them: every race's places and points by player, and the table after it
            $cups = foreach ($s in 0, 1) {
                , @(Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -Pattern 'front end: (cup \d+, race .*|cup \d+ totals:.*)' | ForEach-Object { $_.Matches[0].Groups[1].Value -replace '(?<= )\d+(?=:\d+( |$|;))', 'x' })
            }
            $cups[0]
            if (@($cups[0]).Count -lt 2 * $Races -or ($cups[0] -join '|') -cne ($cups[1] -join '|')) { Write-Host "RESULT: the cups differ; game 2's:" -ForegroundColor Red; $cups[1]; exit 1 }
            if (-not $NightEnd -and [Math]::Max($here[0], $here[1]) -ge 3 -and -not (Select-String -LiteralPath (Join-Path $OutDir 'side1.log') -SimpleMatch 'this game leaves the shared pages' -Quiet)) { Write-Host 'RESULT: game 2 never took its "ready" back, or never left Courses' -ForegroundColor Red; exit 1 }
        }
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
    foreach ($s in 0, 1) {
        if ($broken = Select-String -LiteralPath (Join-Path $OutDir "side$s.log") -SimpleMatch 'NOT KEPT' | Select-Object -First 1) { Write-Host "RESULT: game $($s + 1): $($broken.Line)" -ForegroundColor Red; exit 1 }
    }
    if ($said -match 'ended by itself|timed out') { Write-Host "RESULT: a game crashed or got stuck (the $n settled steps before it are the same)" -ForegroundColor Red; exit 1 }
    if ($n -lt 60) { Write-Host "RESULT: only $n steps" -ForegroundColor Red; exit 1 }
    Write-Host "RESULT: all $n settled steps the same in both games$(if ($whole) { ', to the end of the race' })" -ForegroundColor Green
    return
}
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
$trace = Join-Path $OutDir "side$Side.trace"
Get-ChildItem -LiteralPath $OutDir -Filter "side$Side-parted-race*.txt" | Remove-Item
$dead = Join-Path $OutDir 'dead' # (one game has gone: the other needn't wait)
Remove-Item -LiteralPath $dead, $trace, (Join-Path $OutDir "side$Side.log"), (Join-Path $OutDir "side$Side.stats.jsonl") -ErrorAction SilentlyContinue
$vars = @{
    MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
    MKW_FRONT_END_PLAYERS = "$Players"; MKW_FRONT_END_TVS = '1'; MKW_FRONT_END_COURSE = "$([Convert]::ToInt32($Course, 16))"
    MKW_TEST_FRONT_END_MODE = "$Mode"; MKW_TEST_PADS = '9999999:1:A'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SKIP_INTRO = '1'
    MKW_RACE_DETERMINISTIC = '1'; MKW_RACE_SEEDS = '74A1B095,1234567'; MKW_CUP_TWIST = 'bounty'
    MKW_TEST_DRIVE = "$(7 + 14 * $Side),$Players$(if ($Rough) { ',rough' })" # other drivers on each side: what the other game's racers do can only come over the line
    MKW_ROLLBACK_LINK = "side=$Side,port=$($Port + $Side),peer=$($Port + 1 - $Side),delay=$Delay,guess=$Guess,lag=$Lag,jitter=$Jitter,loss=$Loss,own=$([int][bool]$Own),trace=$trace"
}
$more = @(if ($PeerHost) { "host=$PeerHost" }; if ($Side -eq 1 -and $Part) { "part=$Part" }; if ($Side -eq 1 -and $Bend) { 'bend=1' }; if ($Side -eq 1 -and $Drag) { "drag=$Drag" }; if ($NoExtra) { 'extra=0' }; if ($Side -eq 0 -and $Drop) { 'drop=1' }; if ($Later) { "later=$Later" }; if ($Ease) { "ease=$Ease" }; if ($Deep) { 'deep=1' }; if ($Seeds) { "seeds=$Seeds" }) -join ','
if ($Call) { $vars['MKW_ROLLBACK_LINK'] = $vars['MKW_ROLLBACK_LINK'] -replace 'delay=\d+,guess=\d+', 'delay=auto'; if ($Side -eq 0) { $vars['MKW_ROLLBACK_LINK'] = $vars['MKW_ROLLBACK_LINK'] -replace 'peer=\d+', 'host=anyhere' } }
if ($more) { $vars['MKW_ROLLBACK_LINK'] = $vars['MKW_ROLLBACK_LINK'] -replace ',trace=', ",$more,trace=" }
if ($Agree) {
    foreach ($k in 'MKW_RACE_DETERMINISTIC', 'MKW_RACE_SEEDS', 'MKW_CUP_TWIST') { $vars.Remove($k) }
    $mine = if ($Side -eq 0) { $first } else { $here[1] }
    $vars['MKW_FRONT_END_PLAYERS'] = "$mine"
    $vars['MKW_ROLLBACK_LINK'] = $vars['MKW_ROLLBACK_LINK'] -replace ',trace=', ',agree=1,trace='
    $vars['MKW_TEST_FRONT_END_TWIST'] = "$(2 + $Side)"
    $vars['MKW_TEST_FRONT_END_VS_RULES'] = @('11', '22')[$Side]; $vars['MKW_TEST_FRONT_END_BATTLE_RULES'] = @('11', '22')[$Side]
    $names = @(@('Alex', 'Morgan', 'Jordan', 'Riley', 'Bailey', 'DJ Max', 'Robin', 'Jamie'), @('Taylor', 'Sam', 'Casey', 'Quinn', 'Alex', 'Toni', 'Drew', 'Kim'))[$Side][0..($mine - 1)]
    $tags = Join-Path $OutDir "tags$Side.txt"; $k = 0; $text = "tags`t1`n"
    foreach ($n in $names) { ++$k; $text += "tag`t$n`t-1`t0`t1`t-1`npad`tplayer $k`t$n`n" }
    [IO.File]::WriteAllText($tags, $text); $vars['MKW_TEST_FRONT_END_TAGS'] = $tags
    if ($Leave -eq 'quit' -and $Side -eq $Leaver - 1) { $vars['MKW_TEST_FRONT_END_BACK'] = 'quit' }
    if (-not $Mixed) { $vars['MKW_TEST_FRONT_END_PILE'] = '0' } # (everyone votes for Luigi Circuit: some courses stop a scripted driver for good)
    if ($InOrder -and $Side -eq 0) { $vars['MKW_TEST_FRONT_END_VS_RULES'] = '211' }
    if ($Races -gt 1 -or $Leave) {
        $vars['MKW_TEST_FRONT_END_SETS'] = if ($NightEnd) { '101' } else { '201' }
        if ($Side -eq 1 -and -not $Leave -and -not $NightEnd) { $vars['MKW_ROLLBACK_LINK'] = $vars['MKW_ROLLBACK_LINK'] -replace ',trace=', ',back=1,trace=' }
    }
    if ($Differ -and $Side -eq 1) {
        $mods = Join-Path $OutDir 'mods'; New-Item -ItemType Directory -Force (Join-Path $mods 'another-mod') | Out-Null
        $vars['MKW_MODS_DIR'] = $mods
    }
    if ($OtherFiles) { # both have the same mod by name; game 2's Luigi Circuit is another file
        $mods = Join-Path $OutDir "mods$Side"; $race = New-Item -ItemType Directory -Force (Join-Path $mods 'a-mod\Race\Course')
        [IO.File]::WriteAllText((Join-Path $race 'test_course.szs'), "game $Side")
        $vars['MKW_MODS_DIR'] = $mods
    }
    if ($Side -eq 1) { $vars['MKW_FRONT_END_COURSE'] = '1'; $vars['MKW_TEST_FRONT_END_MODE'] = '0' }
}
if ($Pictures) { $vars['MKW_CAPTURE_STEPS'] = $Pictures; $vars['MKW_CAPTURE_DIR'] = (New-Item -ItemType Directory -Force (Join-Path $OutDir "pics$Side")).FullName }
if ($Sound) { $vars['MKW_RECORD_SOUND'] = Join-Path $OutDir "side$Side.pcm" }
if ($Fast -gt 1) { $vars['MKW_TEST_FAST'] = "$Fast" }
foreach ($pair in @($Set -split ';' | Where-Object { $_ })) { $at = $pair.IndexOf('='); $vars[$pair.Substring(0, $at)] = $pair.Substring($at + 1) }
$slot = Enter-TestSlot -Kind PassFail
$proc = $null; $dir = $null; $why = 'timed out'; $turn = 0; $left = $frozen = $false
try {
    $dir = New-TestCopy -ExeDir $ExeDir -Name "link-$Side" -ShaderCacheFrom (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay')
    $began = Get-Date
    $proc = Start-TestGame -Dir $dir -Arguments @('--headless', "--race=0x$Course") -Env $vars
    while (((Get-Date) - $began).TotalSeconds -lt $RunTimeout) {
        if ($left -and $proc.HasExited) { $why = ''; break }
        if ($proc.HasExited) { $why = "the game ended by itself (exit code $($proc.ExitCode))"; Set-Content $dead $Side; break }
        if (Test-Path -LiteralPath $dead) { $why = 'stopped: the other game has gone'; break }
        Start-Sleep -Seconds 1
        if ($Leave) {
            $live = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1
            if (-not $live) { continue }
            $has = { param($t) Select-String -LiteralPath $live.FullName -SimpleMatch $t -Quiet }
            if ($Side -eq $Leaver - 1 -and -not $left -and -not $frozen -and $Leave -notin 'quit', 'part') {
                $at = [string](Get-Content -LiteralPath $trace -Tail 2 -ErrorAction SilentlyContinue | Select-Object -First 1)
                $now = if ($Leave -eq 'menu') { & $has 'our page (visit 2)' } elseif ($Leave -eq 'vote') { & $has 'courses (race 2' } else { $at -match '^(\d+) ' -and [int]$Matches[1] -ge 1500 }
                if (-not $now) { continue }
                $left = $Leave -notin 'freeze', 'return'
                if (-not ('Link.Proc' -as [type])) { Add-Type -Namespace Link -Name Proc -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("ntdll.dll")] public static extern int NtSuspendProcess(System.IntPtr p);
[System.Runtime.InteropServices.DllImport("ntdll.dll")] public static extern int NtResumeProcess(System.IntPtr p);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern System.IntPtr FindWindowEx(System.IntPtr p, System.IntPtr after, string cls, string name);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(System.IntPtr w, out int pid);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr w, uint m, System.IntPtr a, System.IntPtr b);
'@ }
                if ($Leave -eq 'return') { # closed the hard way, and a new copy of the game started, as its people would
                    $frozen = $true; Stop-Process -Id $proc.Id -Force; $proc.WaitForExit(15000) | Out-Null
                    Copy-Item -LiteralPath $live.FullName -Destination (Join-Path $OutDir "side$Side-before.log") -Force
                    Move-Item -LiteralPath $trace -Destination (Join-Path $OutDir "side$Side-before.trace") -Force
                    Remove-TestCopyFiles $dir | Out-Null
                    Start-Sleep -Seconds 15
                    $dir = New-TestCopy -ExeDir $ExeDir -Name "link-$Side-again" -ShaderCacheFrom (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay')
                    $proc = Start-TestGame -Dir $dir -Arguments @('--headless', "--race=0x$Course") -Env $vars
                    continue
                }
                if ($Leave -eq 'kill') { Stop-Process -Id $proc.Id -Force; $proc.WaitForExit(15000) | Out-Null }
                elseif ($Leave -eq 'freeze') {
                    $frozen = $true; [Link.Proc]::NtSuspendProcess($proc.Handle) | Out-Null; Start-Sleep -Seconds 20; [Link.Proc]::NtResumeProcess($proc.Handle) | Out-Null
                }
                else {
                    $w = [IntPtr]::Zero; $owner = 0
                    while (($w = [Link.Proc]::FindWindowEx([IntPtr]::Zero, $w, 'SDL_app', [NullString]::Value)) -ne [IntPtr]::Zero) {
                        [Link.Proc]::GetWindowThreadProcessId($w, [ref]$owner) | Out-Null
                        if ($owner -eq $proc.Id) { [Link.Proc]::PostMessage($w, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null }
                    }
                }
                if ($Leave -ne 'freeze') { continue }
            }
            $end = if ($Leave -in 'freeze', 'return', 'part') { 'cup 1 won by' } elseif ($Leave -eq 'quit') { if ($Side -eq $Leaver - 1) { 'never' } else { 'our page (visit 2)' } } else { 'our page (visit 3)' }
            if (& $has $end) { $why = ''; Start-Sleep -Seconds 5; if ($Leave -eq 'quit') { Set-Content $dead $Side }; break }
            continue
        }
        if ($Differ -or $OtherFiles -or $all -gt 12) {
            $live = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($live -and (Select-String -LiteralPath $live.FullName -SimpleMatch $(if ($all -gt 12) { 'it takes 12' } else { 'NO RACE' }) -Quiet)) { $why = ''; Start-Sleep -Seconds 8; break }
            continue
        }
        $tail = @(Get-Content -LiteralPath $trace -Tail 2 -ErrorAction SilentlyContinue)
        if ($tail.Count -lt 2) { continue }
        if ($Shape1 -and $Side -eq 1) {
            if (-not ('Link.Win' -as [type])) { Add-Type -Namespace Link -Name Win -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern System.IntPtr FindWindowEx(System.IntPtr p, System.IntPtr after, string cls, string name);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(System.IntPtr w, out int pid);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern bool SetWindowPos(System.IntPtr w, System.IntPtr after, int x, int y, int cx, int cy, uint flags);
'@ }
            # (Two shapes, '960x720,1280x720': back and forth once a second until step 1400, then the first.)
            $shapes = @($Shape1 -split ','); $more = $shapes.Count -gt 1 -and [int]($tail[0] -replace ' .*') -lt 1400
            $shape = if ($more) { $shapes[$turn++ % $shapes.Count] } else { $shapes[0] }
            $w = [IntPtr]::Zero; $owner = 0
            while (($w = [Link.Win]::FindWindowEx([IntPtr]::Zero, $w, 'SDL_app', [NullString]::Value)) -ne [IntPtr]::Zero) {
                [Link.Win]::GetWindowThreadProcessId($w, [ref]$owner) | Out-Null
                if ($owner -eq $proc.Id) { $size = $shape -split 'x'; [Link.Win]::SetWindowPos($w, [IntPtr]::Zero, 0, 0, [int]$size[0], [int]$size[1], 0x16) | Out-Null; "side 1: its window is $shape from step $($tail[0] -replace ' .*')" }
            }
            if (-not $more) { $Shape1 = '' }
        }
        $live = if ($Races -gt 1) { Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1 }
        if ($live -and @(Select-String -LiteralPath $live.FullName -SimpleMatch 'the race is over at step').Count -lt $Races) { continue }
        if ($Races -gt 1 -or $tail[1] -like 'over*') { # its statistics are written a moment later, and the other game may still need our last inputs
            $why = ''
            for ($i = 0; $i -lt 25 -and -not (Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue); ++$i) { Start-Sleep -Seconds 1 }
            Start-Sleep -Seconds 4
            if ($Agree) { # back on its page
                $live = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' | Select-Object -First 1
                $back = $false
                for ($i = 0; $i -lt 60 -and -not $back -and -not $proc.HasExited; ++$i) { Start-Sleep -Seconds 1; $back = Select-String -LiteralPath $live.FullName -SimpleMatch $(if ($NightEnd) { 'sets done' } else { "our page (visit $($Races + 1))" }) -Quiet }
                Start-Sleep -Seconds 3
                if ($proc.HasExited) { $why = "the game ended by itself after the race (exit code $($proc.ExitCode))" } elseif (-not $back) { $why = 'timed out on the way back to its page' }
            }
            break
        }
        if ($tail[0] -match '^(\d+) ' -and [int]$Matches[1] -ge $Ticks) { $why = ''; Start-Sleep -Seconds 2; break }
    }
} finally {
    Stop-TestGame $proc | Out-Null
    if ($dir) {
        $log = Get-ChildItem -LiteralPath (Join-Path $dir 'UserData\Logs') -Recurse -Filter 'console.log' -ErrorAction SilentlyContinue | Select-Object -First 1
        Get-ChildItem (Join-Path $dir 'UserData\Stats\races') -Recurse -Filter *.jsonl -ErrorAction SilentlyContinue | Get-Content | Set-Content (Join-Path $OutDir "side$Side.stats.jsonl") -Encoding utf8
        if ($log) { Get-ChildItem -LiteralPath $log.DirectoryName -Filter 'parted-race*.txt' | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $OutDir "side$Side-$($_.Name)") } }
        if ($log) { Copy-Item -LiteralPath $log.FullName -Destination (Join-Path $OutDir "side$Side.log") -Force }
        if ($log) { Copy-Item -LiteralPath (Join-Path $log.DirectoryName 'online-report.txt') -Destination (Join-Path $OutDir "side$Side-online-report.txt") -Force -ErrorAction SilentlyContinue }
    }
    Exit-TestSlot $slot | Out-Null
    if ($dir) { Remove-TestCopyFiles $dir | Out-Null }
}
"side ${Side}: $(if ($why) { $why } else { 'ran to its last step' }) ($([int]((Get-Date) - $began).TotalSeconds) s)"
