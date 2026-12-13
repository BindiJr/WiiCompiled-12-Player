# Capture-Countdown.ps1: pictures of the race-start countdown (3, 2, 1, GO) at every screen count, for checking
# where the numbers sit in each player's screen (doc 40 B16, docs/8-player/99-countdown-placement.md).
#
# Each layout is one headless boot race on Luigi Circuit with the opening pan skipped; the drawn frame is saved after
# the race steps in -Steps (MKW_CAPTURE_STEPS, runtime/src/frame_capture.cpp). One game at a time, each in a test slot.
#
#   .\Launcher\Capture-Countdown.ps1 -ExeDir "$env:LOCALAPPDATA\Programs\WiiCompiled\MyTest" -OutDir D:\caps
#   .\Launcher\Capture-Countdown.ps1 -ExeDir ... -OutDir D:\caps -Only p8,p12 -Steps 100,160,220,280
param(
    [Parameter(Mandatory = $true)][string]$ExeDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [string[]]$Only = @(),
    [int[]]$Steps = @(60, 120, 180, 240, 300),
    [int]$TimeoutSeconds = 150
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')
$base = @{ MKW_TEST_SKIP_INTRO = '1'; MKW_FRAMERATE = '60'; MKW_RACE_DETERMINISTIC = '1'; MKW_TEST_END_RACE = '30' }
$pads = @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1' }
$four = @('--headless', '--race-players=4', '--race-cpu', '--race=0x08')
function Players([int]$n) { @('--headless', "--race-players=$n", '--race-cpu', '--race=0x08') }
$battle = @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_BATTLE = '1'; MKW_BOOT_SECTION = '2B'; MKW_TEST_MENU_PLAYERS = '8' }
$battleArgs = @('--headless', '--race-players=4', '--race-cpu', '--race-battle=balloon')
# name, what it shows, environment, arguments
$layouts = @(
    @{ Name = 'p1';   Env = @{};                                Args = (Players 1) }   # the game's own layouts
    @{ Name = 'p2';   Env = @{ MKW_BOOT_SECTION = '21' };       Args = (Players 2) }
    @{ Name = 'p2v';  Env = @{ MKW_BOOT_SECTION = '21'; MKW_TWO_PLAYER_VERTICAL = '1' }; Args = (Players 2) }
    @{ Name = 'p3';   Env = @{ MKW_BOOT_SECTION = '22' };       Args = (Players 3) }
    @{ Name = 'p4';   Env = @{ MKW_BOOT_SECTION = '23' };       Args = $four }
    @{ Name = 'p5';   Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '5' };  Args = $four }   # 3x2, one TV screen
    @{ Name = 'p6';   Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '6' };  Args = $four }   # 3x2
    @{ Name = 'p7';   Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '7' };  Args = $four }   # 4x2, one TV screen
    @{ Name = 'p8';   Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '8' };  Args = $four }   # 4x2
    @{ Name = 'p9';   Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '9' };  Args = $four }   # 3x3
    @{ Name = 'p10';  Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '10' }; Args = $four }   # 4x3, two TV screens
    @{ Name = 'p11';  Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '11' }; Args = $four }   # 4x3, one TV screen
    @{ Name = 'p12';  Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '12' }; Args = $four }   # 4x3
    @{ Name = 'p8dual';  Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '8'; MKW_DUAL_DISPLAY = '1' };  Args = $four }   # 2x2 a display
    @{ Name = 'p12dual'; Env = $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '12'; MKW_DUAL_DISPLAY = '1' }; Args = $four }   # 3x2 a display
    # Balloon Battle at 8, on one display and on two (the minimap's per-display highlight, doc 99); as the check set's B8.
    @{ Name = 'b8';      Env = $pads + $battle; Args = $battleArgs }
    @{ Name = 'b8dual';  Env = $pads + $battle + @{ MKW_DUAL_DISPLAY = '1' }; Args = $battleArgs }
)
if ($Only.Count -gt 0) { $layouts = @($layouts | Where-Object { $Only -contains $_.Name }) }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$last = 'step-{0:D6}.bmp' -f [int]($Steps | Measure-Object -Maximum).Maximum
$failed = 0
foreach ($l in $layouts) {
    $dir = Join-Path $OutDir $l.Name
    if (Test-Path $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    New-Item -ItemType Directory -Force $dir | Out-Null
    $slot = Enter-TestSlot -Kind PassFail
    try {
        $copy = New-TestCopy -ExeDir $ExeDir -Name "countdown-$($l.Name)"
        $gameEnv = $base + $l.Env + @{ MKW_CAPTURE_STEPS = ($Steps -join ','); MKW_CAPTURE_DIR = $dir }
        $proc = Start-TestGame -Dir $copy -Arguments $l.Args -Env $gameEnv
        $t0 = Get-Date
        while (-not $proc.HasExited -and -not (Test-Path (Join-Path $dir $last)) -and ((Get-Date) - $t0).TotalSeconds -lt $TimeoutSeconds) { Start-Sleep -Milliseconds 500 }
        Start-Sleep -Seconds 1
        Stop-TestGame $proc
        Remove-TestCopyFiles $copy
    } finally { Exit-TestSlot $slot }
    $n = @(Get-ChildItem $dir -Filter 'step-*.bmp' | Where-Object { $_.Name -notmatch '-mirror' }).Count   # two displays also save step-N-mirror.bmp
    if ($n -eq $Steps.Count) { "PASS $($l.Name): $n pictures" } else { "FAIL $($l.Name): $n of $($Steps.Count) pictures"; $failed++ }
}
if ($failed) { exit 1 }
exit 0
