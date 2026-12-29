# Pre-playtest check: headless 8-player cases on one build, PASS/FAIL per case.
#
#   .\Launcher\Pre-Playtest-Check.ps1 -ExeDir "$env:LOCALAPPDATA\Programs\WiiCompiled\MergePlay"
#   .\Launcher\Pre-Playtest-Check.ps1 -ExeDir ... -Only M8,B8     # some cases only
#   .\Launcher\Pre-Playtest-Check.ps1 -ExeDir ... -Quick          # M8, B8, C8: about 3 minutes, for
#                                                               # day-to-day work; the full set before a playtest
#   .\Launcher\Pre-Playtest-Check.ps1 -ExeDir ... -Parallel 2     # two cases at once: about half the time
#   .\Launcher\Pre-Playtest-Check.ps1 -ExeDir ... -Switch MKW_X=1 # a playtest switch for every case
#
# Each case runs in its own fresh copy of -ExeDir under %LOCALAPPDATA%\Programs\WiiCompiled\TestRuns (Test-Slot.ps1
# New-TestCopy): the build's files, clean settings (only the disc folder from -ExeDir's Config.toml; -KeepSettings
# for the whole file), its NAND, and a warm shader cache from -ShaderCacheFrom (default MergePlay, only read). The
# game gets a clean environment: every MKW_* / AURORA_* variable of the shell is dropped, then the case's own and
# -Switch's are set. After the case the copy keeps only UserData\Logs (4 days).
# MKW_CHECK_SWITCHES in the shell (NAME=VALUE,...) is the one variable read here: its switches go to every case like
# -Switch's (which win). Runners that can only set the environment (the second PC's run-check.ps1, through
# Remote-Check's job) hand switches over that way.
# Each case boots the game headless with test switches, waits for "test: ending the race" (or a timeout),
# stops the game and reads that run's console.log:
#   - "race screens 4 -> N" with the case's N
#   - "test: ending the race"
#   - none of "unmapped guest touch", "guest NULL pointer dereference", "Runtime error", any "ERROR" line (the guest heap check's included) or
#     an audio guard overrun, and no crash* file in the run's log folder
# Each case takes a pass/fail test slot (Test-Slot.ps1): at most 2 pass/fail games machine-wide, none while a timing
# run holds or waits for the PC or a WiiCompiled.exe runs that was not started through the slots (someone playing).
# Problem reports that a crash put on the desktop are removed when their report.txt names the case copy's exe
# (only those); the run's log folder keeps the crash files.
# Cases come from docs/8-player/38-race-screen-table.md section 4. Never forces a boot section that does not
# match the racer count (team VS 0x27 with 1 racer crashes for test reasons only).
# Exit code: 0 when every case passes, 1 otherwise. About 1 minute per case (half that with -Parallel 2).
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$ExeDir,
    [string[]]$Only = @(),
    # M8, B8 and C8 only (8-screen VS, balloon battle, Coin Runners)
    [switch]$Quick,
    # seconds after GO before MKW_TEST_END_RACE ends the race
    [int]$EndRaceAfter = 30,
    # per-case limit, boot to end of race
    [int]$CaseTimeout = 180,
    # cases at once (1 or 2; each takes a pass/fail test slot)
    [ValidateRange(1, 2)][int]$Parallel = 1,
    # playtest switches for every case, NAME=VALUE (override the case's own)
    [string[]]$Switch = @(),
    # the race course for every race case (internal id, e.g. 0x04 Toad's Factory; replaces the case's own --race=)
    [string]$Course = '',
    # copy the whole Config.toml of -ExeDir (the user's resolution, MSAA, lighting) instead of clean settings
    [switch]$KeepSettings,
    # a warm folder whose UserData\Cache\dawn_cache.db seeds each copy; '' for a cold cache
    [string]$ShaderCacheFrom = (Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\MergePlay'),
    # writes each case's result (name, ok, seconds, log, why) here as JSON
    [string]$ResultFile = '',
    # MKW_TEST_FAST: the game's retraces this many times as often (pass/fail only; 1 = real time, the default).
    # Off by default: 8- and 12-screen races already run below 60 fps headless, so it saved little (M8 62 -> 45 s,
    # M12 43 -> 46 s on Mark, Dec 10, 2026) and B8 took 183 s instead of 45 s (doc 40, T6).
    [ValidateRange(1, 16)][int]$Fast = 1,
    # Copies render small and plain: a 1280x720 window, resolution x1, MSAA off, per-pixel lighting off. Off by default:
    # it saved no time on Mark (doc 40, T6), and the default settings keep MSAA and lighting covered.
    [switch]$SmallRender
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
. (Join-Path $PSScriptRoot 'Test-Slot.ps1')

$exe = Join-Path $ExeDir 'WiiCompiled.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "No WiiCompiled.exe in $ExeDir" }
$exe = (Resolve-Path -LiteralPath $exe).Path
if ($exe -match '\\native-build\\') { throw 'Copy the build to a test folder; never run from native-build.' }
$switches = ConvertTo-SwitchTable (@($env:MKW_CHECK_SWITCHES) + @($Switch))
# MKW_CHECK_COURSE=<id> as a switch is the same as -Course (it reaches the second PC through MKW_CHECK_SWITCHES)
# MKW_CHECK_WINDOW=WxH as a switch: the copies' window size (it reaches the second PC through MKW_CHECK_SWITCHES)
$checkWindow = $null
if ($switches.ContainsKey('MKW_CHECK_WINDOW')) {
    $checkWindow = $switches['MKW_CHECK_WINDOW'] -split 'x'
    $switches.Remove('MKW_CHECK_WINDOW')
}
# MKW_CHECK_SHOWN=1 and MKW_CHECK_SCREEN_ON=<patterns> (switches for this script, not the game): see Start-Case
# and Save-ScreenPictures.
$checkShown = $switches['MKW_CHECK_SHOWN'] -eq '1'
$screenOn = "$($switches['MKW_CHECK_SCREEN_ON'])"
# MKW_CHECK_SCREEN_BURST=<count>,<ms>: instead of one picture 1 s after each pattern, <count> pictures <ms> apart from
# the moment it shows (a frame strip: screen-<case>-<n>-<k>.png).
$screenBurst = @("$($switches['MKW_CHECK_SCREEN_BURST'])" -split ',' | Where-Object { $_ } | ForEach-Object { [int]$_ })
$switches.Remove('MKW_CHECK_SHOWN')
$switches.Remove('MKW_CHECK_SCREEN_ON')
$switches.Remove('MKW_CHECK_SCREEN_BURST')
# MKW_CHECK_RECORD=<seconds> (with MKW_CHECK_SHOWN=1): a video of the game's window, from the moment it has one, by
# ffmpeg's gdigrab (about 21 fps at 1920x1080 on Mark) (MKW_CHECK_FFMPEG, default C:\mkw\toolkit\ffmpeg\ffmpeg.exe), as record-<case>.mp4 in
# MKW_CAPTURE_DIR (else the case's folder). No sound.
$recordSeconds = [int]"0$($switches['MKW_CHECK_RECORD'])"
$ffmpeg = if ($switches['MKW_CHECK_FFMPEG']) { $switches['MKW_CHECK_FFMPEG'] } else { 'C:\mkw\toolkit\ffmpeg\ffmpeg.exe' }
$switches.Remove('MKW_CHECK_RECORD')
# MKW_CHECK_MENU_LINGER=<seconds> (default 3): how long a menu case (Until) stays on its page after its line, e.g. to
# record the page in motion.
$menuLinger = if ($switches['MKW_CHECK_MENU_LINGER']) { [int]$switches['MKW_CHECK_MENU_LINGER'] } else { 3 }
$switches.Remove('MKW_CHECK_MENU_LINGER')
$switches.Remove('MKW_CHECK_FFMPEG')
if ($switches.ContainsKey('MKW_CHECK_COURSE')) {
    if (-not $Course) { $Course = $switches['MKW_CHECK_COURSE'] }
    $switches.Remove('MKW_CHECK_COURSE')
}

# MKW_GUEST_HEAP_CHECK: the race heap is walked every 300 race steps and at race exit (heap_check.part.h); a
# write past a grown manager's block shows as a "heap-check: ERROR" line (docs/8-player/44-technical-audit.md A1).
# MKW_TEST_SKIP_INTRO (boot_race.cpp): the course's opening pan (~3 s) and, in races from the menus, the course
# flyover (~16 s) are skipped the way the game skips them; the countdown and the race are unchanged.
$race = @{ MKW_EIGHT_VIEW = '1'; MKW_TEST_END_RACE = "$EndRaceAfter"; MKW_GUEST_HEAP_CHECK = '300'; MKW_TEST_SKIP_INTRO = '1' }
# Most cases only check that the screens and HUD come up, the setup lines appear and the race ends cleanly: 10 s of
# race does that ($short). M8 (the long VS race, also a heap-check net) and C8M (samples the coin piles over time) keep
# -EndRaceAfter. Boot, load and countdown take about 12 s whatever the race length.
$short = $race.Clone(); $short['MKW_TEST_END_RACE'] = "$([Math]::Min($EndRaceAfter, 10))"
# As the real game: no CPU gets a screen in a 2-4 player race (MKW_EIGHT_VIEW=1, above, is a test switch only).
$real = $short.Clone(); $real['MKW_EIGHT_VIEW'] = '0'
$pads = @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1' }
# 0x2B is the real battle section (the menus use it for 5-8 players too); without it the boot races the battle in
# the 1-player VS section 0x20 (VS HUD, no battle end). Builds before #7 (docs/8-player/24-battle-mode.md gap 1) fail
# B6/B8 with an unmapped guest touch at 0x524D434D: racers 5-8's end-of-battle point lookup.
$battle = @{ MKW_EIGHT_VIEW_BATTLE = '1'; MKW_BOOT_SECTION = '2B' }
$raceArgs = @('--headless', '--race-players=4', '--race-cpu')
$battleArgs = $raceArgs + '--race-battle=balloon'
# Port 1's presses through the menus (pad reads, ~60 a second; each press lasts 6 reads).
$ev = @(); $t = 1500; $ev += "${t}:A"
foreach ($k in 0..3) { $t += 250; $ev += "${t}:A" }
$t += 300; $ev += "${t}:A"; $t += 200; $ev += "${t}:A"
foreach ($p in 0..2) { $t += 800; $ev += "${t}:A"; $t += 100; $ev += "${t}:A" }
$t += 900; foreach ($k in 0..7) { $ev += "${t}:A"; $t += 150 }
$soloScript = $ev -join ','

# Screens = the N in "race screens 4 -> N"; Expect / Forbid = extra log lines (regex).
$playersDir = Join-Path $env:TEMP 'mkw-check-players'
$tags12 = "tags`t1`n"
$n12 = @('Alex', 'WWWWWWWWWW', 'Jordan', 'Riley', '', 'DJ Max', 'Mmmmmmmmmm', 'Sam', 'xXSpeedXx', 'Casey', 'Quinn', 'Toni')
# (Player 12 last raced as a normal character, and has a Mii from before: their name keeps it.)
foreach ($k in 0..11) { if ($n12[$k]) { $tags12 += "tag`t$($n12[$k])`t$(if ($k -eq 11) { "3`t0`t1`t4" } else { "-1`t0`t1`t-1" })`npad`tplayer $($k + 1)`t$($n12[$k])`n" } }
# The same with everyone named, for the cup's pages with VR (SCORE12).
$tagsScore = "tags`t1`n"
$k = 0
foreach ($n in 'Alex', 'Morgan', 'Jordan', 'Riley', 'Bailey', 'DJ Max', 'Taylor', 'Sam', 'Casey', 'Quinn', '', 'Toni') { ++$k; if ($n) { $tagsScore += "tag`t$n`t-1`t0`t1`t-1`npad`tplayer $k`t$n`n" } }
$cases = @(
    @{ Name = 'M8';   Env = $race + $pads + @{ MKW_BOOT_SECTION = '23' }; Args = $raceArgs; Screens = 8 }
    # No CPU with a player's character (eight_view_cpu_picks.cpp): M8 with a clash planted at race setup (the first CPU
    # given player 5's character); the race-setup check has to pick again. Not in -Quick.
    @{ Name = 'CPUPICK'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '8'; MKW_TEST_CPU_CLASH = '1' }; Args = $raceArgs; Screens = 8
       Expect = @('cpu picks: test: racer 9 given player 5', 'cpu picks: CPU has a player''s character',
                  'cpu picks: clashes swapped at race setup', 'cpu picks: race setup: no CPU has a character of players 1-8') }
    # 12 screens in a 4x3 grid (MKW_TWELVE_VIEW, docs/8-player/66 section 7): players 5-8 on CPU-driven pads as in M8,
    # screens 9-12 follow the next four CPUs. First 12-player milestone; not in -Quick.
    # 9-11 players (a 9-12 pick, MKW_TEST_MENU_PLAYERS=N): players 5-N on CPU-driven pads, 3x3 for 9, 4x3 with 2 / 1
    # TV screens for 10 / 11 (docs/8-player/66 section 10).
    @{ Name = 'M9';   Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '9' }; Args = $raceArgs; Screens = 9
       Expect = @('pads: racer 9 \(screen 9\) driven by extra pad 5') }
    @{ Name = 'M10';  Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '10' }; Args = $raceArgs; Screens = 12
       Expect = @('screens 11-12 are TV screens', 'pads: racer 10 \(screen 10\) driven by extra pad 6') }
    @{ Name = 'M11';  Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '11' }; Args = $raceArgs; Screens = 12
       Expect = @('screens 12-12 are TV screens', 'pads: racer 11 \(screen 11\) driven by extra pad 7') }
    @{ Name = 'M12';  Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TWELVE_VIEW = '1' }; Args = $raceArgs; Screens = 12
       Expect = @('twelve-screen: cameras 9-12 built for racers', 'culling screens 5-12 from cameras 5-12',
                  'pads: racer 12 \(screen 12\) driven by extra pad 8') }
    # Thunderclouds (the user, Dec 27): in VS whoever is bumped takes it; in Team VS a rival, never a teammate.
    @{ Name = 'CLOUD12'; Env = $short + @{ MKW_BOOT_SECTION = '23'; MKW_TWELVE_VIEW = '1'; MKW_TEST_CLOUD = '2' }; Args = $raceArgs; Screens = 12; Timeout = 300; Until = 'cloud test: done'
       Expect = @('cloud \d+: racer \d+ .team 2. has it', 'passed from racer \d+ .team 2. to racer \d+ .team 2., bumped'); Forbid = @('keeps it') }
    @{ Name = 'CLOUDTEAM12'; Env = $short + @{ MKW_BOOT_SECTION = '27'; MKW_TWELVE_VIEW = '1'; MKW_TEST_CLOUD = '2' }; Args = $raceArgs; Screens = 12; Timeout = 300; Until = 'cloud test: done'
       Expect = @('passed from racer \d+ .team 0. to racer \d+ .team 1.|passed from racer \d+ .team 1. to racer \d+ .team 0.', 'team 0. keeps it, bumped by racer \d+ .team 0.|team 1. keeps it, bumped by racer \d+ .team 1.'); Forbid = @('team 0. to racer \d+ .team 0.', 'team 1. to racer \d+ .team 1.') }
    # The in-race reconnect window for players 5-12 (Dec 11, 2026): a 12-player race whose players 5-12 are on pads, not
    # CPU-driven (MKW_EIGHT_VIEW_PADS_CPU makes the race leave their pads alone, so a drop can't show there). The dropped
    # pad (MKW_TEST_PAD_DROP=3,P; P = 5-12, default 9 here) reads as there until 3 s after GO, then gone for 8 s; the
    # others have no pad, so their racers are CPUs. Pictures with MKW_CAPTURE_FRAMES / MKW_CAPTURE_DIR.
    @{ Name = 'DROP12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '20'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_PAD_DROP = '3,9' }
       Args = $raceArgs; Screens = 12
       Expect = @('test: pad \d+ unplugged for 8 s', "pads: racer \d+'s pad disconnected", "pads: racer \d+'s pad is back") }
    # A lost controller comes back in a race (race_reconnect.part.h): two gone at once (players 2 and 9 of 12), each window
    # stays until that player's own A (player 5's and player 9's do nothing for player 2), one 3-2-1 after the last.
    # (The paused course music goes on at GO: it must not end there.)
    @{ Name = 'BACK12'; CapSub = 'back12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_PADS = '1800:2:OFF,1800:9:OFF,2000:5:A,2100:9:ON,2160:9:A,2220:2:ON,2300:5:A,2400:2:A,2700:9:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'race: GO'
       Expect = @('controller slot 2 not fine', "racer 9's pad is there again", 'controller slot 2 fine again', "racer 9's pad is back", 'every controller is back; counting', 'race: GO') ; Forbid = @('starts over after the window', 'music \d+ gone, was paused') }
    # The same with player 9 gone again during the count: the window again, then the count from 3.
    @{ Name = 'BACKAGAIN12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_PADS = '1800:9:OFF,2000:9:ON,2100:9:A,2340:9:OFF,2540:9:ON,2640:9:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'race: GO'
       Expect = @('starts over after the window', 'race: GO'); Forbid = @('music \d+ gone, was paused') }
    # Player 2 lost while player 9's window is up, and there again before their own could open: they are still waited for
    # (player 9's and player 5's A do nothing for them), and the count starts only after their own A.
    @{ Name = 'BACKGAP12'; CapSub = 'backgap12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_PADS = '1800:9:OFF,1900:2:OFF,1960:2:ON,2020:9:ON,2080:9:A,2400:5:A,2460:9:A,2700:2:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'race: GO'
       Expect = @("(?s)player 2's controller is lost.*player 2's controller is there again.*racer 9's pad is back.*reconnect screen: player 2's.*player 2 is back.*counting.*race: GO"); Forbid = @('music \d+ gone, was paused', 'starts over after the window', '(?s)counting.*player 2 is back', '(?s)(controller slot 2 not fine.*){3}') }
    # Three players and no CPUs, from our own pages (the game's own three screens and a TV): the count too.
    @{ Name = 'BACK3'; CapSub = 'back3'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '3'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_VS_RULES = '30'
                                                                  MKW_TEST_PADS = '1800:2:OFF,2000:2:ON,2100:2:A' }
       Args = @('--headless', '--race-players=3', '--race=0x08'); Screens = 4; Timeout = 400; Until = 'race: GO'
       Expect = @('front end: rules: mode 0, 3 players, CPUs off', 'controller slot 2 not fine', 'every controller is back; counting', 'race: GO'); Forbid = @('music \d+ gone, was paused') }
    # Player 9 of 11's controller stays away; a twelfth controller, nobody's, takes their place with its A.
    @{ Name = 'BACKSPARE11'; CapSub = 'backspare11'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '11'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_PADS = '1800:9:OFF,2000:5:A,2100:12:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'race: GO'
       Expect = @("racer 9's pad disconnected", "racer 9's pad is back", 'race: GO'); Forbid = @('music \d+ gone, was paused') }
    # A battle with 12 players on two TVs.
    @{ Name = 'BACKBATTLE12'; CapSub = 'backbattle12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_DISPLAYS = '2'
                                                                  MKW_TEST_PADS = '1900:9:OFF,2050:9:ON,2150:9:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'race: GO'
       Expect = @("racer 9's pad is back", 'every controller is back; counting', 'race: GO'); Forbid = @('music \d+ gone, was paused') }
    # Ghost Valley 2 with 12 players: every player's Boos start on their own screen (screens 9-12's were never
    # shown: the start was handled for screens 5-8 only, Dec 11, 2026).
    @{ Name = 'GV12'; Env = $race + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '12' }; Args = $raceArgs + '--race=0x19'; Screens = 12
       Expect = @('Boos: a Boo started on screen 9 ', 'Boos: a Boo started on screen 12 ') }
    @{ Name = 'M6TV'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '5' }; Args = $raceArgs; Screens = 6
       Expect = @('six-screen: .*TV screens') }
    @{ Name = 'M8TV'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '23'; MKW_TEST_MENU_PLAYERS = '7' }; Args = $raceArgs; Screens = 8 }
    @{ Name = 'M2';   Env = $short + @{ MKW_BOOT_SECTION = '21' }; Args = @('--headless', '--race-players=2', '--race-cpu'); Screens = 4 }
    @{ Name = 'M3';   Env = $short + @{ MKW_BOOT_SECTION = '23' }; Args = @('--headless', '--race-players=3', '--race-cpu'); Screens = 8 }
    @{ Name = 'B6';   Env = $short + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '5' }; Args = $battleArgs; Screens = 6 
       Expect = @('battle end: racer \d+ placed beside') }
    # A 9-12 player pick in battle: 12 screens since Dec 11, 2026. It runs to time-up, and racers 9-12 get an
    # end-of-battle point (racer 9 had none and the battle crashed at time-up).
    @{ Name = 'B12';  Env = $race + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '12' }; Args = $battleArgs; Screens = 12
       Expect = @('battle end: racer 12 placed beside') }
    # The old cap, kept as a kill switch (MKW_TWELVE_BATTLE=0): 8 screens, players 9-12 sit out.
    @{ Name = 'B12CAP'; Env = $short + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '12'; MKW_TWELVE_BATTLE = '0' }; Args = $battleArgs; Screens = 8
       Expect = @('twelve: a battle with 12 players has 8 screens') }
    @{ Name = 'B8';   Env = $short + $pads + $battle; Args = $battleArgs; Screens = 8
       Expect = @('battle end: racer \d+ placed beside') }
    # Coin Runners, 8 screens (the coin manager capped to 4 screens; build #13 ran out of heap while the race
    # loaded). Any extra per-screen coin stacks must be made once per race, not once per coin.
    @{ Name = 'C8';   Env = $short + $pads + $battle; Args = $raceArgs + '--race-battle=coin'; Screens = 8
       Expect = @('coin manager: per-screen 2D coin stacks for 4 screens', 'battle end: racer \d+ placed beside')
       Forbid = @('coin stacks: .*made(?s:.*)coin stacks: .*made') }
    # Coin Runners with 12 players at 12 screens: screens 5-12 each get a coin stack (it stopped at 8).
    # M17 (doc 24): 12-player team Coin Runners for 90 s on arena 0x20 (Delfino Pier); add MKW_EXP_GIVE=6 for Bob-ombs.
    @{ Name = 'C12LONG'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '90'; $e }) + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '12' }
       Args = $raceArgs + '--race-battle=coin' + '--race=0x20'; Screens = 12; Timeout = 400
       Expect = @('coin stacks: 8 made for screens 5-12') }
    @{ Name = 'C12';  Env = $race + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '12' }; Args = $raceArgs + '--race-battle=coin'; Screens = 12
       Expect = @('coin stacks: 8 made for screens 5-12', 'battle end: racer 12 placed beside') }
    # Coin Runners at 6 screens (5 players + the TV screen) and with 9 players (12 screens, 3 of them TV screens): for
    # the battle HUD pictures (doc 73's rule at every grid; Dec 11, 2026).
    @{ Name = 'C6';   Env = $short + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '5' }; Args = $raceArgs + '--race-battle=coin'; Screens = 6 }
    @{ Name = 'C9';   Env = $short + $pads + $battle + @{ MKW_TEST_MENU_PLAYERS = '9' }; Args = $raceArgs + '--race-battle=coin'; Screens = 9 }
    # Coin Runners, 8 screens: every screen x racer coin-pile cell against the base game's rule (a pile shows on every
    # screen but its owner's while the racer holds coins). Launcher/Test-CoinMatrix.ps1 reads the run's log. Not in -Quick.
    @{ Name = 'C8M';  Env = $race + $pads + $battle + @{ MKW_EIGHT_VIEW_COINMATRIX = '1' }; Args = $raceArgs + '--race-battle=coin'
       Screens = 8; CoinMatrix = $true }
    # Solo testing through the menus (8 players, VS, Luigi Circuit): port 1 scripted with MKW_EXP_PAD1_SCRIPT
    # (MKW_TEST_PADS would turn solo testing off); the stand-ins join and pick by themselves.
    @{ Name = 'SOLO'; Env = $short + @{ MKW_BOOT_SECTION = '54'; MKW_TEST_MENU_PLAYERS = '8'; MKW_SOLO_TESTING = '1'
                                       MKW_EXP_PAD1_SCRIPT = $soloScript }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 330
       Expect = @('menu: solo testing: player 8 joins', 'players 5-8 have picked their drift',
                  'picks: racers 5-8 get players 5-8''s picks', 'assigned scr[\s\S]{0,300}?eens 4-7 to spectated' <# another thread's line can land inside it #>,
                  'cpu picks: race setup: no CPU has a character of players 1-8') }
    # The same through the menus as a 12-player game: players 9-12 join on the connect page (solo testing's
    # stand-ins), pick with players 1-8 on the shared pages (M13; MKW_TWELVE_PICK_ROUND=1 for the old round of their
    # own), and drive racers 9-12 with those picks on pads 9-12 (docs/8-player/66 section 10).
    # SOLO12 in team VS, on the menu boot (MKW_MENU_RULES mode=teams: Team Race on the Solo / Team Race page; the team
    # page confirmed with A): all 12 pick on the shared pages, then the team page. Its timed script put the DOWN on
    # Battle on a slow boot.
    # M18: a 9-player team race (players 5-9 on the shared pages, CPUs for racers 10-12): Check Teams lists all nine.
    @{ Name = 'TEAM9'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '9' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 9; Timeout = 400
       Expect = @('\[menu-boot\] page 114: A \(Team Race\)', 'menu: team confirmation rows lit for players 1-9') }
    # M16: players 5-12 pick their teams (MKW_TEST_TEAM_PICKS, from player 5: blue blue red blue red red blue red; 1 is
    # blue) and the race's own copy keeps them. Players 1-4 start red blue red blue, so each team has 6 and the cap of 6
    # a team moves nobody (Dec 13: '11011011' put 8 on blue and the cap moved players 11-12 to red, as designed).
    @{ Name = 'TEAMPICK12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_TEAM_PICKS = '11010010' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('menu: player 5 picks team blue', 'menu: player 11 picks team blue', 'menu: player 12 picks team red',
                  'race teams \(racers 1-12, the race''s copy\): \d \d \d \d 1 1 0 1 0 0 1 0 ') }
    @{ Name = 'BATTLEPICK12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mode=battle'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_TEAM_PICKS = '11010010' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('menu: player 5 picks team blue', 'menu: player 11 picks team blue',
                  'race teams \(racers 1-12, the race''s copy\): \d \d \d \d 1 1 0 1 0 0 1 0 ') }
    # L7: player 7 drives the shared pages: the menu boot's presses on VS / Battle, Solo / Team, Cups and Courses come
    # from player 7's controller (MKW_TEST_SHARED_PLAYER), not port 1; the cursor reads player 7's holder; the race starts.
    @{ Name = 'SHARED7'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_SHARED_PLAYER = '7' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('menu: shared page 128: player 7 drives the cursor', 'menu: shared page 114: player 7 drives the cursor',
                  'menu: shared page 110: player 7 drives the cursor', 'menu: shared page 111: player 7 drives the cursor', 'menu-boot\] course picked') }
    # L7, the same for player 3 (the game's own port 3 holder).
    @{ Name = 'SHARED3'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_SHARED_PLAYER = '3' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('menu: shared page 128: player 3 drives the cursor', 'menu: shared page 110: player 3 drives the cursor',
                  'menu: shared page 111: player 3 drives the cursor', 'menu-boot\] course picked') }
    # Doc 92 7.12, "How many screens?" with a second display (MKW_TEST_DISPLAYS=2 fakes one): Two Screens goes on to
    # Screen Settings and races on the double-wide canvas; One Screen brings VS / Battle back and races on one display.
    @{ Name = 'SCREENS2'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SCREEN_COUNT = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('screen count: How many screens\? shown', 'screen count: test: A on Two Screens', 'screen settings: players 1-12 on screens',
                  'Dual display canvas on') }
    # Uneven two-display split (doc 91): 8 on display 1 and 4 on display 2 (and the other way), as our own front end's
    # Screens page can choose (MKW_TEST_SCREEN_CHOICE, past the game-side page, which keeps the even halves): each
    # display its own grid, 4x2 and 2x2.
    @{ Name = 'SCREENS84'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_TEST_MENU_PLAYERS = '12'; MKW_DUAL_DISPLAY = '1'; MKW_TEST_SCREEN_CHOICE = '111111112222' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('screen settings: test choice from MKW_TEST_SCREEN_CHOICE', 'dual display: 12 screens, uneven: 8 left \(4x2\), 4 right \(2x2\)', 'Dual display canvas on') }
    @{ Name = 'SCREENS48'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_TEST_MENU_PLAYERS = '12'; MKW_DUAL_DISPLAY = '1'; MKW_TEST_SCREEN_CHOICE = '111122222222' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('screen settings: test choice from MKW_TEST_SCREEN_CHOICE', 'dual display: 12 screens, uneven: 4 left \(2x2\), 8 right \(4x2\)', 'Dual display canvas on') }
    @{ Name = 'SCREENS1'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_TEST_MENU_PLAYERS = '8'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SCREEN_COUNT = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 400
       Expect = @('screen count: test: A on One Screen', 'screen count: One Screen; the page is VS / Battle again', 'menu-boot\] course picked')
       Forbid = @('Dual display canvas on', 'screen settings: shown') }
    # Cups (doc 115): two cups with a twist; with it off; a tied team cup night; a 0-0 battle night
    # (everyone level); the rules changed and put back in the middle of a cup; and a messy night in one run: 12 races with
    # quits, people leaving, joining and coming back, every mode, the night ended and a new one, checked at every return
    # (menu_front_end_night_test.part.h; "night: memory" lines have the free memory at each).
    @{ Name = 'CUP8'; CapSub = 'cup8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END_SETS = '202' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: cup 1, race 1 of', 'front end: the night is over'); Forbid = @('DISAGREE', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    # The score on the game's results page, the VR on ours (doc 115 section 13): both pages the same numbers. 12 on one and two
    # TVs, 7 and 5 CPUs in teams, and 2 with a card each, all but player 11 with a name.
    @{ Name = 'SCORE12'; CapSub = 'score12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_RESULTS_PAGES = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-score12.txt'); MKW_FRONT_END_TVS = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END_SETS = '201' }
       Write = @((Join-Path $env:TEMP 'mkw-check-score12.txt'), $tagsScore)
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('results rows: 12 in their own colours', 'results row \d+: counted from', 'the results page and our standings agree .12 of 12 racers', 'the VR counted: \d+ names', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SCORE12TV2'; CapSub = 'score12tv2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_RESULTS_PAGES = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-score12tv2.txt'); MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_DISPLAYS = '2'; MKW_FRONT_END_TVS = '2' }
       Write = @((Join-Path $env:TEMP 'mkw-check-score12tv2.txt'), $tagsScore)
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('results rows: 12 in their own colours', 'results row \d+: counted from', 'the results page and our standings agree .12 of 12 racers', 'the VR counted: \d+ names', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SCORETEAM7'; CapSub = 'scoreteam7'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_RESULTS_PAGES = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-scoreteam7.txt'); MKW_FRONT_END_PLAYERS = '7'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_FRONT_END_MODE = '1' }
       Write = @((Join-Path $env:TEMP 'mkw-check-scoreteam7.txt'), $tagsScore)
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 7; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('results row \d+: counted from', 'the results page and our standings agree .12 of 12 racers', 'the VR counted: \d+ names', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SCORE2'; CapSub = 'score2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_RESULTS_PAGES = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-score2.txt'); MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_FRONT_END_VS_RULES = '30' }
       Write = @((Join-Path $env:TEMP 'mkw-check-score2.txt'), $tagsScore)
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('results row \d+: counted from', 'the results page and our standings agree .2 of 2 racers', 'the VR counted: \d+ names', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    # CPUs in a cup (doc 115 section 12): in the table, in their team's total and on the podium; the cups of the night are the
    # people's. CPUTEAM7: 7 people and 5 CPUs in two teams, on one TV and (CPUTEAM7TV2) two; CPUVS5: 5 people and 7 CPUs.
    @{ Name = 'CPUTEAM7'; CapSub = 'cputeam7'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '7'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_SETS = '201' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 7; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('cup 1, race 1 of 2 .*CPU8:.*CPU12:', 'the teams. totals are their racers', 'podium: .*:CPU \d+/', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CPUTEAM7TV2'; CapSub = 'cputeam7tv2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '7'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_DISPLAYS = '2'; MKW_FRONT_END_TVS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 7; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('cup 1, race 1 of 2 .*CPU8:.*CPU12:', 'the teams. totals are their racers', 'podium: .*:CPU \d+/', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CPUVS5'; CapSub = 'cpuvs5'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '5'; MKW_TEST_FRONT_END_MODE = '0'; MKW_TEST_FRONT_END_SETS = '201' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 5; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('cup 1, race 1 of 2 .*CPU6:.*CPU12:', 'podium: .*:CPU \d+/', 'front end: the night is over'); Forbid = @('DISAGREE', 'WRONG', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CUPOFF8'; CapSub = 'cupoff8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_FRONT_END_TWIST = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: cup 1, race 1 of', 'front end: the night is over'); Forbid = @('text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CUPTIE6'; CapSub = 'cuptie6'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '6'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_SETS = '200' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: cup 1, race 1 of', 'the night ends after cup 2: it is level on cups:( \d+){6}; sudden death', 'front end: start: 6 players, 2 TVs,', 'sudden death .seat.*the night won by \d', 'sudden death is over: 12 players, mode 1, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'BNOITEM8'; CapSub = 'bnoitem8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_FRONT_END_SETS = '200'; MKW_TEST_NIGHT_LEVEL = '255'; MKW_TEST_FRONT_END_BATTLE_RULES = '13'; MKW_TEST_FRONT_END_VS_RULES = '00' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 600; Until = 'front end: test: all \d sets done'
       Expect = @('front end: rules: mode 2, 8 players, CPUs on, CPU level 1, items 3', 'front end: test: the race has CPU level 1, items 3', 'front end: cup 1 won by( \d){8}(\D|$)', 'the night ends after cup \d: it is level on cups:( \d){8}; sudden death', 'front end: rules: mode 0, 8 players, CPUs off, CPU level 1, items 0', 'sudden death is over: 8 players, mode 2, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('text past its box', 'CLICKS MISS', 'TEXT PAST') }
    # Sudden death (doc 115): a night level on cups. Two of 8 (players 3 and 7); three of 12 on two TVs (2, 5 and 11); a team
    # of four; two of 8 with one of them gone since the first cup (no race: the other has won; three cups, as only the second goes by way of Join).
    @{ Name = 'SUDDEN2'; CapSub = 'sudden2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_NIGHT_LEVEL = '68' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: test: all \d sets done'
       Expect = @('level on cups:( [37]){2}; sudden death', 'sudden death: P3 P7 race, 6 sit out', 'front end: start: 2 players, 1 TV,', 'mode 0, 2 players, CPUs off', 'the night won by [37]\D', 'sudden death is over: 8 players, mode 0, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('NOT in their own seat', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SUDDEN3'; CapSub = 'sudden3'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_NIGHT_LEVEL = '1042' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 700; Until = 'front end: test: all \d sets done'
       Expect = @('sudden death: P2 P5 P11 race, 9 sit out', 'front end: start: 3 players, 2 TVs,', 'the night won by (2|5|11)\D', 'sudden death is over: 12 players, mode 0, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('NOT in their own seat', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SUDDENTEAM'; CapSub = 'suddenteam'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_CUP_COINS = '4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: test: all \d sets done'
       Expect = @('level on cups:( \d){4}; sudden death', 'mode 0, 4 players, CPUs off', 'sudden death .seat.*the night won by \d', 'sudden death is over: 8 players, mode 1, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('NOT in their own seat', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'SUDDENLEFT'; CapSub = 'suddenleft'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_NIGHT_LEVEL = '68'; MKW_TEST_LEAVE = '7' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: test: all \d sets done'
       Expect = @('front end: port 7 left', 'the night ends after cup 3: won by 3 .the only leader still here', 'front end: the night is over'); Forbid = @('NOT in their own seat', 'text past its box', 'CLICKS MISS', 'TEXT PAST', 'sudden death: P') }
    @{ Name = 'CUPRULES8'; CapSub = 'cuprules8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_CUP_RULES = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: cup 1, race 1 of', 'step 0: the cup goes on\s', 'step 1: the cup starts over', 'step 2: the cup starts over', 'step 3: the cup goes on, the twist', 'step 4: the cup starts over', 'step 5: the cup goes on, the twist', 'front end: cup 1, race 2 of 2', 'front end: cup 2: .*twist bounty\s', 'front end: the night is over'); Forbid = @('text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'NIGHT10'; CapSub = 'night10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_NIGHT = '1'; MKW_TEST_PADS = '9999999:1:A' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'night: all \d+ returns done'
       Expect = @('night: all 12 returns done, 0 wrong', 'the night.s table: \d+ cups as places, every row lights', 'test pads on ports 1-8: 1 2 9 4 5 6 7 8', 'test pads on ports 1-8: 1 2 9 4 6 7 8 10'); Forbid = @('night: FAIL', 'lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    # Doc 102 phase 0, our own front end (MKW_FRONT_END=1): from our page (section 0x54, the game's pages get no input)
    # the race starts with everything set by us, then back through the results to our page. FE8: 8 on one TV, Quit.
    @{ Name = 'FE12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs', 'front end: page: \d+ ids, no duplicates', 'front end: page: characters \(TV 1\): \d+ texts, text inside its boxes', 'front end: page: courses \(TV 1\): \d+ texts, text inside its boxes', 'Dual display canvas on', 'front end: back on our page',
                  'front end: drift \(M Modern, C Classic\): [MC]( [MC]){11}', 'picks: player 12: character .*drift .* \(shared pages\)',
                  'front end: sound 7 for player 3', 'front end: sound: voice 0 \(character 0x02\) for player 3', 'front end: sound: voice 1', 'front end: sound 8 for player 3 \(pick', 'front end: sound 68 for player 2', 'front end: sound 9 for player 1',
                  'front end: screens: player 1 can.t join TV 2: it has 8', 'front end: screens: TV 1 2 3 4 5, TV 2 1 6 7 8 9 10 11 12',
                  'front end: screens: players 1-12 on TVs 2 1 1 1 1 2 2 2 2 2 2 2', 'dual display: 12 screens, uneven: 4 left \(2x2\), 8 right \(4x2\)', 'front end: page: screens \(TV 1\): \d+ texts, text inside its boxes'); Forbid = @('text past its box', 'NOT all picked') }
    # FE12 with the 3D models (MKW_FRONT_END_MODELS=1): each player's driver, then from the vehicle step the driver on their kart
    # in the game's vehicle-page poses (2 choosing, 3 picked), players 1-12 (the game's 4 model slots and both banks).
    @{ Name = 'FEMODELS12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_MODELS = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs', 'front end: models: 12 textures for 12 players', 'front end: model 1: character', 'front end: model 12: character',
                  'front end: kart 1: vehicle \d+ shown', 'front end: kart 12: vehicle \d+ shown', 'front end: model 4: pose 2', 'front end: model 8: pose 2', 'front end: model 12: pose 2',
                  'front end: model 1: pose 3', 'front end: model 5: pose 3', 'front end: model 9: pose 3', 'front end: model 12: pose 3', 'front end: back on our page') }
    # People joining past the last race's player count, at Join between cups: a 3D model for each on Characters & Vehicles, as
    # after a fresh start (they had flat pictures till the next race). 4 race, 4 more join, then a tied night (players 3 and
    # 7: Sudden death and the night's end show everyone too); 11 race, player 3 leaves and two join.
    @{ Name = 'LATEJOIN8'; CapSub = 'latejoin8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_LEAVE = '28'; MKW_TEST_NIGHT_LEVEL = '68' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 900; Until = 'front end: test: all \d sets done'
       Expect = @('front end: start: 4 players', 'test: player 8 joins, 7 in before', 'page 1: 8 models up', 'front end: start: 8 players', 'page 8: 2 models up', 'sudden death is over: 8 players', 'page 7: 8 models up', 'front end: the night is over'); Forbid = @('no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST') }
    # 10 race, player 5 leaves at Join and the others move down a place: the next race starts (player 9's slot has another driver on
    # a kart by then; it crashed as the race started, Dec 24, 2026) and comes back.
    @{ Name = 'LEAVER10'; CapSub = 'leaver10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_LEAVE = '5' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 600; Until = 'front end: test: return 3: '
       Expect = @('front end: start: 10 players', 'front end: port 5 left', 'page 1: 9 models up', 'player 10 is now player 9', 'front end: start: 9 players', 'front end: test: return 3: .* 9 joined'); Forbid = @('no heaps for own driver models', 'text past its box', 'TEXT PAST') }
    # Hop in, hop out (doc 119): B between two races of a cup of 4 goes to Join. HOP10: player 5 of 10 leaves from the standings,
    # then one joins from Courses with two votes in, one of them taken back. HOP4: 4 to 5 players and back to 4, then a guest who
    # leaves by mistake. HOP8: 8 to 9 and back, Team VS on two TVs.
    @{ Name = 'HOP10'; CapSub = 'hop10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '102'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_LEAVE = 'hop,2:S-5P,3:VDCP+P' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 900; Until = 'front end: test: return 4: '
       Expect = @('player 1.s B on page 6: Join between races .cup 1, 1 of 4 done, 10 in', 'front end: port 5 left', 'nobody new: 9 keep their picks', 'the cup goes on with 9 .0 new', 'player 10 is now player 9', 'front end: start: 9 players', 'B twice at once: the vote is back', 'player 1.s B on page 2: Join between races .cup 1, 2 of 4 done, 9 in', '1 new to pick, 9 are done', 'page 1: 10 models up', 'votes kept: P3\s*\n', 'front end: start: 10 players', 'test: return 4: set 1, 3 of 4 races, page 6, 10 joined'); Forbid = @('WRONG', 'NOT the picks', 'starts over', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    @{ Name = 'HOP4'; CapSub = 'hop4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '102'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_LEAVE = 'hop,2:VC+P,3:C-5P,4:CRPK3+P' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 900; Until = 'front end: test: return 5: '
       Expect = @('Join between races .cup 1, 1 of 4 done, 4 in', '1 new to pick, 4 are done', 'page 1: 5 models up', 'votes kept: P2 P3\s*\n', 'front end: start: 5 players', 'port 5 left', 'nobody new: 4 keep their picks', 'the cup goes on with 4 .0 new', 'front end: start: 4 players', 'left and came back: the same guest', 'player 1 takes player 3 out', 'A on player 3.s box: they are out', 'player 3 is the guest who just left', 'test: return 5: set 1, 0 of 4 races, page 7, 4 joined'); Forbid = @('WRONG', 'NOT the picks', 'starts over', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    @{ Name = 'HOP8'; CapSub = 'hop8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '102'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_LEAVE = 'hop,2:VC+P,3:C-2P'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_DISPLAYS = '2'; MKW_FRONT_END_TVS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 900; Until = 'front end: test: return 4: '
       Expect = @('page 1: 9 models up', 'Join between races .cup 1, 1 of 4 done, 8 in', 'front end: screens .9 players, ', '1 new to pick, 8 are done', 'front end: teams .9 players, ', 'the cup goes on with 9 .1 new', 'front end: start: 9 players, 2 TVs, teams', 'port 2 left', 'the cup goes on with 8 .0 new', 'front end: start: 8 players, 2 TVs, teams', 'test: return 4: set 1, 3 of 4 races'); Forbid = @('WRONG', 'NOT the picks', 'starts over', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    # Ending early (doc 119). EARLY4: someone joins on Join, End cup (once called off), Next cup asks only them to pick, then
    # End cup ends that one, and End the night. EARLYTEAM10: a team's cup, End the night: five level, sudden death. EARLYTIE4: a tie instead.
    @{ Name = 'EARLY4'; CapSub = 'early4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '202'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_LEAVE = 'hop,2:CP+EP0E1,3:P,4:SEP1,5:P' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 900; Until = 'the night is over .cup 2'
       Expect = @('page 7: 5 models up', 'page: question: 2 buttons, every click lands', 'asks: end the cup now', 'front end: goes on', 'cup 1 ends early, after 1 of 4: won by \d', 'podium: section 0x36 from Join', 'podium: section 0x36 -> .*our page', 'cup is over .cup 1', '1 new to pick, 4 are done', 'front end: start: 5 players', 'cup 2 ends early, after 1 of 4: won by \d', 'the night ends after cup 2', 'front end: the night is over'); Forbid = @('WRONG', 'NOT the picks', 'NOT in their own seat', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    @{ Name = 'EARLYTEAM10'; CapSub = 'earlyteam10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '202'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_LEAVE = 'hop,2:CE1,3:PNP1P'; MKW_TEST_FRONT_END_MODE = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 900; Until = 'sudden death is over: 10 players'
       Expect = @('cup 1 ends early, after 1 of 4', 'podium: section 0x37 from Join', 'asks: end the night now .level: sudden death, or a tie', 'the night ends after cup 1: it is level on cups:( \d+){5}; sudden death', 'sudden death:( P\d+){5} race, 5 sit out', 'front end: start: 5 players', 'sudden death is over: 10 players, mode 1'); Forbid = @('WRONG', 'NOT the picks', 'NOT in their own seat', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    @{ Name = 'EARLYTIE4'; CapSub = 'earlytie4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '202'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_LEAVE = 'hop,2:SE1,3:NP2P'; MKW_TEST_FRONT_END_MODE = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 900; Until = 'the night is over .cup 1'
       Expect = @('page: question: 3 buttons, every click lands', 'cup 1 ends early, after 1 of 4', 'podium: section 0x37 from Join', 'the night ends after cup 1: it is level on cups:( \d){2}; a tie', 'front end: the night is over'); Forbid = @('WRONG', 'NOT the picks', 'NOT in their own seat', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    # EARLYLEAVE9: a team cup of 9, players 5-9 leave on Join, End cup: seats 5-8 raced as players, but the ceremony is the four's.
    @{ Name = 'EARLYLEAVE9'; CapSub = 'earlyleave9'; Env = $real + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '202'; MKW_FRONT_END_PLAYERS = '9'; MKW_TEST_LEAVE = 'hop,2:S-9-8-7-6-5E1'; MKW_TEST_FRONT_END_MODE = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 9; Timeout = 900; Until = 'cup is over .cup 1'
       Expect = @('port 5 left', 'cup 1 ends early, after 1 of 4', 'podium: section 0x37 from Join', 'podium: driving .*; 4 local players in the rows', 'cup is over .cup 1'); Forbid = @('WRONG', 'NOT in their own seat', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    # HOPTV8: 8 on two TVs, player 2 alone on TV 1 leaves on Join: nobody is left there, so Go asks everyone for a TV again and
    # the race is split by that. HOPBATTLE6: a battle cup of 6, one joins after the first battle, one leaves after the second.
    @{ Name = 'HOPTV8'; CapSub = 'hoptv8'; Env = $real + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '102'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_LEAVE = 'hop,2:cC-2P'; MKW_TEST_DISPLAYS = '2'; MKW_FRONT_END_TVS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: test: return 3: '
       Expect = @('front end: screens: players 1-8 on TVs 2 1 2 2 2 2 2 2', 'test: player 8.s B: the group stays', 'port 2 left', 'front end: screens .7 players, 4 / 3', 'the cup goes on with 7 .0 new', 'front end: start: 7 players, 2 TVs', 'test: return 3: set 1, 2 of 4 races'); Forbid = @('DISAGREE', 'WRONG', 'NOT the picks', 'starts over', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS') }
    @{ Name = 'HOPBATTLE6'; CapSub = 'hopbattle6'; Env = $real + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '102'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_LEAVE = 'hop,2:VC+P,3:C-3P'; MKW_TEST_FRONT_END_MODE = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 900; Until = 'front end: test: return 5: '
       Expect = @('front end: start: 6 players, 1 TV, teams', 'Join between races .cup 1, 1 of 4 done, 6 in', '1 new to pick, 6 are done', 'front end: start: 7 players, 1 TV, teams', 'port 3 left', 'the cup goes on with 6 .0 new', 'podium: section 0x38', '6 local players in the rows', 'cup is over .cup 1', 'battle vehicles: every player on a standard kart or bike'); Forbid = @('WRONG', 'NOT the picks', 'starts over', 'no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST', 'CLICKS MISS', 'not a standard kart or bike') }
    # The same between two battles.
    @{ Name = 'LEAVERBATTLE10'; CapSub = 'leaverbattle10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_LEAVE = '5'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 600; Until = 'front end: test: return 3: '
       Expect = @('front end: start: 10 players', 'front end: port 5 left', 'page 1: 9 models up', 'player 10 is now player 9', 'front end: start: 9 players', 'front end: rules: mode 2, 9 players', 'front end: test: return 3: .* 9 joined'); Forbid = @('NOT the picks', 'not a standard kart or bike', 'no heaps for own driver models', 'text past its box', 'TEXT PAST') }
    @{ Name = 'LATEJOIN12'; CapSub = 'latejoin12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '11'; MKW_TEST_LEAVE = '3203'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 11; Timeout = 900; Until = 'front end: start: 12 players'
       Expect = @('front end: start: 11 players', 'front end: port 3 left', 'test: player 3 joins, 10 in before', 'test: player 12 joins, 11 in before', 'page 1: 12 models up', 'front end: start: 12 players'); Forbid = @('no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST') }
    @{ Name = 'LATEJOINTV2'; CapSub = 'latejointv2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_DUAL_DISPLAY = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '300'; MKW_FRONT_END_PLAYERS = '11'; MKW_TEST_LEAVE = '3203'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 11; Timeout = 900; Until = 'front end: start: 12 players'
       Expect = @('front end: start: 11 players', 'front end: port 3 left', 'test: player 3 joins, 10 in before', 'test: player 12 joins, 11 in before', 'page 1: 12 models up', 'front end: start: 12 players'); Forbid = @('no heaps for own driver models', 'no textures for players', 'text past its box', 'TEXT PAST') }
    # The countdown for people who haven't picked (doc 102 section 8.8): someone idle on Screens, Characters & Vehicles, Teams
    # and Courses, taken care of at zero on each; someone on the Mii card, and on a Mii that never comes (a random
    # character: COUNTNOTHING); a controller gone while it runs (it stands still);
    # and nobody idle: it never starts.
    @{ Name = 'COUNTDOWN12'; CapSub = 'countdown12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_PICK_IDLE = '3,8' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 700; Until = 'front end: start: 12 players'
       Expect = @('countdown .TV 1, \d+ dp wide.: clear of the texts', 'countdown: page 4: 30 s', 'countdown: page 4: time is up for players? 3 8', 'countdown: page 1: 45 s', 'countdown: page 1: time is up for players? 3 8', 'countdown: page 3: time is up for players? 3 8', 'countdown: page 2: time is up for players? 3 8', 'front end: vote: P3 .*the clock', 'front end: vote: P8 .*the clock', 'front end: the clock.s votes: P3 P8: not in the draw', 'front end: the vote draws P(\d+).s [0-9A-F]{2} \(10 votes, \d+ hops\), the light on P\1\b', 'front end: start: 12 players'); Forbid = @('the vote draws P[38].s', 'on nothing', 'text past its box', 'TEXT PAST', 'OVER THE TEXTS') }
    # Everyone's vote for one course, player 3's (the countdown's) for another: no draw, that course at once.
    @{ Name = 'ONECOURSE8'; CapSub = 'onecourse8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_DISPLAYS = '1'; MKW_TEST_PICK_IDLE = '3'; MKW_TEST_FRONT_END_PILE = '4,4,12,4,4,4,4,4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: start: 8 players'
       Expect = @('front end: the clock.s votes: P3: not in the draw', 'front end: every vote is for [0-9A-F]{2}: no draw', 'front end: start: 8 players'); Forbid = @('the vote draws', 'text past its box', 'TEXT PAST') }
    # (Two real pages: the second display's window, hidden, and its own capture, <name>-mirror.bmp.)
    @{ Name = 'COUNTTV2'; CapSub = 'counttv2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_DISPLAYS = '2'; MKW_DUAL_DISPLAY = '1'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_PICK_IDLE = '3,8' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 700; Until = 'front end: start: 12 players'
       Expect = @('countdown .TV 2, \d+ dp wide.: clear of the texts', 'countdown: TV 2 shows the same number', 'countdown .TV 1, \d+ dp wide.: clear of the texts', 'countdown: page 4: 30 s', 'countdown: page 4: time is up for players? 3 8', 'countdown: page 1: 45 s', 'countdown: page 1: time is up for players? 3 8', 'countdown: page 3: time is up for players? 3 8', 'countdown: page 2: time is up for players? 3 8', 'front end: vote: P3 .*the clock', 'front end: vote: P8 .*the clock', 'front end: the clock.s votes: P3 P8: not in the draw', 'front end: the vote draws P(\d+).s [0-9A-F]{2} \(10 votes, \d+ hops\), the light on P\1\b', 'front end: start: 12 players'); Forbid = @('the vote draws P[38].s', 'on nothing', 'text past its box', 'TEXT PAST', 'OVER THE TEXTS', 'ANOTHER NUMBER') }
    @{ Name = 'COUNTBATTLE12'; CapSub = 'countbattle12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_PICK_IDLE = '3,8' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 700; Until = 'front end: start: 12 players'
       Expect = @('countdown .TV 1, \d+ dp wide.: clear of the texts', 'countdown: page 4: 30 s', 'countdown: page 4: time is up for players? 3 8', 'countdown: page 1: 45 s', 'countdown: page 1: time is up for players? 3 8', 'countdown: page 3: time is up for players? 3 8', 'countdown: page 2: time is up for players? 3 8', 'front end: vote: P3 .*the clock', 'front end: vote: P8 .*the clock', 'front end: the clock.s votes: P3 P8: not in the draw', 'front end: the vote draws P(\d+).s [0-9A-F]{2} \(10 votes, \d+ hops\), the light on P\1\b', 'front end: start: 12 players'); Forbid = @('the vote draws P[38].s', 'on nothing', 'text past its box', 'TEXT PAST', 'OVER THE TEXTS') }
    @{ Name = 'COUNTDROP'; CapSub = 'countdrop'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_PICK_IDLE = '4'; MKW_TEST_FE_PAD_DROP = '4000,3' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 500; Until = 'front end: start: 6 players'
       Expect = @('countdown: page 1: 45 s', 'countdown: stands still', 'countdown: goes on', 'countdown: page 1: time is up for players? 4', 'front end: start: 6 players') }
    @{ Name = 'COUNTNOTHING'; CapSub = 'countnothing'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_PICK_IDLE = '4x,6m' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 500; Until = 'front end: start: 8 players'
       Expect = @('countdown: page 1: time is up for players? 4 6', 'countdown: player 4 is on nothing: card \d+ at random', 'front end: player 6: Mii \d+ of \d+ in slot \d+: loaded', 'front end: start: 8 players') }
    @{ Name = 'COUNTNOBODY'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_PICK_IDLE = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'front end: start: 12 players'
       Expect = @('front end: start: 12 players'); Forbid = @('countdown: page', 'time is up') }
    # Miis on our page (doc 104): players 1, 3 and 6 on the Mii card with guest Miis (player 3 through the chooser: a step,
    # the outfit, A), each loaded into their racer's slot, copied into the race; racers 1, 3, 6 race as Miis, no stand-ins.
    @{ Name = 'FEMII'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MII = '1,3,6' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: test: player 6 on the Mii card', 'front end: player 1: Mii \d+ of \d+ in slot 0: loaded', 'front end: player 6: Mii \d+ of \d+ in slot 5: loaded',
                  'front end: player 3: Mii "Player" \(outfit A\), character', 'front end: Mii list: 6 Miis', 'front end: race: the Mii store copied into the racers',
                  'front end: race racers: (1[89A-F]|2[0-9])/\w\w \w\w/\w\w (1[89A-F]|2[0-9])/\w\w \w\w/\w\w \w\w/\w\w (1[89A-F]|2[0-9])/', 'front end: back on our page')
       Forbid = @('had Mii character', 'Mii isn.t in slot', 'NOT loaded', 'Mii list: no', 'text past its box') }
    # 12 Miis (doc 104 option C, doc 40 row 4i): every player a guest Mii at 12 screens; each Mii racer's voice is set (the
    # game's 4 local Mii voice entries, then each racer's own Mii's: eight_view_mii_voices.cpp), none silent.
    @{ Name = 'FEMII12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MII = '1,2,3,4,5,6,7,8,9,10,11,12' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: player 12: Mii \d+ of \d+ in slot 11: loaded', 'front end: race: the Mii store copied into the racers',
                  'front end: race Mii voices \(racer:type\):( \d+:[0-3]){12}; 0 without a voice', 'front end: back on our page')
       Forbid = @('had Mii character', 'Mii isn.t in slot', 'NOT loaded', 'no Mii to take a voice', 'text past its box') }
    # 3D Miis for all 12 (doc 40 row 4k): FEMII12's 12 Mii players, each with their own Mii model (body and head) on our
    # page, standing and then on their kart, then the race and back.
    # (Players 7 and 11 start in the Mii chooser with no pad, so they stay on their face: the test's mix of steps.)
    @{ Name = 'FEMII3D'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_MODELS = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MII = '1,2,3,4,5,6,7,8,9,10,11,12' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @(1, 2, 3, 4, 5, 6, 8, 9, 10, 12 | ForEach-Object { "front end: player $_ shows its model \(Mii\)" }) + @('front end: model 1: own model of character \d+ with its Mii head', 'front end: model 12: own model of character \d+ with its Mii head',
                  'front end: model 1: Mii \d+, character \d+ \(own model\)', 'front end: model 5: Mii \d+, character \d+ \(own model\)',
                  'front end: model 12: Mii \d+, character \d+ \(own model\)', 'front end: model 1: pose 3', 'front end: model 12: pose 3',
                  'front end: race: the Mii store copied into the racers', 'front end: back on our page')
       Forbid = @('no model: the face', 'own model of character \d+ not built', 'had Mii character', 'NOT loaded', 'text past its box') }
    # Pictures of the 3D Miis at 12-player size (with MKW_CAPTURE_DIR): 8 players on Miis, the rest on characters (5: Toad), as FEMII3D:
    # fe-chars.bmp and the others into MKW_CAPTURE_DIR\femii3dpic.
    @{ Name = 'FEMII3DPIC'; CapSub = 'femii3dpic'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_MODELS = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_MII = '1,2,4,6,8,9,10,12' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)' }
    # A comparison for pictures (with MKW_CAPTURE_DIR): 4 players, player 1's Mii on the game's own Mii models (its rebuild),
    # player 2's on our own, players 3-4 on characters (MKW_TEST_FRONT_END_MII_GAME).
    @{ Name = 'FEMIICMP'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_MODELS = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_MII = '1,2'; MKW_TEST_FRONT_END_MII_GAME = '1'; MKW_CAPTURE_DIR = 'captures' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = 'front end: comparison picture ride'
       Expect = @('front end: model 1: Mii \d+, character \d+ on the game.s own Mii models', 'front end: model 2: own model of character \d+ with its Mii head', 'front end: model 1: pose 3') }
    # Reference pictures of the game's own pages (doc 102 phase 1: our pages beside the game's). Each stops on its page
    # (the menu boot, 4 players); run with MKW_CHECK_SHOWN=1, MKW_CHECK_WINDOW=1920x1080, MKW_CHECK_SCREEN_ON=reached
    # and MKW_CAPTURE_DIR for a picture of the screen. REFCHARS12: the character select with 12 players.
    @{ Name = 'REFCONNECT'; Env = $short + @{ MKW_MENU_BOOT = 'connect'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFVSB'; Env = $short + @{ MKW_MENU_BOOT = 'vsbattle'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFMODE'; Env = $short + @{ MKW_MENU_BOOT = 'mode'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFRULES'; Env = $short + @{ MKW_MENU_BOOT = 'rules'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFCHARS'; Env = $short + @{ MKW_MENU_BOOT = 'characters'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFKARTS'; Env = $short + @{ MKW_MENU_BOOT = 'karts'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    # The game's own vehicle select with player 1 on a Mii (doc 104 section 10's reference): 4 players (the walk's grid), pictures every
    # 250 frames from 1500 into MKW_CAPTURE_DIR\refkartsmii (frame-NNNNNN.bmp).
    @{ Name = 'REFKARTSMII'; CapSub = 'refkartsmii'; Env = $short + @{ MKW_MENU_BOOT = 'karts'; MKW_MENU_RULES = 'mii=1'; MKW_TEST_MENU_PLAYERS = '4'; MKW_CAPTURE_FRAMES = '1500,1750,2000,2250,2500,2750,3000,3250,3500,3750,4000' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 300; Until = 'frame-004000' }
    @{ Name = 'REFDRIFT'; Env = $short + @{ MKW_MENU_BOOT = 'drift'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFCUPS'; Env = $short + @{ MKW_MENU_BOOT = 'cups'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFCOURSES'; Env = $short + @{ MKW_MENU_BOOT = 'courses'; MKW_TEST_MENU_PLAYERS = '4' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 240; Until = '\[menu-boot\] reached' }
    @{ Name = 'REFCHARS12'; Env = $short + @{ MKW_MENU_BOOT = 'characters'; MKW_TEST_MENU_PLAYERS = '12' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = '\[menu-boot\] reached' }
    # The game's team page (4 and 12 players) and its Screen Settings panels on two TVs (12 players), for front-end-2's
    # mockups: frames from the game's own capture (MKW_CAPTURE_FRAMES; with MKW_CAPTURE_DIR), as the walk stops on the page.
    @{ Name = 'REFTEAMS'; CapSub = 'refteams'; Env = $short + @{ MKW_MENU_BOOT = 'teams'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '4'; MKW_CAPTURE_FRAMES = '2000,2250,2500,2750,3000,3250,3500,3750,4000,4250,4500,4750,5000,5250,5500,5750,6000' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 300; Until = 'frame-006000' }
    @{ Name = 'REFTEAMS12'; CapSub = 'refteams12'; Env = $short + @{ MKW_MENU_BOOT = 'teams'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '12'; MKW_CAPTURE_FRAMES = '2000,2250,2500,2750,3000,3250,3500,3750,4000,4250,4500,4750,5000,5250,5500,5750,6000' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'frame-006000' }
    @{ Name = 'REFPANELS'; CapSub = 'refpanels'; Env = $short + @{ MKW_MENU_BOOT = 'vsbattle'; MKW_TEST_MENU_PLAYERS = '12'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SCREEN_COUNT = '2'; MKW_CAPTURE_FRAMES = '1500,1550,1600,1650,1700,1750,1800,1850,1900,1950,2000,2050,2100,2150,2200,2250,2300,2350,2400,2450,2500,2550,2600,2650,2700,2750,2800,2850,2900,2950,3000,3050,3100,3150,3200,3250,3300,3350,3400,3450,3500,3550,3600,3650,3700,3750,3800,3850,3900,3950,4000,4050,4100,4150,4200,4250,4300,4350,4400,4450,4500,4550,4600,4650,4700,4750,4800,4850,4900,4950,5000' }; Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'frame-005000' }
    # The game's own menu sounds (doc 102 phase 1, our pages' sounds): its character, vehicle, drift, cup and course pages
    # walked with scripted pads 1-2 (moves, picks, a B), every sound id logged (MKW_TEST_SOUNDLOG). Runs out its time.
    @{ Name = 'SNDREF'; Env = $short + @{ MKW_MENU_BOOT = 'characters'; MKW_TEST_MENU_PLAYERS = '2'; MKW_TEST_SOUNDLOG = '1';
                                          MKW_TEST_PADS = '900:1:RIGHT,945:1:RIGHT,990:1:DOWN,1035:1:A,1035:2:A,1080:1:LEFT,1125:1:A,1125:2:A,1170:1:RIGHT,1215:1:A,1215:2:A,1260:1:RIGHT,1305:1:A,1305:2:A,1350:1:DOWN,1395:1:A,1395:2:A,1440:1:B,1485:1:A,1485:2:A,1530:1:A,1530:2:A,1575:1:A,1575:2:A,1620:1:RIGHT,1665:1:RIGHT,1710:1:DOWN,1755:1:A,1755:2:A,1800:1:LEFT,1845:1:A,1845:2:A,1890:1:RIGHT,1935:1:A,1935:2:A,1980:1:RIGHT,2025:1:A,2025:2:A,2070:1:DOWN,2115:1:A,2115:2:A,2160:1:B,2205:1:A,2205:2:A,2250:1:A,2250:2:A,2295:1:A,2295:2:A,2340:1:RIGHT,2385:1:RIGHT,2430:1:DOWN,2475:1:A,2475:2:A,2520:1:LEFT,2565:1:A,2565:2:A,2610:1:RIGHT,2655:1:A,2655:2:A,2700:1:RIGHT,2745:1:A,2745:2:A,2790:1:DOWN,2835:1:A,2835:2:A,2880:1:B,2925:1:A,2925:2:A,2970:1:A,2970:2:A,3015:1:A,3015:2:A,3060:1:RIGHT,3105:1:RIGHT,3150:1:DOWN,3195:1:A,3195:2:A,3240:1:LEFT,3285:1:A,3285:2:A,3330:1:RIGHT,3375:1:A,3375:2:A,3420:1:RIGHT,3465:1:A,3465:2:A,3510:1:DOWN,3555:1:A,3555:2:A,3600:1:B,3645:1:A,3645:2:A,3690:1:A,3690:2:A,3735:1:A,3735:2:A,3780:1:RIGHT,3825:1:RIGHT,3870:1:DOWN,3915:1:A,3915:2:A,3960:1:LEFT,4005:1:A,4005:2:A,4050:1:RIGHT,4095:1:A,4095:2:A,4140:1:RIGHT,4185:1:A,4185:2:A,4230:1:DOWN,4275:1:A,4275:2:A,4320:1:B,4365:1:A,4365:2:A,4410:1:A,4410:2:A,4455:1:A,4455:2:A,4500:1:RIGHT,4545:1:RIGHT,4590:1:DOWN,4635:1:A,4635:2:A,4680:1:LEFT,4725:1:A,4725:2:A,4770:1:RIGHT,4815:1:A,4815:2:A,4860:1:RIGHT,4905:1:A,4905:2:A,4950:1:DOWN,4995:1:A,4995:2:A,5040:1:B,5085:1:A,5085:2:A,5130:1:A,5130:2:A,5175:1:A,5175:2:A,5220:1:RIGHT,5265:1:RIGHT,5310:1:DOWN,5355:1:A,5355:2:A,5400:1:LEFT,5445:1:A,5445:2:A,5490:1:RIGHT,5535:1:A,5535:2:A,5580:1:RIGHT,5625:1:A,5625:2:A,5670:1:DOWN,5715:1:A,5715:2:A,5760:1:B,5805:1:A,5805:2:A,5850:1:A,5850:2:A,5895:1:A,5895:2:A' }
       Args = @('--headless', '--race-players=2', '--race=0x08'); Screens = 2; Timeout = 150; Until = 'SNDREF runs out its time' }
    # Our front end played through by pads on a script (MKW_TEST_FRONT_END_DEMO: 6 players join, held moves, picks, a B,
    # votes), for a recording (MKW_CHECK_SHOWN=1, MKW_CHECK_RECORD=<seconds>). Ends at the race's start.
    @{ Name = 'FEDEMO'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_FRONT_END_DEMO = '1'; MKW_TEST_SOUNDLOG = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 240; Until = 'front end: start: '
       Expect = @('front end: port 6 joined', 'front end: sound 9 for player 1', 'front end: sound: voice 0', 'front end: sound: voice 1',
                  'front end: sound 68 for player', 'front end: sound 6 for player 1', 'front end: characters and vehicles \(6 players\)',
                  'front end: vote: P5 ', 'front end: sound 69 for player', 'front end: sound 70 for player', 'front end: the vote draws P\d+''s [0-9A-F]{2} \(6 votes, \d+ hops\)',
                  'front end: player 1''s A dropped: the page is changing \([1-9]\d* frames to the change', 'front end: player 1''s A dropped: the page is changing \(0 frames to the change, \d+ held\)',
                  '\[music\] .* page characters ', '\[music\] .* music 85 \(menus\) playing')
       Forbid = @('front end: sound 86 for player', 'test: sound start 86 ') } # (86 is a Grand Prix's opening fanfare: our pages never play it)
    # The music through our pages (MKW_TEST_FRONT_END_DEMO=music): Characters & Vehicles, B, in again, two TVs to one,
    # Team VS, the race, back. The menus' music (85) plays alone on every page; the music log says what plays when.
    @{ Name = 'FEMUSIC'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END_DEMO = 'music'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_SOUNDLOG = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 300; Until = 'front end: music test: back from the race, done'
       Expect = @('front end: music test: B on Characters & Vehicles again', 'page rules .* 2 TVs, VS', 'page rules .* 1 TV, Team VS', 'front end: start: 4 players, 1 TV, teams',
                  'front end: music test: back from the race, done: [1-9]\d* frames right, 0 wrong',
                  'B twice test: right: Characters, player 1', 'B twice test: right: Characters, player 2', 'B twice test: right: Screens, player 1', 'B twice test: right: Screens, player 2')
       Forbid = @('music test: FAIL', 'B twice test: FAIL', 'front end: sound 86 for player', 'test: sound start 86 ') }
    # Name tags (doc 112): FETAGMAKE makes one on Join (and the same name twice: refused; Go waits for whoever is still
    # naming), races, and leaves the file; FETAGFIND, another run of the game on that file, gets the tag and its picks back.
    # FETAGFIND needs a FETAGMAKE before it: run -Only FETAGMAKE, then -Only FETAGFIND. (FETAGMAKE starts from no file.)
    @{ Name = 'FETAGMAKE'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END_DEMO = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-name-tags.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 240; Until = 'front end: start: '; Fresh = (Join-Path $env:TEMP 'mkw-check-name-tags.txt')
       Expect = @('front end: name tags: 0 loaded', 'front end: player 1 turned capitals off for their own letters', 'front end: player 1 made the tag "GHb"', 'front end: player 2''s new tag "GHb" refused', 'front end: player 1''s tag: GHb', 'front end: player 1''s pointer on Go', 'front end: player 1''s pointer on their box', 'front end: name tags: 1 saved', 'front end: characters and vehicles \(2 players\)'); Forbid = @('NOT saved', 'text past its box') }
    @{ Name = 'FETAGFIND'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END_DEMO = '1'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-name-tags.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 240; Until = 'front end: start: '
       Expect = @('front end: name tags: 1 loaded', 'front end: player 1''s tag: GHb', 'front end: player 1 starts on GHb''s last picks', 'front end: characters and vehicles \(2 players\)'); Forbid = @('player 1''s letters open', 'NOT saved') }
    # FETAG12: 12 players, all but player 5 with a tag (two as wide as a tag can be), on the balloons and the results pages.
    @{ Name = 'FETAG12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_TAGS = (Join-Path $env:TEMP 'mkw-check-name-tags-12.txt'); MKW_TEST_RESULTS_PAGES = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'results: pages captured'
       Write = @((Join-Path $env:TEMP 'mkw-check-name-tags-12.txt'), $tags12)
       Expect = @('front end: name tags: 11 loaded', 'results row \d+: counted from 0 by \d+, coins \d+, to \d+ in \d+ frames') + @(1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12 | ForEach-Object { "name tag: player $_ on chara_name"; "name tag: player $_ on player_name" }); Forbid = @('name tag: player 5 on', 'NOT saved') }
    # The Players screen (doc 115 section 7.3): 12 cursors, 40 made-up names in files of the check's own
    # (New-PlayersFixture.ps1): pages, a rename, a delete, a name brought back, every refusal, and everyone's B at once.
    # PLAYERS2: the same on two TVs. PLAYERSDROP: a controller gone in the middle of a rename. PLAYERSIDLE: a rename and the
    # buttons left alone. PLAYERSMANY: 2000 saved races (the page opens at once; they are read on a thread of their own).
    @{ Name = 'PLAYERS12'; CapSub = 'players12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERS12.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: players test: done'; Players = @('PLAYERS12', 120)
       Expect = @('front end: players opened: 40 names, 0 deleted, 12 players', 'front end: players test: done, 12 in, the page is closed', 'page: players \(TV 1\): \d+ texts, text inside its boxes', 'page: players: \d+ buttons, every click lands',
                  'player 5 refused: P\d+ is using', 'player 5 refused: Nobody''s using Ash tonight: only P1 can change it', 'player 4 refused: You''re using Riley tonight',
                  'player 4 is renaming Riley', 'player 1 refused: P4 is renaming Riley', 'player 4 renamed Riley to ', 'refused \(empty\)', 'refused \(taken\)', 'player 4''s rename called off',
                  'player 1 deleted Bailey: done', 'player 1 brought Bailey back: done', 'players closed \(B\), 12 in', 'names have stats'); Forbid = @('NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    @{ Name = 'PLAYERS2'; CapSub = 'players2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERS2.txt'); MKW_TEST_DISPLAYS = '2'; MKW_DUAL_DISPLAY = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: players test: done'; Players = @('PLAYERS2', 120)
       Expect = @('front end: players opened: 40 names, 0 deleted, 12 players', 'front end: players test: done, 12 in, the page is closed', 'page: players \(TV 1\): \d+ texts, text inside its boxes', 'page: players: \d+ buttons, every click lands',
                  'player 5 refused: P\d+ is using', 'player 5 refused: Nobody''s using Ash tonight: only P1 can change it', 'player 4 refused: You''re using Riley tonight',
                  'player 4 is renaming Riley', 'player 1 refused: P4 is renaming Riley', 'player 4 renamed Riley to ', 'refused \(empty\)', 'refused \(taken\)', 'player 4''s rename called off',
                  '12 players, two TVs', 'page: players \(TV 2\): \d+ texts, text inside its boxes', 'player 1 on TV 2', 'player 1 deleted Bailey: done', 'player 1 brought Bailey back: done', 'players closed \(B\), 12 in', 'names have stats'); Forbid = @('NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    @{ Name = 'PLAYERSDROP'; CapSub = 'playersdrop'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players-drop'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERSDROP.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: players test: done'; Players = @('PLAYERSDROP', 120)
       Expect = @('front end: players opened: 40 names, 0 deleted, 12 players', 'front end: players test: done, 12 in, the page is closed', 'player 4 is renaming Riley', 'player 4''s controller went: their change is called off', 'player 2 is renaming Jamie'); Forbid = @('player 4 renamed', 'NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    # Player 4 (renaming), then player 1 (deleting), gone for good on the page: player 1 holds Y for player 4, then player 2 for player 1, is the first here, and goes on.
    @{ Name = 'PLAYERSLEFT'; CapSub = 'playersleft'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players-left'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERSLEFT.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: page 1: \d+ models up'; Players = @('PLAYERSLEFT', 120)
       Expect = @('player 4''s controller went: their change is called off', 'player 1 held Y: carry on without player 4\s', 'player 4 has left .11 in', 'player 1''s controller went: their change is called off', 'player 2 held Y: carry on without player 1\s', 'player 1 has left .10 in',
                  'player 2 is renaming Bailey', 'player 2 renamed Bailey to ', 'players closed .B., 10 in', 'front end: players test: done, 10 in, the page is closed'); Forbid = @('player 4 renamed', 'deleted Bailey', 'NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    # A rename in the middle of a cup (player 3's, on the Players screen after a Quit): their id, points, VR and controller stay, the next
    # race and its return have the new name.
    @{ Name = 'PLAYERSCUP'; CapSub = 'playerscup'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_NIGHT = '2'; MKW_TEST_PADS = '9999999:1:A'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERSCUP.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 500; Until = 'night: rename test done'; Players = @('PLAYERSCUP', 120)
       Expect = @('player 3 renamed Toni to Zed', 'night: Toni is Zed now: id \d+, \d+ points', 'night: the race calls player 3 Zed', 'night: rename test done: Zed has [1-9]\d* points, .* 8 players tonight; 0 wrong'); Forbid = @('night: FAIL', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'PLAYERSIDLE'; CapSub = 'playersidle'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players-idle'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERSIDLE.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: players test: done'; Players = @('PLAYERSIDLE', 120)
       Expect = @('front end: players opened: 40 names, 0 deleted, 12 players', 'front end: players test: done, 12 in, the page is closed', 'player 4''s rename left alone: called off'); Forbid = @('player 4 renamed', 'NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    @{ Name = 'PLAYERSMANY'; CapSub = 'playersmany'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_DEMO = 'players'; MKW_TEST_FRONT_END_TAGS = (Join-Path $playersDir 'PLAYERSMANY.txt') }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 240; Until = 'front end: players test: done'; Players = @('PLAYERSMANY', 2000)
       Expect = @('front end: players opened: 40 names, 0 deleted, 12 players', 'front end: players test: done, 12 in, the page is closed', 'players opened: .*; \d{1,4} us', 'read 2000 new race files'); Forbid = @('NEVER reached', 'NOT saved', 'text past its box', 'CLICKS MISS', 'duplicate id', 'STILL OPEN') }
    # Our front end and a controller that drops out: the game's reconnect window ("Communication with the controller has
    # been interrupted"). The demo's 6 players join; at lobby frame 200 one port reads as unplugged for 90 frames; the window
    # asks for it, its A closes it, and the demo plays on to the race's start. FEDROP / FEDROP2 (player 6 / 2): the window
    # drawn over our page as the game draws its own (its layouts, art, animations and sounds). Also expected: the window's
    # sounds (30 opening, 32 the pad back, 31 closing). (MKW_FRONT_END_PADWAIT=game, the game's own window over a lent
    # slot, has no check: in this section the game never opens it, Dec 19, 2026.)
    @{ Name = 'FEDROP'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_FRONT_END_DEMO = '1'; MKW_TEST_FE_PAD_DROP = '200,6'; MKW_TEST_SOUNDLOG = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 240; Until = 'front end: start: '
       Expect = @('front end: test: port 6 unplugged', 'front end: player 6''s controller went away', 'front end: page: reconnect window \(TV 1\): \d+ texts, text inside its boxes', 'front end: player 6 pressed A; the window closes', 'front end: player 6''s reconnect window let go \(A pressed\)', 'front end: sound 30 for player 6', 'front end: sound 31 for player 6', 'front end: characters and vehicles \(6 players\)'); Forbid = @('text past its box') }
    @{ Name = 'FEDROP2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_FRONT_END_DEMO = '1'; MKW_TEST_FE_PAD_DROP = '200,2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 240; Until = 'front end: start: '
       Expect = @('front end: test: port 2 unplugged', 'front end: player 2''s controller went away', 'front end: page: reconnect window \(TV 1\): \d+ texts, text inside its boxes', 'front end: player 2 pressed A; the window closes', 'front end: player 2''s reconnect window let go \(A pressed\)', 'front end: characters and vehicles \(6 players\)'); Forbid = @('text past its box') }
    # Carry on without them (doc 115): controllers gone for good on our pages, another player holds Y. CARRY8: on Join, Characters &
    # Vehicles, a vote not cast, the standings (player 1), a vote cast (the light running), two at once on Cup is over: one left, so
    # Join. CARRYTEAM: a team left with nobody and no CPUs (back to Teams). SUDDENCARRY: one of three in sudden death, and the A of
    # someone sitting out doesn't take their place; SUDDENCARRY2: one of two, so the other has won.
    @{ Name = 'CARRY8'; CapSub = 'carry8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '300'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_FE_PAD_DROP = 'carry,0:20:8,1:5:3,2:5:4,6:60:1,2:100:2,7:60:1,7:60:2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 900; Until = 'front end: one player left: Join'
       Expect = @('player 8 has left .7 in', 'player 3 has left .6 in', 'player 4 has left .5 in', 'front end: start: 5 players', 'player 2 held Y: carry on without player 1\s', 'player 1 has left .4 in', 'player 2 has left .3 in', 'the vote draws', 'front end: start: 3 players', 'cup is over .cup 1', 'player 1 has left .2 in', 'player 2 has left .1 in', 'one player left: Join'); Forbid = @('text past its box', 'TEXT PAST', 'took the place') }
    @{ Name = 'CARRYTEAM'; CapSub = 'carryteam'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '201'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FE_PAD_DROP = 'carry,6:60:3,2:40:2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 700; Until = 'cup is over .cup 1'
       Expect = @('player 3 has left .3 in', 'player 2 has left .2 in', 'they line up', 'front end: teams .2 players, ', 'front end: start: 2 players, 1 TV, teams', 'cup is over .cup 1'); Forbid = @('text past its box', 'TEXT PAST', 'NOT the picks') }
    # A team cup of 4 with CPUs through its award ceremony: only the cup's four count as players there. (With MKW_EIGHT_VIEW, the
    # test switch, racers 5-8 are players in the race: they got rows past the ceremony's twelfth, a crash.)
    @{ Name = 'PODIUMTEAM4'; CapSub = 'podiumteam4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_TEST_FRONT_END_MODE = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'cup is over .cup 1'
       Expect = @('front end: rules: mode 1, 4 players, CPUs on', 'podium: cup 1, type 9', 'podium: driving .*; 4 local players in the rows', 'podium: section 0x37 -> .*our page', 'cup is over .cup 1'); Forbid = @('DISAGREE', 'text past its box', 'TEXT PAST') }
    @{ Name = 'SUDDENCARRY'; CapSub = 'suddencarry'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_NIGHT_LEVEL = '1042'; MKW_TEST_FE_PAD_DROP = 'carry,8:40:5' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 700; Until = 'front end: test: all \d sets done'
       Expect = @('sudden death: P2 P5 P11 race, 9 sit out', 'off the kart it rode before kart slot 1.s are built', 'sitting out, presses A', 'pressed A at the window; it is someone.s already', 'carry on without player 5\s', 'sudden death goes on with 2', 'front end: start: 2 players', 'the night won by (2|11)\D', 'sudden death is over: 11 players, mode 0, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('took the place', 'NOT in their own seat', 'text past its box', 'TEXT PAST') }
    @{ Name = 'SUDDENCARRY2'; CapSub = 'suddencarry2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_SETS = '200'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_NIGHT_LEVEL = '68'; MKW_TEST_FE_PAD_DROP = 'carry,8:40:3' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 700; Until = 'front end: page 7: 7 models up'
       Expect = @('sudden death: P3 P7 race, 6 sit out', 'off the kart it rode before kart slot 1.s are built', 'it is someone.s already', 'carry on without player 3\s', 'the night won by 7 .the only leader still here', 'sudden death is over: 7 players, mode 0, 1 races, everyone in their own seat', 'front end: the night is over'); Forbid = @('took the place', 'NOT in their own seat', 'text past its box', 'TEXT PAST') }
    # A controller gone in a race from our own pages (nothing of ours there): player 2's, then player 6's. The game's window
    # comes up, the race waits, and it goes on once they are back and press A. Pictures with MKW_CAPTURE_DIR.
    @{ Name = 'FERACEDROP'; CapSub = 'feracedrop'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + @{ MKW_EIGHT_VIEW_PADS = '1'; MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_PADS = '1800:2:OFF,2400:2:ON,2460:2:A,2520:2:A,3000:6:OFF,3600:6:ON,3660:6:A,3720:6:A'; MKW_CAPTURE_FRAMES = '1700,1900,2300,2700,3100,3500,3900,4200,4400' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 400; Until = 'frame-004400'
       Expect = @('front end: start: 8 players', 'controller slot 2 not fine', 'controller slot 2 fine again', "racer 6's pad disconnected", "racer 6's pad is back"); Forbid = @('carry on without') }
    @{ Name = 'FE8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 8 players, 1 TV', 'front end: test: Quit', 'front end: drift \(M Modern, C Classic\): [MC]( [MC]){7}') ; Forbid = @('Dual display canvas on') }
    # A cup's twist (its coin counts are written over the race's racers while the HUD draws): 2 players without CPUs, where
    # Raceinfo's list is only 2 long (60 s of race: it wrote past the list and crashed mid-race), and 12 players on two TVs.
    @{ Name = 'TWIST2'; CapSub = 'twist2'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '60'; $e }) + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'
                                                                  MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FRONT_END_TWIST = '4'; MKW_TEST_TWIST_COINS = '3,5'; MKW_CAPTURE_FRAMES = '1900,2500,3500' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 2 players', 'CPUs off', 'race: twist \w+, 2 racers', 'digits: 0-5.* px: \d{1,3}x\d{1,3} texels', 'race end: twist') }
    @{ Name = 'TWIST12'; CapSub = 'twist12'; Env = (& { $e = $race.Clone(); $e['MKW_TEST_END_RACE'] = '30'; $e }) + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_DISPLAYS = '2'
                                                                  MKW_TEST_FRONT_END_TWIST = '4'; MKW_TEST_TWIST_COINS = '0,1,3,5'; MKW_CAPTURE_FRAMES = '1900,2300,2700' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs', 'race: twist \w+, 12 racers', 'race end: twist') }
    # The front end's other modes and counts (doc 102 s1.4, the hidden-state pass): team VS to its results, battle and Coin
    # Runners quit mid-round, 2 players (the 2-local race section 0x21).
    @{ Name = 'FETEAM12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs, teams, .*section 0x27', 'front end: back on our page',
                  'front end: teams: player 1 can.t join blue: it has 6', 'front end: teams: red 2 3 5 7 9 11, blue 1 4 6 8 10 12',
                  'front end: race teams: B R R B R B R B R B R B \(the picks\)', 'front end: screens: TV 1 2 3 4 5, TV 2 1 6 7 8 9 10 11 12',
                  'front end: page: teams \(TV 1\): \d+ texts, text inside its boxes'); Forbid = @('NOT the picks', 'NOT all picked', 'text past its box') }
    # Team VS, 5 v 3 and 5 v 5 with CPUs: 5 or more players on red read past the game's table of CPU team spreads
    # (results_music.part.h, AiHolder_GetRealPlayerCountPerTeam; Dec 23, 2026).
    @{ Name = 'FETEAM53'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_PILE_PANEL = '103' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 8 players, 1 TV, teams', 'AI team balance: .*red 5, blue 3; the game.s row: 3 v 1'); Forbid = @('unmapped guest touch') }
    @{ Name = 'FETEAM55'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_DISPLAYS = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 10 players, \d TVs?, teams', 'AI team balance: .*red 5, blue 5; the game.s row: 2 v 2'); Forbid = @('unmapped guest touch') }
    # One display: two TVs as before, no Screens page (front-end-2).
    @{ Name = 'FESCREENS1'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_TEST_DISPLAYS = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs', 'front end: screens: players 1-12 on TVs 1 1 1 1 1 1 2 2 2 2 2 2', 'front end: test: Quit'); Forbid = @('front end: screens \(') }
    @{ Name = 'FEBATTLE8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_TEST_FRONT_END_MODE = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 8 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: test: Quit', 'front end: battle vehicles: every player on a standard kart or bike',
                  'front end: teams: red 2 3 5 7, blue 1 4 6 8', 'front end: race teams: B R R B R B R B .*\(the picks\)'); Forbid = @('not a standard kart or bike', 'NOT the picks', 'front end: screens \(') }
    # A battle start puts players 9-12 on the battle karts. The closing menu loaded their kart archives again with the drivers riding.
    # Until Dec 22, 2026 the drivers kept the freed archives' animations and the game stopped there (menu_models.part.h,
    # DriverOffKartAnims). Since Dec 24 the closing menu leaves its models alone (FrontEndLeaving): no reload may show, and the
    # battle's racers have everyone's own battle vehicle.
    @{ Name = 'FEBATTLE12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 12 players, 2 TVs, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: battle vehicles: every player on a standard kart or bike',
                  'race screens 4 -> 12', 'front end: race racers: 00/01 07/01 02/14 0A/13 0F/01 08/00 06/12 0D/12 03/14 09/14 0B/14 16/14', 'front end: test: Quit')
       Forbid = @('not a standard kart or bike', 'NOT the picks', 'driver off the old karts'' animations') }
    @{ Name = 'FECOIN8'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '8'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_TEST_FRONT_END_MODE = '3' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 8 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: test: Quit') }
    # The pairs of settings no other case has (doc 118 section 4.3): few players with CPUs off in every mode, odd player
    # counts, two TVs with other counts than 8 and 12. Each race ends and comes back through the results. With 2-4
    # racers in all, no extra screens are on and MKW_TEST_END_RACE does nothing: those races run to the game's own end
    # (the battle clock, the last lap), at up to 4 times the speed (MKW_TEST_FAST; 2-4 screens are light enough for it).
    @{ Name = 'FEBATTLE2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_FRONT_END_BATTLE_RULES = '30'; MKW_TEST_FAST = '4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('camera: .*, 2 screens: vertical', 'front end: rules: mode 2, 2 players, CPUs off', 'front end: start: 2 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x29', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'battle vehicles: every player on a standard kart or bike', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FECOIN2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '3'; MKW_TEST_FRONT_END_BATTLE_RULES = '30'; MKW_TEST_FAST = '4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('camera: .*, 2 screens: vertical', 'front end: rules: mode 3, 2 players, CPUs off', 'front end: start: 2 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x29', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'battle vehicles: every player on a standard kart or bike', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FETEAM2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FAST = '4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('camera: .*, 2 screens: vertical', 'front end: rules: mode 1, 2 players, CPUs off', 'front end: start: 2 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x25', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'race end: 2 racers', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FEBATTLE4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_FRONT_END_BATTLE_RULES = '30'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FAST = '4' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 400; Until = 'front end: our page \(visit 2\)'
       Expect = @('dual display: 4 screens', 'camera: .*, 4 screens: vertical', 'front end: rules: mode 2, 4 players, CPUs off', 'front end: start: 4 players, 2 TVs, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'battle vehicles: every player on a standard kart or bike', 'front end: screens: players 1-4 on TVs', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FECOIN3'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '3'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '3'; MKW_TEST_FRONT_END_BATTLE_RULES = '00' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: rules: mode 3, 3 players, CPUs on', 'front end: start: 3 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x2A', 'front end: race teams: .*\(the picks\)', 'battle vehicles: every player on a standard kart or bike', 'race screens 4 -> 8 \(3 local players', 'race finish: gameMode 3 gameType 0 battleType 1 ', 'test: finished 12 racers', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FETEAM6'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '6'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '1'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FRONT_END_TWIST = '4'; MKW_TEST_TWIST_COINS = '0,1,3,5' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 6; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: rules: mode 1, 6 players, CPUs off', 'front end: start: 6 players, 1 TV, teams, course 0x[0-9A-F]{2}, section 0x27', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'race screens 4 -> 6', 'race: twist \w+, 6 racers', 'race finish: gameMode 1 .*screens 6 ', 'race end: 6 racers', 'race end: twist', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FEBATTLE10'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '10'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '2'; MKW_TEST_FRONT_END_BATTLE_RULES = '30'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: rules: mode 2, 10 players, CPUs off', 'front end: start: 10 players, 2 TVs, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'battle vehicles: every player on a standard kart or bike', 'race screens 4 -> 10', 'front end: screens: players 1-10 on TVs 2 1 1 2 2 2 2 2 2 2', 'dual display: 10 screens, uneven: 2 left \(1x2\), 8 right \(4x2\)', 'dual display: screens 1-10 on display.cell 2\.0 1\.0 1\.1 2\.1 2\.2 2\.3 2\.4 2\.5 2\.6 2\.7 ', 'race finish: gameMode 3 gameType 0 battleType 0 ', 'test: finished 10 racers', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('on a display: the even split', 'not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    # 9 and 11 players, most on TV 2 (their picks were dropped, as in FEBATTLE10). Each TV is laid out for its own
    # players (doc 91): 6 in 3x2, 3 in quarters with the course camera on them in the free one.
    @{ Name = 'FETV9'; CapSub = 'fetv9'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '9'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '106' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 10; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 9 players, 2 TVs', 'front end: screens: players 1-9 on TVs 2 2 2 2 2 2 1 1 1', 'dual display: 10 screens, uneven: 4 left \(2x2\), 6 right \(3x2\)', 'dual display: screens 1-10 on display.cell 2\.0 2\.1 2\.2 2\.3 2\.4 2\.5 1\.0 1\.1 1\.2 1\.3 ', 'race screens 4 -> 10', 'race table: .*\| 10 TV r0 \| hud 9, pads 5', 'dual display: screen 10, the course camera, follows player 7 \(racer 7\)', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('on a display: the even split', 'text past its box', 'TEXT PAST') }
    # 5 players, player 1 alone on TV 2: the whole TV, and no spare screens.
    @{ Name = 'FETV5'; CapSub = 'fetv5'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '5'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '101' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 5; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 5 players, 2 TVs', 'front end: screens: players 1-5 on TVs 2 1 1 1 1', 'dual display: 5 screens, uneven: 4 left \(2x2\), 1 right \(1x1\)', 'dual display: screens 1-5 on display.cell 2\.0 1\.0 1\.1 1\.2 1\.3 ', 'race screens 4 -> 5', 'race table: .*\| 5 Pad r5 hud \| hud 5, pads 1', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('on a display: the even split', 'text past its box', 'TEXT PAST') }
    # 11 players, 8 on TV 2: that TV is full, the spare screen goes to TV 1.
    @{ Name = 'FETV11'; CapSub = 'fetv11'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '11'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '108' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 11 players, 2 TVs', 'front end: screens: players 1-11 on TVs 2 2 2 2 2 2 2 2 1 1 1', 'dual display: 12 screens, uneven: 4 left \(2x2\), 8 right \(4x2\)', 'dual display: screens 1-12 on display.cell 2\.0 2\.1 2\.2 2\.3 2\.4 2\.5 2\.6 2\.7 1\.0 1\.1 1\.2 1\.3 ', 'race screens 4 -> 12', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('on a display: the even split', 'text past its box', 'TEXT PAST') }
    # 2-4 players on two TVs, as in the real game (MKW_EIGHT_VIEW=0: no CPU's screens): only their own, each on the TV they chose.
    @{ Name = 'FETV2'; CapSub = 'fetv2'; Env = $real + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '101' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 2 players, 2 TVs', 'dual display: 2 screens, players only: 1 left \(1x1\), 1 right \(1x1\), on display.cell 2\.0 1\.0 ', 'front end: test: Quit'); Forbid = @('race screens', 'text past its box', 'TEXT PAST') }
    # 3: two on TV 2, one on TV 1.
    @{ Name = 'FETV3'; CapSub = 'fetv3'; Env = $real + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '3'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '102' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 3; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 3 players, 2 TVs', 'dual display: 3 screens, players only: 1 left \(1x1\), 2 right \(1x2\), on display.cell 2\.0 2\.1 1\.0 ', 'front end: test: Quit'); Forbid = @('race screens', 'text past its box', 'TEXT PAST') }
    # 4 with CPUs racing, two on each TV, swapped.
    @{ Name = 'FETV4'; CapSub = 'fetv4'; Env = $real + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2'; MKW_TEST_FRONT_END_PILE_PANEL = '102' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 4; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 4 players, 2 TVs', 'dual display: 4 screens, players only: 2 left \(1x2\), 2 right \(1x2\), on display.cell 2\.0 2\.1 1\.0 1\.1 ', 'front end: test: Quit'); Forbid = @('race screens', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FECOIN5'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '5'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_FRONT_END_MODE = '3'; MKW_TEST_FRONT_END_BATTLE_RULES = '30'; MKW_FRONT_END_TVS = '2'; MKW_TEST_DISPLAYS = '2' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 5; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: rules: mode 3, 5 players, CPUs off', 'front end: start: 5 players, 2 TVs, teams, course 0x[0-9A-F]{2}, section 0x2B', 'front end: race teams: .*\(the picks\)', 'front end: race racers:( [0-9A-F]{2}/[0-9A-F]{2}){12}\r?\n', 'battle vehicles: every player on a standard kart or bike', 'race screens 4 -> 5', 'front end: screens: players 1-5 on TVs 2 1 2 2 2', 'dual display: 5 screens, uneven: 1 left \(1x1\), 4 right \(2x2\)', 'dual display: screens 1-5 on display.cell 2\.0 1\.0 2\.1 2\.2 2\.3 ', 'race table: .*\| 5 Pad r5 hud \| hud 5, pads 1', 'race finish: gameMode 3 gameType 0 battleType 1 ', 'test: finished 5 racers', 'front end: back on our page [\d.]+ s after the race ended'); Forbid = @('on a display: the even split', 'not a standard kart or bike', 'NOT the picks', 'text past its box', 'TEXT PAST') }
    @{ Name = 'FE2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'quit' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 2; Timeout = 300; Until = 'front end: our page \(visit 2\)'
       Expect = @('front end: start: 2 players, 1 TV, course 0x[0-9A-F]{2}, section 0x21', 'front end: test: Quit') }
    # 2 to 4 players (doc 119): the vehicles and bars in each panel, a card each on Courses, between races and at the end. Two
    # cups and the night's end; with 3 one cup of eight races, longer than a card's five rows.
    # CPUs off (with CPUs the cup has the table), so each race runs to its real finish: about 12 minutes, CARDS3 about 27.
    # The cards in every state from made-up results, no races (MKW_TEST_CARD_PAGES): a minute each.
    @{ Name = 'CARDPAGES2'; CapSub = 'cardpages2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_CARD_PAGES = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: test: the card pages are done'
       Expect = @('front end: standings: 2 of 2 cards with their models', 'front end: the night is over', 'the night.s cards: 4 cups as rows, every card lights', 'the night.s cards: 12 cups as squares, every card lights'); Forbid = @('lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CARDPAGES3'; CapSub = 'cardpages3'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '3'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_CARD_PAGES = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: test: the card pages are done'
       Expect = @('front end: standings: 3 of 3 cards with their models', 'front end: the night is over', 'the night.s cards: 4 cups as rows, every card lights', 'the night.s cards: 12 cups as squares, every card lights'); Forbid = @('lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CARDPAGES4'; CapSub = 'cardpages4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_CARD_PAGES = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: test: the card pages are done'
       Expect = @('front end: standings: 4 of 4 cards with their models', 'front end: the night is over', 'the night.s cards: 4 cups as rows, every card lights', 'the night.s cards: 12 cups as squares, every card lights'); Forbid = @('lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    # Cup is over's second half (cup_night.h, doc 119 section 8): made-up nights, no races.
    @{ Name = 'CUPNIGHT4'; CapSub = 'cupnight4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_CUP_NIGHT = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 300; Until = 'front end: test: the cups.? nights are done'
       Expect = @('the night.s cards: \d+ cups as (rows|squares), every card lights', 'A in the middle of it: finished, the page stays', 'the next A: on to the next cup'); Forbid = @('front end: test: .*WRONG', 'lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CUPNIGHT12'; CapSub = 'cupnight12'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '12'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_CUP_NIGHT = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 12; Timeout = 300; Until = 'front end: test: the cups.? nights are done'
       Expect = @('the night.s table: \d+ cups as (places|a tally), every row lights', 'A in the middle of it: finished, the page stays', 'the next A: on to the next cup'); Forbid = @('front end: test: .*WRONG', 'lights another number', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CARDS2'; CapSub = 'cards2'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '2'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FRONT_END_SETS = '201' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: the vehicles'' numbers read', 'front end: cup 1, race 1 of 2', 'front end: standings: 2 of 2 cards with their models', 'front end: the end: 2 of 2 cards with their models', 'front end: the night is over'); Forbid = @('DISAGREE', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CARDS3'; CapSub = 'cards3'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '3'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FRONT_END_SETS = '103' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 2700; Until = 'front end: test: all \d sets done'
       Expect = @('front end: the vehicles'' numbers read', 'front end: cup 1, race 1 of 8', 'front end: standings: 3 of 3 cards with their models', 'front end: the end: 3 of 3 cards with their models'); Forbid = @('DISAGREE', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'CARDS4'; CapSub = 'cards4'; Env = $short + $pads + @{ MKW_BOOT_SECTION = '54'; MKW_FRONT_END = '1'; MKW_FRONT_END_PLAYERS = '4'; MKW_TEST_FRONT_END = '120'; MKW_TEST_FRONT_END_BACK = 'end'; MKW_TEST_CUP_COINS = '1'; MKW_TEST_FRONT_END_TWIST = '2'; MKW_TEST_FRONT_END_VS_RULES = '30'; MKW_TEST_FRONT_END_SETS = '201' }
       Args = @('--headless', '--race-players=4', '--race=0x08'); Screens = 8; Timeout = 1100; Until = 'front end: test: all \d sets done'
       Expect = @('front end: the vehicles'' numbers read', 'front end: cup 1, race 1 of 2', 'front end: standings: 4 of 4 cards with their models', 'front end: the end: 4 of 4 cards with their models', 'front end: the night is over'); Forbid = @('DISAGREE', 'text past its box', 'CLICKS MISS', 'TEXT PAST') }
    @{ Name = 'TEAM12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'mode=teams'; MKW_TEST_MENU_PLAYERS = '12' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('\[menu-boot\] page 114: A \(Team Race\)', 'menu: solo testing: player 12 joins',
                  'picks: player 12: character .* \(shared pages\)', 'picks: racers 5-12 get players 5-12''s picks') }
    # The battle menus at 12 players (M16, Dec 11, 2026): Battle on the VS / Battle page (MKW_MENU_RULES mode=battle, or
    # mode=coin for Coin Runners), then the pilot presses A through the pages: character select, team select (players
    # 5-12 pick red or blue), the team confirmation. Ends when players 5-12's teams are in. Pictures with
    # MKW_CAPTURE_FRAMES / MKW_CAPTURE_DIR.
    @{ Name = 'MBBATTLE12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mode=battle'; MKW_TEST_MENU_PLAYERS = '12' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 400; Until = "menu: players 5-12's teams .* -> racers 1-12"
       Expect = @('\[menu-boot\] page 128: A \(Battle\)', 'menu: team boxes for players 5-12', 'menu: player 12 picks team') }
    # Player 1 picks a Mii with players 5-8 on the shared pages (Mii audit, Dec 11, 2026): the menu boot walks port 1 to
    # the first Mii button (mii=1; the Mii buttons need MKW_UNLOCK_ALL), the others pick as usual, and the race starts.
    @{ Name = 'MII8'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mii=1'; MKW_TEST_MENU_PLAYERS = '8'; MKW_UNLOCK_ALL = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 400
       Expect = @('\[menu-boot\] page 107: A \(Mii button\)') }
    # Player 5 races as a Mii (doc 90 milestone 1): the character select starts them choosing Mii 0 (the first guest
    # Mii on the test NAND), their test pad's A takes it, and the race is built with that Mii on racer 5.
    @{ Name = 'MIIP5'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none'; MKW_TEST_MENU_PLAYERS = '8'; MKW_UNLOCK_ALL = '1'; MKW_TEST_EXTRA_MII = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 400
       Expect = @('menu: player 5 picks character (2[4-9]|3[0-9]|4[01])\b', 'picks: player 5: character (2[4-9]|3[0-9]|4[01]),') }
    # The same at 12 screens with player 1 on a Mii too (two Mii heads in the tightest race heap).
    @{ Name = 'MIIP5X12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mii=1'; MKW_TEST_MENU_PLAYERS = '12'; MKW_UNLOCK_ALL = '1'; MKW_TEST_EXTRA_MII = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('\[menu-boot\] page 107: A \(Mii button\)', 'picks: player 5: character (2[4-9]|3[0-9]|4[01]),') }
    # Player 5 a Mii in battle, in Coin Runners, and through to the results (doc 90 milestone 1, the rest of it).
    @{ Name = 'MIIP5B'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mode=battle'; MKW_TEST_MENU_PLAYERS = '8'; MKW_UNLOCK_ALL = '1'; MKW_TEST_EXTRA_MII = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 400
       Expect = @('picks: player 5: character (2[4-9]|3[0-9]|4[01]),') }
    @{ Name = 'MIIP5C'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mode=coin'; MKW_TEST_MENU_PLAYERS = '8'; MKW_UNLOCK_ALL = '1'; MKW_TEST_EXTRA_MII = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 400
       Expect = @('picks: player 5: character (2[4-9]|3[0-9]|4[01]),') }
    @{ Name = 'MIIP5R'; Env = @{ MKW_EIGHT_VIEW = '1'; MKW_GUEST_HEAP_CHECK = '300'; MKW_TEST_SKIP_INTRO = '1'; MKW_MENU_BOOT = 'results'; MKW_MENU_RULES = 'cpu=none'; MKW_TEST_MENU_PLAYERS = '8'; MKW_TEST_END_RACE = '5'; MKW_UNLOCK_ALL = '1'; MKW_TEST_EXTRA_MII = '0' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 330
       Until = '\[menu-boot\] reached results'; Expect = @('picks: player 5: character (2[4-9]|3[0-9]|4[01]),', 'test: ending the race') }
    @{ Name = 'MII12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none,mii=1'; MKW_TEST_MENU_PLAYERS = '12'; MKW_UNLOCK_ALL = '1' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('\[menu-boot\] page 107: A \(Mii button\)') }
    @{ Name = 'SOLO12'; Env = $short + @{ MKW_BOOT_SECTION = '54'; MKW_TEST_MENU_PLAYERS = '12'; MKW_SOLO_TESTING = '1'
                                         MKW_EXP_PAD1_SCRIPT = $soloScript }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 330
       Expect = @('menu: connect screen with 12 boxes', 'menu: solo testing: player 12 joins',
                  'menu: character select with players 5-12 on the roster', 'picks: player 12: character .* \(shared pages\)', 'picks: racers 5-12 get players 5-12''s picks',
                  'cpu picks: race setup: no CPU has a character of players 1-12',
                  'pads: racer 12 \(screen 12\) driven by extra pad 8') }
    # SOLO with the VS rules' CPU: None (user, Dec 9, 2026: no CPUs gave the 4-player split). Players 5-8's racers
    # were left empty, so they got no screens. Only the 8 players race. The menu boot (MKW_MENU_BOOT, boot_menu.cpp)
    # walks the menus (port 1 presses once each page is up, no timed script) with CPU: None in the license's rules.
    @{ Name = 'NOCPU'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none'; MKW_TEST_MENU_PLAYERS = '8' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 8; Timeout = 330
       Expect = @('\[menu-boot\] rules: cpu .* -> 3', '\[menu-boot\] course picked',
                  'race setup: 4 of racers 5-8 were empty \(CPU: None\)', 'picks: racers 5-8 get players 5-8''s picks',
                  'assigned screens 4-7 to spectat' <# another thread's log line can land inside it #>) }
    # The same as a 12-player game: players 9-12 join and pick on the shared pages (M13), and with no CPUs the race is the
    # 12 players on 12 screens.
    @{ Name = 'NOCPU12'; Env = $short + @{ MKW_MENU_BOOT = 'race'; MKW_MENU_RULES = 'cpu=none'; MKW_TEST_MENU_PLAYERS = '12' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Screens = 12; Timeout = 400
       Expect = @('\[menu-boot\] rules: cpu .* -> 3', 'menu: solo testing: player 12 joins', 'picks: player 12: character .* \(shared pages\)',
                  '\[menu-boot\] course picked', 'pads: racer 12 \(screen 12\) driven by extra pad 8') }
    # Menu boot to single pages (Until: the case ends at that line, no race). 8 players unless said otherwise.
    @{ Name = 'MBCONNECT'; Env = @{ MKW_MENU_BOOT = 'connect'; MKW_TEST_MENU_PLAYERS = '12' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = '\[menu-boot\] reached connect'; Expect = @('menu: connect screen with 12 boxes') }
    # B32: players 9-12's boxes lit like 1-8's on the join and confirm pages (pictures with MKW_CAPTURE_DIR)
    @{ Name = 'MBCONFIRM'; Env = @{ MKW_MENU_BOOT = 'connect'; MKW_TEST_MENU_PLAYERS = '12'; MKW_CAPTURE_DIR = 'captures' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = 'menu: confirm page captured'; Expect = @('menu: connect screen with 12 boxes') }
    # The reconnect window over the confirm page (M14 follow-up): a 5-player game, virtual pads 2-5 join, then pad 2 is
    # unplugged (MKW_TEST_PADS OFF) and plugged back; pictures with MKW_CAPTURE_DIR (frames 2900-3500).
    @{ Name = 'RECONNECT2'; Env = @{ MKW_MENU_BOOT = 'connect'; MKW_TEST_MENU_PLAYERS = '5'; MKW_CAPTURE_FRAMES = '2900,3100,3300,3500'
                                     MKW_TEST_PADS = '1600:2:A,1600:3:A,1600:4:A,1600:5:A,1700:2:A,1700:3:A,1700:4:A,1700:5:A,1800:2:A,1800:3:A,1800:4:A,1800:5:A,1900:2:A,1900:3:A,1900:4:A,1900:5:A,2000:2:A,2000:3:A,2000:4:A,2000:5:A,2100:2:A,2100:3:A,2100:4:A,2100:5:A,2200:2:A,2200:3:A,2200:4:A,2200:5:A,2600:2:OFF,3800:2:ON' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = 'frame-003500'; Expect = @('menu-boot\] reached connect') }
    @{ Name = 'MBCHARS'; Env = @{ MKW_MENU_BOOT = 'characters'; MKW_TEST_MENU_PLAYERS = '8' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = '\[menu-boot\] reached characters'; Expect = @('menu: solo testing: player 8 joins') }
    @{ Name = 'MBKARTS'; Env = @{ MKW_MENU_BOOT = 'karts'; MKW_TEST_MENU_PLAYERS = '6' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = '\[menu-boot\] reached karts'; Expect = @('menu: player 6 picks character') }
    @{ Name = 'MBRULES'; Env = @{ MKW_MENU_BOOT = 'rules'; MKW_MENU_RULES = 'cpu=easy,cc=100,items=frantic'; MKW_TEST_MENU_PLAYERS = '8' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 300
       Until = '\[menu-boot\] reached rules'; Expect = @('\[menu-boot\] rules: cpu .* -> 0', '\[menu-boot\] rules: cc .* -> 1',
                                                      '\[menu-boot\] rules: items .* -> 1') }
    @{ Name = 'MBCUPS'; Env = @{ MKW_MENU_BOOT = 'cups'; MKW_TEST_MENU_PLAYERS = '8' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 330
       Until = '\[menu-boot\] reached cups'; Expect = @('players 5-8 have picked their drift') }
    @{ Name = 'MBRESULTS'; Env = @{ MKW_EIGHT_VIEW = '1'; MKW_GUEST_HEAP_CHECK = '300'; MKW_TEST_SKIP_INTRO = '1'; MKW_MENU_BOOT = 'results'; MKW_TEST_MENU_PLAYERS = '8'; MKW_TEST_END_RACE = '5' }
       Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 330
       Until = '\[menu-boot\] reached results'; Expect = @('test: ending the race') }
)
if ($Quick -and $Only.Count -eq 0) { $Only = @('M8', 'B8', 'C8') }
# Night readability captures (doc 57; only when named in -Only): NR<screens>-<lightmap>-<bloom>, Moonview Highway
# (0x0A), deterministic, screens 1 / 4 (the game's own split) / 8. lightmap: off, flat, half, norim, rim (the
# AURORA_LIGHTMAP_MODE diagnostics and options); bloom: game, none, new (soft threshold + modern blur). Each case
# captures into its own subfolder of MKW_CAPTURE_DIR (MKW_CAPTURE_STEPS from the switches).
$nrLightmap = @{ OFF = @{}; FLAT = @{ AURORA_LIGHTMAP_MODE = '1' }; HALF = @{ AURORA_LIGHTMAP_MODE = '2'; AURORA_LIGHTMAP_GAIN = '0.5' }
                 NORIM = @{ AURORA_LIGHTMAP_MODE = '3' }; RIM = @{ AURORA_LIGHTMAP_MODE = '4' }; SOFT = @{ AURORA_LIGHTMAP_MODE = '5' }; SOFTER = @{ AURORA_LIGHTMAP_MODE = '5'; AURORA_LIGHTMAP_SOFT = '0.12,0.3' }
                 PIX = @{ AURORA_LIGHTMAP_PIXEL = '1' }; PIXSOFT = @{ AURORA_LIGHTMAP_PIXEL = '1'; AURORA_LIGHTMAP_MODE = '5' }
                 ADD = @{ AURORA_SKIP_ADDITIVE = '1' }; KEYTONE = @{ AURORA_KEY_LIGHT = '0.5:1' }; KEYNEUTRAL = @{ AURORA_KEY_LIGHT = '0.6:0.2' }; KEYOFF = @{ AURORA_KEY_LIGHT = '0:1' }; KEYCAP = @{ AURORA_KEY_LIGHT = '1:0:0.55:1' }; DST = @{ AURORA_SKIP_BLEND = '6:7+7:6+6:1+7:1+1:6+1:7' }; MASK = @{ AURORA_BLOOM_RACER_MASK = '1' }; PIXMASK = @{ AURORA_LIGHTMAP_PIXEL = '1'; AURORA_BLOOM_RACER_MASK = '1' }
                 SOFTMASK = @{ AURORA_LIGHTMAP_MODE = '5'; AURORA_BLOOM_RACER_MASK = '1' }; PIXSOFTMASK = @{ AURORA_LIGHTMAP_PIXEL = '1'; AURORA_LIGHTMAP_MODE = '5'; AURORA_BLOOM_RACER_MASK = '1' } }
$nrBloom = @{ GAME = @{ MKW_GLOW = 'original' }; NONE = @{ MKW_BLOOM_STRENGTH = '0' }; NEW = @{ AURORA_BLOOM_SOFT = '1'; AURORA_BLOOM_MODERN = '1' } }
foreach ($name in @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() })) {
    if ($name -notmatch '^NR(1|4|8)-([A-Z]+)-([A-Z]+)$' -or -not $nrLightmap.ContainsKey($Matches[2]) -or -not $nrBloom.ContainsKey($Matches[3])) { continue }
    $n = [int]$Matches[1]
    $e = @{ MKW_TEST_END_RACE = "$EndRaceAfter"; MKW_RACE_DETERMINISTIC = '1'; MKW_FRAMERATE = '60'; MKW_BOOT_SECTION = $(if ($n -eq 1) { '20' } else { '27' }) }
    if ($n -eq 8) { $e += @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1' } }
    foreach ($k in $nrLightmap[$Matches[2]].Keys) { $e[$k] = $nrLightmap[$Matches[2]][$k] }
    foreach ($k in $nrBloom[$Matches[3]].Keys) { $e[$k] = $nrBloom[$Matches[3]][$k] }
    $cases += @{ Name = $name; Env = $e; Args = @('--headless', "--race-players=$([Math]::Min($n, 4))", '--race-cpu', '--race=0x0A')
                 Screens = $n; CapSub = $name.ToLowerInvariant(); Timeout = 120 }
}
# Course matrix captures (doc 78; only when named in -Only): CM<screens>-<course>, deterministic, screens 1 / 8 / 12,
# the current defaults unless the switches say otherwise (MKW_GLOW, MKW_NIGHT_RACER_LIGHTING, ...). course: DK (DK
# Summit), MOON (Moonview Highway, night), MALL (Coconut Mall), DAISY (Daisy Circuit, dusk), LUIGI (Luigi Circuit).
# Each case captures into its own subfolder of MKW_CAPTURE_DIR.
$cmCourse = @{ DK = '0x06'; MOON = '0x0A'; MALL = '0x05'; DAISY = '0x09'; LUIGI = '0x08' }
foreach ($name in @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() })) {
    if ($name -notmatch '^CM(1|8|12)-([A-Z]+)$' -or -not $cmCourse.ContainsKey($Matches[2])) { continue }
    $n = [int]$Matches[1]
    $e = @{ MKW_TEST_END_RACE = "$EndRaceAfter"; MKW_RACE_DETERMINISTIC = '1'; MKW_FRAMERATE = '60'; MKW_BOOT_SECTION = $(if ($n -eq 1) { '20' } else { '27' }) }
    if ($n -ge 8) { $e += @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1' } }
    if ($n -eq 12) { $e['MKW_TWELVE_VIEW'] = '1' }
    $cases += @{ Name = $name; Env = $e; Args = @('--headless', "--race-players=$([Math]::Min($n, 4))", '--race-cpu', "--race=$($cmCourse[$Matches[2]])")
                 Screens = $n; CapSub = $name.ToLowerInvariant(); Timeout = 150 }
}# Interpolation strobe captures (B30; only when named in -Only): IS<screens>-<bloom>-<OLD|FIX>, Luigi Circuit,
# 30 interpolated to 60 (MKW_FRAMERATE=60i), each captured step also saving the interpolated frame before it
# (AURORA_CAPTURE_SLOTS=1, step-N-s0.bmp). OLD = interpolated frames skip the post-effect tasks as before the fix.
foreach ($name in @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() })) {
    if ($name -notmatch '^IS(1|4|8)-([A-Z]+)-(OLD|FIX)$' -or -not $nrBloom.ContainsKey($Matches[2])) { continue }
    $n = [int]$Matches[1]
    $e = @{ MKW_TEST_END_RACE = "$EndRaceAfter"; MKW_FRAMERATE = '60i'; AURORA_CAPTURE_SLOTS = '1'; MKW_BOOT_SECTION = $(if ($n -eq 1) { '20' } else { '27' }) }
    if ($n -eq 8) { $e += @{ MKW_EIGHT_VIEW = '1'; MKW_EIGHT_VIEW_PADS = '1'; MKW_EIGHT_VIEW_PADS_CPU = '1' } }
    foreach ($k in $nrBloom[$Matches[2]].Keys) { $e[$k] = $nrBloom[$Matches[2]][$k] }
    if ($Matches[3] -eq 'OLD') { $e['AURORA_INTERP_REPLAY_TASKS'] = '0' }
    $cases += @{ Name = $name; Env = $e; Args = @('--headless', "--race-players=$([Math]::Min($n, 4))", '--race-cpu')
                 Screens = $n; CapSub = $name.ToLowerInvariant(); Timeout = 120 }
}
# M15: the results pages after a VS race (race results, then the standings), each captured (MKW_CAPTURE_DIR, a folder
# per case) and A pressed for the next (only when named in -Only): RESULTS8 / RESULTS12, and at 21:9 (1680x720) RESULTS8W /
# RESULTS12W.
$resultsNamed = @($Only | ForEach-Object { $_ -split ',' } | Where-Object { $_.Trim() -match '^RESULTS' }).Count -gt 0
foreach ($n in @(8, 12) | Where-Object { $resultsNamed }) {
    foreach ($w in @(@('', $null), @('W', '1680x720'))) {
        $c = @{ Name = "RESULTS$n$($w[0])"; CapSub = "results$n$($w[0])"
                Env = @{ MKW_EIGHT_VIEW = '1'; MKW_MENU_BOOT = 'results'; MKW_TEST_MENU_PLAYERS = "$n"; MKW_TEST_END_RACE = '5'
                         MKW_TEST_RESULTS_PAGES = '3' }
                Args = @('--headless', '--race-players=4', '--race=0x0D'); Timeout = 330
                Until = 'results: pages captured'; Expect = @('test: ending the race', 'results: page 2 captured') }
        if ($w[1]) { $c['Window'] = $w[1] }
        $cases += $c
    }
}

if ($Only.Count -gt 0) {
    $want = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim().ToUpperInvariant() })
    $cases = @($cases | Where-Object { $want -contains $_.Name.ToUpperInvariant() })
    if ($cases.Count -eq 0) { throw "No case named $($Only -join ', ')" }
}

$desktop = [Environment]::GetFolderPath('Desktop')

# A warm shader cache when -ShaderCacheFrom has none (the second PC has no MergePlay: every case compiled its 4,344
# pipelines from nothing, ~45 s before the game started, Dec 11, 2026). Cases then seed from the newest cache a case
# left behind here and hand theirs on when it has grown; a folder per save, so a copy being read is never replaced.
$warmRoot = Join-Path $env:LOCALAPPDATA 'Programs\WiiCompiled\CheckShaderCache'
$seedHasCache = $ShaderCacheFrom -and @((Join-Path $ShaderCacheFrom 'UserData\Cache\dawn_cache.db'), (Join-Path $ShaderCacheFrom 'Cache\dawn_cache.db')) |
    Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
$useWarm = $ShaderCacheFrom -and -not $seedHasCache
function Get-WarmCache {
    $d = Get-ChildItem -LiteralPath $warmRoot -Directory -ErrorAction SilentlyContinue |
        Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'complete') } | Sort-Object Name | Select-Object -Last 1
    if ($d) { return $d.FullName } else { return $null }
}
function Save-WarmCache([string]$caseDir) {
    try {
        $db = Join-Path $caseDir 'UserData\Cache\dawn_cache.db'
        if (-not (Test-Path -LiteralPath $db)) { return }
        $have = Get-WarmCache
        $haveSize = if ($have) { (Get-Item -LiteralPath (Join-Path $have 'UserData\Cache\dawn_cache.db')).Length } else { 0 }
        if ((Get-Item -LiteralPath $db).Length -le $haveSize + 1MB) { return }
        $dst = Join-Path $warmRoot ('{0}-{1}\UserData\Cache' -f (Get-Date -Format 'yyyyMMdd-HHmmss'), $PID)
        New-Item -ItemType Directory -Force $dst | Out-Null
        foreach ($f in @('dawn_cache.db', 'dawn_cache.db-wal')) {
            if (Test-Path -LiteralPath (Join-Path $caseDir "UserData\Cache\$f")) { Copy-Item -LiteralPath (Join-Path $caseDir "UserData\Cache\$f") $dst }
        }
        Set-Content -LiteralPath (Join-Path (Split-Path (Split-Path $dst)) 'complete') -Value ''
        # older saves go; one being copied from by another check stays until next time
        Get-ChildItem -LiteralPath $warmRoot -Directory | Sort-Object Name | Select-Object -SkipLast 1 |
            ForEach-Object { Remove-Item -LiteralPath $_.FullName -Recurse -Force -ErrorAction SilentlyContinue }
    } catch { }
}

# Desktop problem reports made since $since whose report.txt exe line is $caseExe; returns their names.
function Remove-OwnReports([datetime]$since, [string]$caseExe) {
    $removed = @()
    $reports = @(Get-ChildItem -LiteralPath $desktop -Filter 'WiiCompiled-report-*' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $since.AddSeconds(-5) })
    foreach ($r in $reports) {
        $txt = if ($r.PSIsContainer) { Join-Path $r.FullName 'report.txt' } else { $null }
        if (-not $txt -or -not (Test-Path -LiteralPath $txt)) { continue }
        $line = Select-String -LiteralPath $txt -Pattern '^exe: (.*)$' | Select-Object -First 1
        if (-not $line -or $line.Matches[0].Groups[1].Value.Trim() -ne $caseExe) { continue }
        $zip = "$($r.FullName).zip"
        Remove-Item -LiteralPath $r.FullName -Recurse -Force
        if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
        $removed += $r.Name
    }
    return $removed
}

# Starts a case in its own copy; returns its state.
function Start-Case($case, $slot) {
    $seed = if ($useWarm -and (Get-WarmCache)) { Get-WarmCache } else { $ShaderCacheFrom }
    $dir = New-TestCopy -ExeDir $ExeDir -Name $case.Name -KeepSettings:$KeepSettings -ShaderCacheFrom $seed
    $caseWindow = if ($case.ContainsKey('Window')) { $case.Window -split 'x' } else { $checkWindow }
    if ($caseWindow -and -not $KeepSettings) {
        Add-Content -LiteralPath (Join-Path $dir 'UserData\Config.toml') -Encoding UTF8 -Value ("`n[video]`nwindow_width = $($caseWindow[0])`n" +
            "window_height = $($caseWindow[1])`n")
    }
    if ($SmallRender -and -not $KeepSettings) {
        Add-Content -LiteralPath (Join-Path $dir 'UserData\Config.toml') -Encoding UTF8 -Value ("`n[video]`nwindow_width = 1280`n" +
            "window_height = 720`nresolution_multiplier = 1`nmsaa = 1`nper_pixel_lighting = false`n")
    }
    if ($case.ContainsKey('Players')) { & (Join-Path $PSScriptRoot 'New-PlayersFixture.ps1') -Dir $playersDir -Name $case.Players[0] -Races $case.Players[1] }
    if ($case.ContainsKey('Write')) { [IO.File]::WriteAllText($case.Write[0], $case.Write[1]) } # (the check's own file)
    if ($case.ContainsKey('Fresh') -and (Test-Path -LiteralPath $case.Fresh)) { Remove-Item -LiteralPath $case.Fresh -Force } # (the check's own file)
    $caseEnv = @{}
    # Our front end is on by default (Dec 19, 2026): a case that doesn't name it runs the game's own menus, as it
    # always did (MKW_FRONT_END=0); the FE cases set MKW_FRONT_END=1.
    $caseEnv['MKW_FRONT_END'] = '0'
    foreach ($k in $case.Env.Keys) { $caseEnv[$k] = [string]$case.Env[$k] }
    foreach ($k in $switches.Keys) { $caseEnv[$k] = $switches[$k] }
    if ($Fast -gt 1 -and -not $caseEnv.ContainsKey('MKW_TEST_FAST')) { $caseEnv['MKW_TEST_FAST'] = "$Fast" }
    if ($case.ContainsKey('CapSub') -and $caseEnv['MKW_CAPTURE_DIR']) {
        $caseEnv['MKW_CAPTURE_DIR'] = Join-Path $caseEnv['MKW_CAPTURE_DIR'] $case.CapSub
        New-Item -ItemType Directory -Force $caseEnv['MKW_CAPTURE_DIR'] | Out-Null
    }
    $t0 = Get-Date
    $caseArgs = @($case.Args)
    # MKW_CHECK_SHOWN=1: the game's window shown (no --headless), e.g. for MKW_CHECK_SCREEN_ON's screen pictures.
    if ($checkShown) {
        $caseArgs = @($caseArgs | Where-Object { $_ -ne '--headless' })
        $caseEnv['MKW_ALLOW_TEST_SWITCHES'] = '1' # test switches count outside --headless only with this
    }
    # A VS course for VS cases; a battle arena (0x20-0x29) for battle cases (boot_race.cpp takes --race= with --race-battle).
    $isBattle = [bool]($caseArgs -match '^--race-battle')
    $isArena = $Course -and ([Convert]::ToInt32(($Course -replace '^0x', ''), 16) -ge 0x20)
    if ($Course -and ($isBattle -eq $isArena)) {
        $caseArgs = @($caseArgs | Where-Object { $_ -notmatch '^--race=' }) + "--race=$Course"
    }
    $proc = Start-TestGame -Dir $dir -Arguments $caseArgs -Env $caseEnv
    $limit = if ($case.ContainsKey('Timeout')) { $case.Timeout } else { $CaseTimeout }
    return [pscustomobject]@{
        Case = $case; Slot = $slot; Dir = $dir; Exe = (Join-Path $dir 'WiiCompiled.exe'); Proc = $proc; T0 = $t0
        Deadline = $t0.AddSeconds($limit); RunDir = $null; Log = $null; EndedAt = $null; ExitedEarly = $false; SettleAt = $null
        ResultsAt = $null; GrabAt = @{}; Grabbed = @{}; Recorder = $null
    }
}

# MKW_CHECK_SCREEN_ON='<pattern>;<pattern>' (with MKW_CHECK_SHOWN=1): a picture of the real screen 1 s after each
# pattern first shows in the case's log, as screen-<case>-<n>.png in MKW_CAPTURE_DIR (else the case's folder). What
# the players see, overlays included (a frame capture has the game's frame and the overlay layers apart).
function Save-ScreenPictures($s) {
    $patterns = @($screenOn -split ';' | Where-Object { $_ })
    if ($patterns.Count -eq 0 -or -not $s.Log -or -not (Test-Path -LiteralPath $s.Log)) { return }
    $text = $null
    for ($i = 0; $i -lt $patterns.Count; $i++) {
        if ($s.Grabbed.ContainsKey($i)) { continue }
        if (-not $s.GrabAt.ContainsKey($i)) {
            if ($null -eq $text) { $text = Get-Content -LiteralPath $s.Log -Raw }
            if ($text -match $patterns[$i]) { $s.GrabAt[$i] = (Get-Date).AddSeconds($(if ($screenBurst.Count -ge 2) { 0 } else { 1 })) }
            continue
        }
        if ((Get-Date) -lt $s.GrabAt[$i]) { continue }
        $s.Grabbed[$i] = $true
        $dir = if ($switches['MKW_CAPTURE_DIR']) { $switches['MKW_CAPTURE_DIR'] } else { $s.Dir }
        New-Item -ItemType Directory -Force $dir | Out-Null
        $path = Join-Path $dir "screen-$($s.Case.Name)-$($i + 1).png"
        try {
            Add-Type -AssemblyName System.Drawing, System.Windows.Forms
            if (-not ('MkwWin' -as [type])) {
                Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class MkwWin {
    [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
    [StructLayout(LayoutKind.Sequential)] public struct P { public int X, Y; }
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
}
'@
            }
            # the game window's client area (the whole screen if it has no window)
            $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
            $s.Proc.Refresh()
            $h = $s.Proc.MainWindowHandle
            if ($h -ne [IntPtr]::Zero) {
                [void][MkwWin]::SetForegroundWindow($h); Start-Sleep -Milliseconds 300
                $r = New-Object MkwWin+R; $p = New-Object MkwWin+P
                if ([MkwWin]::GetClientRect($h, [ref]$r) -and [MkwWin]::ClientToScreen($h, [ref]$p) -and $r.Rt -gt 0) {
                    $b = New-Object System.Drawing.Rectangle $p.X, $p.Y, $r.Rt, $r.B
                }
            }
            if ($screenBurst.Count -ge 2) {
                # the strip: grabbed into memory first (a PNG save takes longer than the gap), then saved
                $shots = New-Object System.Collections.ArrayList
                $clock = [System.Diagnostics.Stopwatch]::StartNew()
                for ($k = 0; $k -lt $screenBurst[0]; $k++) {
                    while ($clock.ElapsedMilliseconds -lt $k * $screenBurst[1]) { Start-Sleep -Milliseconds 2 }
                    $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
                    $g = [System.Drawing.Graphics]::FromImage($bmp)
                    $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
                    $g.Dispose()
                    [void]$shots.Add(@($clock.ElapsedMilliseconds, $bmp))
                }
                for ($k = 0; $k -lt $shots.Count; $k++) {
                    $one = Join-Path $dir ("screen-$($s.Case.Name)-$($i + 1)-{0:D3}-{1}ms.png" -f $k, $shots[$k][0])
                    $shots[$k][1].Save($one, [System.Drawing.Imaging.ImageFormat]::Png)
                    $shots[$k][1].Dispose()
                }
                Write-Host "  screen pictures: $($shots.Count) from $path"
                continue
            }
            $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
            $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
            $g.Dispose(); $bmp.Dispose()
            Write-Host "  screen picture: $path"
        } catch { Write-Host "  screen picture failed: $_" }
    }
}

# Advances a running case; $true once it is ready to be judged (game stopped, files landed).
function Start-Recording($s) {
    $s.Proc.Refresh()
    $h = $s.Proc.MainWindowHandle
    if ($h -eq [IntPtr]::Zero) { return }
    if (-not ('MkwRec' -as [type])) {
        Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class MkwRec {
    [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
    [StructLayout(LayoutKind.Sequential)] public struct P { public int X, Y; }
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
}
'@
    }
    $r = New-Object MkwRec+R; $p = New-Object MkwRec+P
    if (-not ([MkwRec]::GetClientRect($h, [ref]$r) -and [MkwRec]::ClientToScreen($h, [ref]$p) -and $r.Rt -ge 640)) { return }
    [void][MkwRec]::SetForegroundWindow($h)
    $dir = if ($switches['MKW_CAPTURE_DIR']) { $switches['MKW_CAPTURE_DIR'] } else { $s.Dir }
    New-Item -ItemType Directory -Force $dir | Out-Null
    $out = Join-Path $dir "record-$($s.Case.Name).mp4"
    $w = $r.Rt - ($r.Rt % 2); $hh = $r.B - ($r.B % 2)
    # (gdigrab manages about 21 frames a second at 1920x1080 on Mark, stamped in real time; ddagrab hung there.)
    $ffArgs = "-hide_banner -nostdin -loglevel error -y -f gdigrab -framerate 60 -draw_mouse 0 -offset_x $($p.X) -offset_y $($p.Y) " +
              "-video_size ${w}x${hh} -i desktop -t $recordSeconds -c:v libx264 -preset ultrafast -crf 20 -pix_fmt yuv420p `"$out`""
    $s.Recorder = Start-Process -FilePath $ffmpeg -ArgumentList $ffArgs -PassThru -WindowStyle Hidden -RedirectStandardError "$out.log"
    Write-Host "  recording ${w}x${hh} at $($p.X),$($p.Y) for $recordSeconds s: $out"
}

function Step-Case($s) {
    if ($s.SettleAt) { return (Get-Date) -ge $s.SettleAt }
    if ($recordSeconds -gt 0 -and $checkShown -and -not $s.Recorder -and -not $s.Proc.HasExited) { Start-Recording $s }
    if (-not $s.RunDir) {
        $s.RunDir = Find-TestRunFolder @(Join-Path $s.Dir 'UserData\Logs') $s.Proc.Id $s.T0
        if ($s.RunDir) { $s.Log = Join-Path $s.RunDir 'console.log' }
    }
    $done = $false
    if ($screenOn) { Save-ScreenPictures $s }
    if ($s.Proc.HasExited) { $s.ExitedEarly = $true; $done = $true }
    elseif ((Get-Date) -ge $s.Deadline) { $done = $true }
    else {
        # a menu case (Until) ends at its line instead of the race's end
        $endLine = if ($s.Case.ContainsKey('Until')) { $s.Case.Until } else { 'test: ending the race' }
        if (-not $s.EndedAt -and $s.Log -and (Test-Path -LiteralPath $s.Log) -and
            (Select-String -LiteralPath $s.Log -Pattern $endLine -Quiet)) { $s.EndedAt = Get-Date }
        # Past the end, so a crash in the results scene shows too. A race: until the results scene is reached (the
        # "finish voice ... later" lines, 150 race frames after the finish, just before the results page) and every
        # Expect line is in, then 1 s more; at most 8 s. A menu case (Until): 3 s on its page.
        if ($s.EndedAt) {
            $since = ((Get-Date) - $s.EndedAt).TotalSeconds
            if ($s.Case.ContainsKey('Until')) { if ($since -ge $menuLinger) { $done = $true } }
            elseif ($since -ge 8) { $done = $true }
            elseif ($s.ResultsAt) { if (((Get-Date) - $s.ResultsAt).TotalSeconds -ge 1) { $done = $true } }
            else {
                $text = Get-Content -LiteralPath $s.Log -Raw
                $want = @('finish voice: racer \d+ later') + @(if ($s.Case.ContainsKey('Expect')) { $s.Case.Expect })
                if (@($want | Where-Object { $text -notmatch $_ }).Count -eq 0) { $s.ResultsAt = Get-Date }
            }
        }
    }
    if ($done) {
        Stop-TestGame $s.Proc
        $s.SettleAt = (Get-Date).AddSeconds(2) # console.log and crash files land
    }
    return $false
}

function Complete-Case($s) {
    $case = $s.Case; $log = $s.Log; $runDir = $s.RunDir
    if (-not $runDir) {
        $runDir = Find-TestRunFolder @(Join-Path $s.Dir 'UserData\Logs') $s.Proc.Id $s.T0
        if ($runDir) { $log = Join-Path $runDir 'console.log' }
    }
    $why = @()
    $text = if ($log -and (Test-Path -LiteralPath $log)) { Get-Content -LiteralPath $log -Raw } else { '' }
    if (-not $text) { $why += 'no console.log' }
    else {
        if ($case.ContainsKey('Until')) {
            # a menu case: no race; it passes once its line is in the log
            if ($text -notmatch $case.Until) { $why += "no line matching '$($case.Until)'" }
        } else {
            $m = [regex]::Matches($text, 'race screens (\d+) -> (\d+)')
            if ($m.Count -eq 0) { $why += 'no "race screens" line' }
            elseif ([int]$m[0].Groups[2].Value -ne $case.Screens) { $why += "race screens 4 -> $($m[0].Groups[2].Value), want $($case.Screens)" }
            if ($text -notmatch 'test: ending the race') { $why += 'race never ended' }
        }
        if ($text -match 'unmapped guest touch(?!es)') { $why += 'unmapped guest touch' }
        # (The runtime logs only a run's first NULL read or write and lets it pass; real hardware stops there.)
        $nullTouch = [regex]::Match($text, 'guest NULL pointer dereference: \w+ at 0x[0-9A-Fa-f]+ active=0x[0-9A-Fa-f]+')
        if ($nullTouch.Success) { $why += $nullTouch.Value }
        if ($text -match 'Runtime error') { $why += 'Runtime error' }
        # Lines the runtime marks as errors: heap check, grown-manager misses, [dvd] and others. In the 40 runs
        # before this check was added the only one was a real failure (no DVD root).
        $errorLine = [regex]::Match($text, '(?m)^.*\bERROR\b.*$')
        if ($errorLine.Success) { $why += 'ERROR line: ' + $errorLine.Value.Trim() }
        if ($text -match 'was written past its end') { $why += 'audio guard overrun' }
        # A switch table out of order hides switches from the binary search (Dec 10, 2026: HUDLOG missed, 21,000
        # "read but not in the switch table" lines in one battle, B8 timed out).
        if ($text -match 'switch table out of order') { $why += 'env switch table out of order (env_switches.cpp)' }
        if ($text -match 'is read but not in the switch table') { $why += 'a switch is read but not in the switch table (env_switches.cpp)' }
        if ($case.ContainsKey('Expect')) { foreach ($e in $case.Expect) { if ($text -notmatch $e) { $why += "no line matching '$e'" } } }
        if ($case.ContainsKey('Forbid')) { foreach ($f in $case.Forbid) { if ($text -match $f) { $why += "matched forbidden '$f'" } } }
    }
    if ($case.ContainsKey('CoinMatrix') -and $text) {
        $matrix = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Test-CoinMatrix.ps1') -Log $log
        if ($LASTEXITCODE -ne 0) { $why += 'coin matrix: ' + ((@($matrix) | Where-Object { $_ -match '^\s+screen \d+ |^FAIL' }) -join '; ') }
    }
    if ($runDir -and @(Get-ChildItem -LiteralPath $runDir -Filter 'crash*' -ErrorAction SilentlyContinue).Count -gt 0) { $why += 'crash files' }
    if ($s.ExitedEarly -and -not $s.EndedAt) { $why += "game exited (code $($s.Proc.ExitCode))" }
    $reports = @(Remove-OwnReports $s.T0 $s.Exe)
    if ($reports.Count -gt 0) { $why += "problem report removed from desktop ($($reports -join ', '))" }
    if ($useWarm -and $text) { Save-WarmCache $s.Dir }
    Remove-TestCopyFiles $s.Dir

    $secs = [int]((Get-Date) - $s.T0).TotalSeconds
    $ok = $why.Count -eq 0
    $tag = if ($Parallel -gt 1) { " [slot $($s.Slot.Index)]" } else { '' }
    if ($ok) { Write-Host ("PASS {0,-6} ({1} s){2}" -f $case.Name, $secs, $tag) -ForegroundColor Green }
    else { Write-Host ("FAIL {0,-6} ({1} s){2}: {3}`n     log: {4}" -f $case.Name, $secs, $tag, ($why -join '; '), $log) -ForegroundColor Red }
    return [pscustomobject]@{ Case = $case.Name; Ok = $ok; Seconds = $secs; Log = $log; Why = @($why) }
}

$results = @()
$started = Get-Date
$mode = if ($Parallel -gt 1) { ", $Parallel at once" } else { '' }
Write-Host "Pre-playtest check: $exe ($($cases.Count) cases$mode)"
Write-Host "  copies and logs: $(Get-TestRunRoot)"
$queue = New-Object System.Collections.Queue
foreach ($c in $cases) { $queue.Enqueue($c) }
$running = New-Object System.Collections.ArrayList
$waited = 0.0 # seconds with no case running, waiting for a slot (other games, a timing run)
# The slots are kept from the first case to the last (a timing run started meanwhile waits for the whole check);
# before each case in a kept slot, foreign games are waited out again.
$slots = New-Object System.Collections.ArrayList
$idle = New-Object System.Collections.Queue
try {
    while ($queue.Count -gt 0 -or $running.Count -gt 0) {
        if ($queue.Count -gt 0 -and $running.Count -lt $Parallel) {
            # With nothing running, wait; with a case running, only try (its game must be watched).
            $block = $running.Count -eq 0
            $w0 = Get-Date
            $slot = $null
            if ($idle.Count -gt 0) {
                $ok = if ($block) { Wait-NoForeignGames } else { Wait-NoForeignGames -TimeoutSeconds 0 -Quiet }
                if ($ok) { $slot = $idle.Dequeue() }
            } elseif ($slots.Count -lt $Parallel) {
                $slot = if ($block) { Enter-TestSlot -Kind PassFail } else { Enter-TestSlot -Kind PassFail -TimeoutSeconds 0 -Quiet }
                if ($slot) { [void]$slots.Add($slot) }
                # Take the other slots now, before this case's copy is made: a timing run that starts meanwhile
                # would keep them from the check until it ends.
                while ($slot -and $slots.Count -lt $Parallel -and $queue.Count -gt $slots.Count) {
                    $more = Enter-TestSlot -Kind PassFail -TimeoutSeconds 0 -Quiet
                    if (-not $more) { break }
                    [void]$slots.Add($more); $idle.Enqueue($more)
                }
            }
            if ($block) { $waited += ((Get-Date) - $w0).TotalSeconds }
            if ($slot) {
                $case = $queue.Dequeue()
                try { [void]$running.Add((Start-Case $case $slot)) }
                catch { $idle.Enqueue($slot); throw }
                continue
            }
        }
        Start-Sleep -Seconds 1
        foreach ($s in @($running)) {
            if (-not (Step-Case $s)) { continue }
            $running.Remove($s)
            try { $results += Complete-Case $s } finally { $idle.Enqueue($s.Slot) }
        }
    }
} finally {
    foreach ($s in @($running)) { Stop-TestGame $s.Proc }
    foreach ($slot in @($slots)) { Exit-TestSlot $slot }
}

# In table order (with -Parallel the lines above come in finishing order).
$order = @($cases | ForEach-Object { $_.Name })
$results = @($results | Sort-Object { [array]::IndexOf($order, $_.Case) })
$failed = @($results | Where-Object { -not $_.Ok })
if ($Parallel -gt 1) { Write-Host ("  " + (($results | ForEach-Object { "$($_.Case) $(if ($_.Ok) { 'pass' } else { 'FAIL' })" }) -join ', ')) }
if ($ResultFile) { ConvertTo-Json -InputObject @($results) -Depth 4 | Set-Content -LiteralPath $ResultFile -Encoding UTF8 }
$total = ((Get-Date) - $started).TotalMinutes
Write-Host ("{0} of {1} passed in {2:N1} min{3}" -f ($results.Count - $failed.Count), $results.Count, $total,
    $(if ($waited -ge 5) { " ({0:N1} min of it waiting for a test slot, {1:N1} min running)" -f ($waited / 60), ($total - $waited / 60) } else { '' }))
exit $(if ($failed.Count -eq 0) { 0 } else { 1 })
