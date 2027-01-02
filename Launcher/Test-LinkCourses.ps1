# Two linked games on every course and arena (docs/8-player/130-rollback.md section 12): Test-Link once for each, one after another,
# with the wrong guesses a far connection has. A line each: the course both raced, steps compared, falls of step, the result.
#   .\Launcher\Test-LinkCourses.ps1 -ExeDir <build> -OutDir <folder> [-Mode 0|2|3] [-Tiles 0,5,31] [-Ticks 4200]
# -Mode 0: the 32 courses, 2 and 3: the 10 arenas in Balloon Battle and Coin Runners. -Tiles: which, as they stand on the Courses page, from 0.
# A race that parts runs once more with the same seeds and -Deep (<folder>-why), and says what differed first. -Rough and -Later: as Test-Link.
# Three people in each game and six CPUs, who get around every course (the scripted drivers don't). About a minute each. The seeds are new every time, as in a real night; the logs have them.
param([Parameter(Mandatory = $true)][string]$ExeDir, [Parameter(Mandatory = $true)][string]$OutDir, [ValidateSet(0, 2, 3)][int]$Mode = 0, [int[]]$Tiles = @(),
    [int]$Ticks = 4200, [string]$Split = '3,3', [int]$Lag = 33, [switch]$Deep, [switch]$Rough, [string]$Later = '', [string]$Seeds = '')
if ($Tiles.Count -eq 0) { $Tiles = 0..$(if ($Mode) { 9 } else { 31 }) }
$bad = 0
foreach ($tile in $Tiles) {
    $dir = Join-Path $OutDir "m$Mode-$('{0:d2}' -f $tile)"
    $began = Get-Date
    $said = & (Join-Path $PSScriptRoot 'Test-Link.ps1') -ExeDir $ExeDir -Own -Agree -Split $Split -Mode $Mode -Fast 3 -Delay 2 -Guess 9 -Lag $Lag -Jitter 5 -Loss 3 -Ticks $Ticks -Deep:$Deep -Rough:$Rough -Later $Later -Seeds $Seeds -OutDir $dir -Set "MKW_TEST_FRONT_END_PILE=$tile" 6>&1 | Out-String
    $result = if ($said -match 'RESULT: (.*)') { $Matches[1].Trim() } else { 'no result' }
    $course = if ($said -match 'both: every vote is for (\w+)') { $Matches[1] } else { '??' }
    $backs = [regex]::Matches($said, '(\d+) times back') | ForEach-Object { $_.Groups[1].Value }
    if ($result -notmatch '^all \d+ settled') { ++$bad }
    "mode $Mode tile $tile course ${course}: $result; back $($backs -join ' and ') times ($([int]((Get-Date) - $began).TotalSeconds) s)"
    Set-Content (Join-Path $dir 'said.txt') $said -Encoding utf8
    if ($result -match 'part at step') {
        $from = $dir
        $agreed = Select-String -LiteralPath (Join-Path $dir 'side0.log') -Pattern 'seeds (\w+) (\w+), counter (\d+)' | Select-Object -First 1
        if (-not $Deep -and $agreed) {
            $m = $agreed.Matches[0].Groups
            $same = '{0}:{1}:{2:X}' -f $m[1].Value, $m[2].Value, [int]$m[3].Value
            $again = "$dir-why"
            $second = & (Join-Path $PSScriptRoot 'Test-Link.ps1') -ExeDir $ExeDir -Own -Agree -Split $Split -Mode $Mode -Fast 3 -Delay 2 -Guess 9 -Lag $Lag -Jitter 5 -Loss 3 -Ticks $Ticks -Deep -Rough:$Rough -Later $Later -Seeds $same -OutDir $again -Set "MKW_TEST_FRONT_END_PILE=$tile" 6>&1 | Out-String
            "  seeds ${same}; again with them: $(if ($second -match 'RESULT: (.*)') { $Matches[1].Trim() } else { 'no result' })"
            if ($second -match 'part at step') { $from = $again }
        }
        & python (Join-Path $PSScriptRoot 'Compare-LinkTrace.py') $from 8 | ForEach-Object { "  $_" }
    }
}
"$($Tiles.Count - $bad) of $($Tiles.Count) the same in both games"
exit [int]($bad -gt 0)
