# Quick-Fix.ps1: a fix during an event or a playtest, fast. The usual merge runs about an hour of checks; this one
# builds, plays one 12-player race by itself, and puts the build in MergePlay, keeping the one it replaces.
#
#   .\Launcher\Quick-Fix.ps1 -Branch w/my-fix             # merge, build, one race, MergePlay
#   .\Launcher\Quick-Fix.ps1 -Branch w/my-fix -Check B8   # another case, when the fix is in another mode
#   .\Launcher\Quick-Fix.ps1 -Branch w/my-fix -Full       # when the fix adds or removes a hook
#   .\Launcher\Quick-Fix.ps1 -Undo                        # MergePlay back to the build before the last quick fix
#
# The skipped tests are owed, not dropped: every quick fix is a line in <workspace>\quick-fixes-owed.txt until the
# conductor has run the usual checks on it (and replaced it with a proper fix where it was a stopgap).
# Settings, saves and stats (MergePlay\UserData) are never touched, by a fix or by -Undo.
param(
    [string]$Branch = '',
    [string]$Check = 'M12',
    [switch]$Full,
    [switch]$Undo
)
$ErrorActionPreference = 'Stop'
$play = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay'
$prev = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlayPrevious'
$owed = 'D:\mariokart_8_player\quick-fixes-owed.txt'
$start = Get-Date

function Test-Playing {
    [bool](Get-Process WiiCompiled* -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($play + '\', 'OrdinalIgnoreCase') })
}
# Program files only. No /PURGE: a file only one build has stays, as with every MergePlay update.
function Copy-Program([string]$from, [string]$to) {
    & robocopy $from $to /E /XD (Join-Path $from 'UserData') /R:3 /W:2 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "copying $from to $to failed (robocopy $LASTEXITCODE)" }
}

if ($Undo) {
    if (-not (Test-Path (Join-Path $prev 'WiiCompiled.exe'))) { 'RESULT: nothing to undo, no previous build is kept'; exit 1 }
    if (Test-Playing) { 'RESULT: close the game first, then run this again'; exit 1 }
    Copy-Program $prev $play
    'RESULT: MergePlay is back on the build before the last quick fix (the code on main is unchanged)'
    exit 0
}

if (-not $Branch) { 'RESULT: name the branch with -Branch, or use -Undo'; exit 1 }
if (Test-Playing) { 'Note: the game is open. The build and the race run now; MergePlay is updated once it is closed.' }
$tip = (git -C (Join-Path $PSScriptRoot '..') rev-parse --short "$Branch^{commit}")
if ($LASTEXITCODE -ne 0) { "RESULT: unknown branch $Branch"; exit 1 }

$merge = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot 'Merge-Branch.ps1'),
    '-Branch', $Branch, '-Message', "Quick fix: $Branch", '-Checks', $Check, '-Local', '-NoPlatformTests', '-NoMergePlay')
if ($Full) { $merge += '-Full' }
$ErrorActionPreference = 'Continue'
& powershell @merge
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($code -ne 0) { 'RESULT: the quick fix did not pass; MergePlay is unchanged'; exit 1 }

while (Test-Playing) { Start-Sleep 5 }
Copy-Program $play $prev
Copy-Program 'D:\mariokart_8_player\mkw-playtest-out' $play
"$(Get-Date -Format 'yyyy-MM-dd HH:mm')  $Branch $tip  only $Check ran; still owed: the usual checks and Test-Platform" | Add-Content -LiteralPath $owed -Encoding UTF8
"RESULT: quick fix $Branch is in MergePlay after $([int]((Get-Date) - $start).TotalMinutes) min ($Check passed). -Undo goes back. Owed tests: $owed"
