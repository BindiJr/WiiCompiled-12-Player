# New-PlayersFixture.ps1: the Players screen checks' own files (doc 115 section 7.3): 40 name tags, their ids, a VR each
# and saved races, all made up, under -Dir (never a real UserData). The tag files are written again each time, since the
# checks change them; the races only when their number differs.
param([string]$Dir = (Join-Path $env:TEMP 'mkw-check-players'), [Parameter(Mandatory)][string]$Name, [int]$Races = 120)
$ErrorActionPreference = 'Stop'
$utf8 = New-Object Text.UTF8Encoding $false
$tonight = 'Alex', 'Jamie', 'Toni', 'Riley', 'Quinn', 'Morgan', 'Avery', 'DJ Max', 'Drew', 'Casey', 'xXSpeedXx', 'Jordan'
$names = $tonight + ('Ash Bailey Blake Cam Charlie Dana Eli Emery Finn Frankie Harper Indigo Jules K Kai Kit Lee Logan Max Micah Nico Parker Remy Robin Rowan Sage Sam Skyler' -split ' ')
$icons = 'Baby Mario', 'Baby Luigi', 'Baby Peach', 'Baby Daisy', 'Toad', 'Toadette', 'Koopa Troopa', 'Dry Bones', 'Mario', 'Luigi', 'Peach', 'Daisy', 'Yoshi', 'Birdo', 'Diddy Kong', 'Bowser Jr.', 'Wario', 'Waluigi', 'Donkey Kong', 'Bowser', 'King Boo', 'Rosalina', 'Funky Kong', 'Dry Bowser'
[IO.Directory]::CreateDirectory($Dir) | Out-Null
$tags = "tags`t1`n"; $ids = "ids`t1`n"; $vr = "vr`t1`n"
$id = @{}
for ($i = 0; $i -lt $names.Count; $i++) {
    $id[$i] = '{0:x16}' -f (0x1000 + $i)
    # (Sage has never raced: no icon and no numbers.)
    $tags += "tag`t$($names[$i])`t$(if ($names[$i] -eq 'Sage') { -1 } else { ($i * 7) % 24 })`t0`t1`t-1`n"
    $ids += "id`t$($id[$i])`t$($names[$i])`n"
    if ($names[$i] -ne 'Sage') { $vr += "$($id[$i])`t$(3400 + ($i * 517) % 3000)`t5000`n" }
}
for ($p = 0; $p -lt 12; $p++) { $tags += "pad`tplayer $($p + 1)`t$($tonight[$p])`n" }
[IO.File]::WriteAllText((Join-Path $Dir "$Name.txt"), $tags, $utf8)
[IO.File]::WriteAllText((Join-Path $Dir "$Name-ids.txt"), $ids, $utf8)
$stats = Join-Path $Dir "$Name-stats"
[IO.Directory]::CreateDirectory($stats) | Out-Null
[IO.File]::WriteAllText((Join-Path $stats 'vr.txt'), $vr, $utf8)
$root = Join-Path $stats 'races'
$have = if (Test-Path $root) { @([IO.Directory]::GetFiles($root, '*.jsonl', 'AllDirectories')).Count } else { 0 }
if ($have -eq $Races) { return }
if (Test-Path $root) { Remove-Item -LiteralPath $root -Recurse -Force }
$events = [Text.StringBuilder]::new() # (what a real file has most of: the reader stops before it)
for ($t = 0; $t -lt 700; $t++) { [void]$events.Append("{`"t`":$($t * 12),`"k`":`"hit`",`"r`":$($t % 12 + 1),`"by`":$($t % 7 + 1),`"item`":`"Green Shell`"}`n") }
$tail = $events.ToString()
$rand = New-Object Random 7
$start = [DateTime]'2026-06-01T18:00:00'
for ($n = 0; $n -lt $Races; $n++) {
    $at = $start.AddMinutes([math]::Floor($n * 280000.0 / $Races))
    $folder = Join-Path $root $at.ToString('yyyy-MM')
    [IO.Directory]::CreateDirectory($folder) | Out-Null
    $o = [Text.StringBuilder]::new("{`"v`":1,`"type`":`"race`",`"mode`":`"vs`",`"course`":`"Moo Moo Meadows`",`"racers`":12,`"stepsPerSecond`":60}`n")
    $first = $rand.Next(0, 28)
    $places = 1..12 | Sort-Object { $rand.Next() }
    for ($r = 0; $r -lt 12; $r++) {
        $k = $first + $r
        if ($names[$k] -eq 'Sage') { $k = 0 }
        [void]$o.Append("{`"v`":1,`"race`":`"races/x.jsonl`",`"racer`":$($r + 1),`"player`":$($r + 1),`"tag`":{`"id`":`"$($id[$k])`",`"name`":`"$($names[$k])`"},`"vr`":$(4000 + $rand.Next(2000)),`"vrChange`":8,`"mode`":`"vs`",`"course`":`"Moo Moo Meadows`",`"finished`":true,`"character`":`"$($icons[($k * 7) % 24])`",`"vehicle`":`"Mach Bike`",`"place`":$($places[$r]),`"points`":5,`"nemesis`":{`"racer`":$(($r + 1 + $rand.Next(10)) % 12 + 1),`"hits`":$($rand.Next(1, 5))}}`n")
    }
    [void]$o.Append($tail)
    [IO.File]::WriteAllText((Join-Path $folder ($at.ToString('yyyy-MM-dd_HH-mm-ss') + '_vs_moo-moo-meadows.jsonl')), $o.ToString(), $utf8)
}
